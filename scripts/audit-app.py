#!/usr/bin/env python3
"""Inspect every on-disk Mach-O and the bundled Vulkan ICD on this Mac."""
import argparse
import ctypes
import json
import plistlib
import re
import subprocess
from collections import Counter
from pathlib import Path

MACH_MAGIC = {
    b"\xfe\xed\xfa\xce", b"\xfe\xed\xfa\xcf", b"\xce\xfa\xed\xfe", b"\xcf\xfa\xed\xfe",
    b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca", b"\xca\xfe\xba\xbf", b"\xbf\xba\xfe\xca",
}
SYSTEM_PREFIXES = ("/usr/lib/", "/System/Library/")
cache_has_path = ctypes.CDLL(None)._dyld_shared_cache_contains_path
cache_has_path.argtypes = [ctypes.c_char_p]
cache_has_path.restype = ctypes.c_bool


def run(*args):
    return subprocess.check_output(tuple(str(arg) for arg in args), text=True, stderr=subprocess.STDOUT)


def binaries(root):
    for candidate in sorted(root.rglob("*")):
        if not candidate.is_file() or candidate.is_symlink():
            continue
        with candidate.open("rb") as handle:
            if handle.read(4) in MACH_MAGIC:
                yield candidate


def parse_load_commands(path):
    output = run("/usr/bin/otool", "-arch", "arm64", "-l", path)
    result = {"loads": [], "rpaths": [], "id": None, "versions": []}
    for command in re.split(r"\nLoad command \d+\n", output)[1:]:
        fields = {}
        for line in command.splitlines():
            name, _, value = line.strip().partition(" ")
            fields[name] = re.sub(r"\s+\(offset \d+\)$", "", value.strip())
        kind = fields["cmd"]
        if kind == "LC_BUILD_VERSION":
            result["versions"].append((fields["platform"], fields["minos"], fields["sdk"]))
        elif kind == "LC_VERSION_MIN_MACOSX":
            result["versions"].append(("macos", fields["version"], fields["sdk"]))
        elif kind == "LC_RPATH":
            result["rpaths"].append(fields["path"])
        elif kind == "LC_ID_DYLIB":
            result["id"] = fields["name"]
        elif kind in {"LC_LOAD_DYLIB", "LC_LOAD_WEAK_DYLIB", "LC_REEXPORT_DYLIB",
                      "LC_LOAD_UPWARD_DYLIB", "LC_LAZY_LOAD_DYLIB"}:
            result["loads"].append((kind, fields["name"]))
    return result


def version(text):
    parts = tuple(int(n) for n in text.split("."))
    return parts + (0,) * (3 - len(parts))


def local_path(name, loader, exe):
    for prefix, base in (("@loader_path", loader.parent), ("@executable_path", exe.parent)):
        if name == prefix or name.startswith(prefix + "/"):
            return base / name[len(prefix):].lstrip("/")
    return Path(name)


def audit(app, target, strict_arm64):
    app = app.resolve()
    with (app / "Contents/Info.plist").open("rb") as handle:
        info = plistlib.load(handle)
    executable = app / "Contents/MacOS" / info["CFBundleExecutable"]
    issues, warnings, rows = [], [], []
    minimum = info.get("LSMinimumSystemVersion", "")
    if minimum and version(minimum) > version(target):
        issues.append(f"Info.plist minimum {minimum} exceeds {target}")
    if not executable.is_file():
        issues.append(f"CFBundleExecutable missing: {executable.name}")
    main_paths = parse_load_commands(executable)["rpaths"] if executable.is_file() else []
    for path in binaries(app):
        rel = str(path.relative_to(app))
        archs = run("/usr/bin/lipo", "-archs", path).split()
        if "arm64" not in archs or (strict_arm64 and archs != ["arm64"]):
            issues.append(f"{rel}: architecture list {' '.join(archs)}")
        if "arm64" not in archs:
            continue
        data = parse_load_commands(path)
        if not data["versions"]:
            issues.append(f"{rel}: missing macOS build version")
        for platform, minos, sdk in data["versions"]:
            rows.append((rel, " ".join(archs), platform, minos, sdk))
            if platform.lower() not in {"1", "macos"} or version(minos) > version(target):
                issues.append(f"{rel}: platform={platform} min={minos} SDK={sdk}")
        local = [local_path(r, path, executable) for r in data["rpaths"]]
        inherited = [local_path(r, executable, executable) for r in main_paths]
        for rpath, resolved in zip(data["rpaths"], local):
            if not resolved.resolve().is_relative_to(app):
                issues.append(f"{rel}: external LC_RPATH {rpath}")
        for kind, load in data["loads"]:
            if load.startswith(SYSTEM_PREFIXES):
                if Path(load).exists() or cache_has_path(load.encode()):
                    continue
                bucket = warnings if kind == "LC_LOAD_WEAK_DYLIB" else issues
                bucket.append(f"{rel}: system dependency unavailable on host: {load}")
                continue
            if load.startswith("@rpath/"):
                candidates = [base / load[len("@rpath/"):] for base in local + inherited]
            elif load.startswith(("@loader_path/", "@executable_path/")):
                candidates = [local_path(load, path, executable)]
            else:
                candidates = []
            if not any(p.is_file() and p.resolve().is_relative_to(app) for p in candidates):
                issues.append(f"{rel}: unresolved in bundle: {load}")
    for manifest in app.rglob("MoltenVK_icd.json"):
        library = json.loads(manifest.read_text())["ICD"]["library_path"]
        library_path = manifest.parent / library
        if not library_path.is_file() or not library_path.resolve().is_relative_to(app):
            issues.append(f"{manifest.relative_to(app)}: invalid bundled ICD path {library}")
    return info, minimum, rows, issues, warnings


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path)
    parser.add_argument("--target", default="14.3.1")
    parser.add_argument("--arm64-only", action="store_true")
    parser.add_argument("--inventory", type=Path)
    args = parser.parse_args()
    info, min_os, rows, issues, warnings = audit(args.app, args.target, args.arm64_only)
    if args.inventory:
        args.inventory.write_text("path\tarchitectures\tplatform\tminimum\tsdk\n" +
                                  "".join("\t".join(row) + "\n" for row in rows))
    print(f"{info['CFBundleIdentifier']}  plist min={min_os}  target={args.target}  Mach-O={len(rows)}")
    print("Mach-O minimums:", dict(Counter(row[3] for row in rows)))
    for warning in warnings:
        print(f"WARNING {warning}")
    for issue in issues:
        print(f"ERROR {issue}")
    print(f"{len(issues)} errors, {len(warnings)} warnings")
    return int(bool(issues))


if __name__ == "__main__":
    raise SystemExit(main())
