#!/usr/bin/env python3
"""Assemble and audit the locally signed Sonoma development bundle."""
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("audit_app", Path(__file__).with_name("audit-app.py"))
audit_app = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = audit_app
spec.loader.exec_module(audit_app)
from audit_app import binaries, parse_load_commands, run, SYSTEM_PREFIXES

ROOT = Path(__file__).resolve().parent.parent
DEPS = ROOT / "dependencies"
QT = DEPS / "qt-sonoma"
ENV = DEPS / "env"
DIST = ROOT / os.environ.get("CHIAKI_DIST", "releases/hdr120-throughput/dist")
CLIENT = ROOT / os.environ.get("CHIAKI_CLIENT_BUILD", "build/hdr120-client")
MINIUPNPC = Path(os.environ.get("CHIAKI_MINIUPNPC_SOURCE", CLIENT / "_deps/miniupnpc-src"))
NAME = "Chiaki-ng-FrameGen-Sonoma"
SOURCE = CLIENT / "gui" / (NAME + ".app")
SEARCH = (QT / "lib", DEPS / "sonoma/lib", ENV / "lib",
          CLIENT / "third-party/cpp-steam-tools")
SIGN = ("/usr/bin/codesign", "--force", "--sign", "-", "--timestamp=none")


def copy_mach(source, dest):
    archs = run("/usr/bin/lipo", "-archs", source).split()
    if "arm64" not in archs:
        raise ValueError(f"{source}: requires arm64")
    if archs == ["arm64"]:
        shutil.copyfile(source, dest)
    else:
        run("/usr/bin/lipo", source, "-thin", "arm64", "-output", dest)
    dest.chmod(0o755)


def package(app):
    app.mkdir()
    contents = app / "Contents"
    shutil.copytree(SOURCE / "Contents", contents, symlinks=True, copy_function=shutil.copy)
    frameworks = contents / "Frameworks"
    resources = contents / "Resources"
    plugins = contents / "PlugIns"
    qml = resources / "qml"
    exe = contents / "MacOS" / NAME
    frameworks.mkdir()
    plugins.mkdir()
    qml.mkdir()
    for group in ("platforms", "imageformats", "iconengines", "styles", "tls"):
        source = QT / "plugins" / group
        if source.is_dir():
            shutil.copytree(source, plugins / group)
    if not (plugins / "platforms/libqcocoa.dylib").is_file():
        raise RuntimeError("Vulkan-capable Qt Cocoa platform plugin is missing")
    for module in ("Qt", "QML", "QtCore", "QtQml", "QtQuick"):
        shutil.copytree(QT / "qml" / module, qml / module,
                        ignore=shutil.ignore_patterns("*.qmltypes", "*.a", "*.prl", "*.o", "objects-*", "test"))
    (resources / "qt.conf").write_text("[Paths]\nPlugins = PlugIns\nQmlImports = Resources/qml\n")

    driver = resources / "vulkan/icd.d"
    driver.mkdir(parents=True)
    copy_mach(DEPS / "driver/libMoltenVK.dylib", driver / "libMoltenVK.dylib")
    shutil.copyfile(DEPS / "driver/MoltenVK_icd.json", driver / "MoltenVK_icd.json")

    copied = {}
    def resolve(load):
        suffix = load.removeprefix("@rpath/")
        if suffix == load and Path(load).is_absolute():
            path = Path(load).resolve()
            if any(path.is_relative_to(prefix) for prefix in SEARCH) and path.is_file():
                return path
        name = Path(load).name
        for directory in SEARCH:
            candidate = directory / name
            if candidate.is_file():
                return candidate
        raise FileNotFoundError(f"No project dependency supplies {load}")

    def add(load):
        name = Path(load).name
        if name not in copied:
            source = resolve(load)
            dest = frameworks / name
            copy_mach(source, dest)
            copied[name] = source
            queue.append(dest)
        return name

    queue = list(binaries(app))
    # SDL2 compatibility resolves SDL3 with dlopen.
    add("libSDL3.0.dylib")
    (frameworks / "libSDL3.dylib").symlink_to("libSDL3.0.dylib")
    add("libvulkan.1.dylib")
    (frameworks / "libvulkan.dylib").symlink_to("libvulkan.1.dylib")
    for binary in queue:
        data = parse_load_commands(binary)
        new_rpath = "@loader_path" if binary.parent == frameworks else "@executable_path/../Frameworks"
        commands = []
        if data["id"] and binary.parent == frameworks:
            new_id = f"@rpath/{binary.name}"
            if new_id != data["id"]:
                commands += ["-id", new_id]
        for _, load in data["loads"]:
            if load.startswith(SYSTEM_PREFIXES):
                continue
            new_load = f"@rpath/{add(load)}"
            if new_load != load:
                commands += ["-change", load, new_load]
        for rpath in set(data["rpaths"]) - {new_rpath}:
            commands += ["-delete_rpath", rpath]
        if new_rpath not in data["rpaths"]:
            commands += ["-add_rpath", new_rpath]
        if commands:
            run("/usr/bin/install_name_tool", *commands, binary)

    license_dir = resources / "Licenses"
    license_dir.mkdir()
    shutil.copytree(ROOT / "framegen-fork/LICENSES", license_dir / "Chiaki")
    shutil.copyfile(DEPS / "libplacebo/LICENSE", license_dir / "libplacebo.txt")
    shutil.copyfile(DEPS / "driver/LICENSE", license_dir / "MoltenVK.txt")
    shutil.copytree(DEPS / "qtbase-everywhere-src-6.8.3/LICENSES", license_dir / "Qt")
    for module in ("qtdeclarative", "qtshadertools", "qtsvg"):
        shutil.copytree(DEPS / f"{module}-everywhere-src-6.8.3/LICENSES", license_dir / module)
    shutil.copyfile(ROOT / "framegen-fork/gui/res/fonts/OFL.txt", license_dir / "Anton-OFL.txt")
    shutil.copytree(QT / "sbom", license_dir / "Qt-SBOM")
    bundled_source_licenses = {
        "curl": ("COPYING",),
        "nanopb": ("LICENSE.txt",),
        "gf-complete": ("COPYING", "License.txt"),
        "jerasure": ("COPYING", "License.txt"),
        "cpp-steam-tools": ("LICENSE",),
    }
    for component, names in bundled_source_licenses.items():
        dest = license_dir / component
        dest.mkdir()
        source = ROOT / "framegen-fork/third-party" / component
        for name in names:
            shutil.copyfile(source / name, dest / name)
    shutil.copyfile(MINIUPNPC / "miniupnpc/LICENSE",
                    license_dir / "miniupnpc.txt")
    records = [json.loads(p.read_text()) for p in (ENV / "conda-meta").glob("*.json")]
    manifest = []
    for name, source in sorted(copied.items()):
        if source.is_relative_to(ENV):
            relative = str(source.resolve().relative_to(ENV))
            record = next(p for p in records if relative in p["files"])
            origin = record["name"] + " " + record["version"]
            cache = DEPS / "mamba-mirror/pkgs" / f"{record['name']}-{record['version']}-{record['build']}" / "info/licenses"
            if cache.is_dir():
                shutil.copytree(cache, license_dir / record["name"], dirs_exist_ok=True)
            manifest.append(f"{name}\t{origin}\t{record.get('license', '')}")
        else:
            manifest.append(f"{name}\t{source.relative_to(ROOT)}")
    (license_dir / "Bundled-Libraries.tsv").write_text("\n".join(manifest) + "\n")

    for binary in queue:
        if binary != exe:
            run(*SIGN, binary)
    # CMake's bundle directory can carry Finder flags that are not signable.
    for key in ("com.apple.ResourceFork", "com.apple.FinderInfo"):
        for options in (["-r", "-d"], ["-d"]):
            subprocess.run(["/usr/bin/xattr", *options, key, str(app)],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    run(*SIGN, app)
    run("/usr/bin/codesign", "--verify", "--deep", app)
    run("/usr/bin/plutil", "-lint", contents / "Info.plist")
    print(run("/usr/bin/python3", ROOT / "scripts/audit-app.py", app, "--arm64-only",
              "--inventory", CLIENT / "sonoma-mach-o.tsv"), end="")


def main():
    DIST.mkdir(parents=True, exist_ok=True)
    final = DIST / (NAME + ".app")
    with tempfile.TemporaryDirectory(prefix="package-", dir=ROOT / "build") as directory:
        staging = Path(directory) / "bundle"
        package(staging)
        if final.exists():
            shutil.rmtree(final)
        staging.rename(final)
    print(final)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        print(error.output, file=sys.stderr)
        raise
