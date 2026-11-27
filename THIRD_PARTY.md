# 第三方软件

| 组件 | 源码及许可材料 |
|---|---|
| Chiaki、Chiaki-ng、Chiaki-ng-60fps | `framegen-fork/LICENSES/` 和文件 SPDX 标识。主要为 AGPL-3.0，含上游声明的 OpenSSL 特例 |
| Qt 6.8.3 | Qt Base、Declarative、Shader Tools、SVG。使用各源码存档的 `LICENSES/` 和第三方清单，依模块适用 LGPL、GPL 等许可 |
| FFmpeg | conda-forge 的 GPL 7.1.1 构建。精确包 URL 与校验值见 `scripts/conda-osx-arm64.lock` |
| libplacebo | 源码 v7.387.0、`dependencies/libplacebo/LICENSE` |
| MoltenVK | v1.4.2，随官方包提供 Apache-2.0 许可 |
| Vulkan Loader、shaderc、SPIR-V、FreeType、SDL、Opus、SpeexDSP、OpenSSL 等 | 精确版本、原包 URL、许可标签见依赖锁与 App 内 `Bundled-Libraries.tsv`。适用许可文本从相应依赖包收集 |
| curl、nanopb、gf-complete、Jerasure、cpp-steam-tools、miniupnpc | 各固定子模块或源码归档的许可证和版权文件 |
| Anton 字体 | 原 Fork 提供的 SIL Open Font License |

Qt 源码可从 Qt 的 6.8.3 存档获取，具体模块及 SHA-256 见 `scripts/bootstrap-sonoma.sh`。如果公开分发，请依据实际包内文件整理相应源码、修改和许可证。版本链接见 [Qt 6.8.3 源码](https://download.qt.io/archive/qt/6.8/6.8.3/submodules/)、[MoltenVK v1.4.2](https://github.com/KhronosGroup/MoltenVK/releases/tag/v1.4.2)、[libplacebo v7.387.0](https://github.com/haasn/libplacebo/tree/v7.387.0)。
