# Chiaki-ng FrameGen Sonoma 兼容性审计

## 目标机器

| 项目 | 实测 |
|---|---|
| 硬件 | Apple M2 Pro，16 GiB 内存，原生 arm64 |
| 系统 | macOS Sonoma 14.3.1，23D60 |
| Apple 工具链 | Command Line Tools，Apple Clang 15.0.0（1500.3.9.4），macOS SDK 14.4 |
| Xcode | 当前开发目录为 `/Library/Developer/CommandLineTools`。`xcodebuild` 报告没有当前可用的完整 Xcode |
| Git | Apple Git 2.39.3 |
| CMake、Ninja、pkg-config | 起初 PATH 中缺失，项目本地使用 CMake 3.31.8、Ninja 1.13.2、pkg-config 0.29.2 |
| Homebrew | PATH 中无 `brew`，未进行全局依赖改动 |
| 磁盘空间 | 审计开始时可用约 114 GiB |

## 固定源码与路线选择

| 源码 | 固定 SHA | 用途 |
|---|---|---|
| Chiaki-ng v1.9.6 | `e57c8ed86332a2802991ac25ab2e2bf10a6312c3` | 兼容基准，保留完整 Git 历史及递归子模块 |
| Chiaki-ng-60fps v1.1.0-fg | `153bdce58fb35e1c109bd8f8748e7a02ef077f25` | 路线 A 构建基准，保留完整 Git 历史及递归子模块 |
| Fork 与上游 main 的共同祖先 | `43728af2e639fecb8a7af1cd68c29820a40de973` | 上游与补帧差异的比较基准 |
| 上游 v1.10.1 | `f30da0aaeb96fc0026cc03683153f682352e7d7c` | 官方发行版对照 |
| libplacebo v7.387.0 | `275f7dea27924cdd34ab2e6c20e448b6bc4fab65` | 本地构建 Vulkan、shaderc 与光流着色器运行环境 |

`git merge-base` 确认真实分支点为 `43728af2`，初始光流提交为 `c8d0609e`，macOS 支持提交包括 `22ce5f18` 与 `153bdce5`。从共同祖先到 Fork 头部涉及 31 个文件、约 3,776 行新增。主要改动是补帧着色器、渲染队列、Qt 设置与统计，另有 Windows 安装器、测试及产品素材。v1.9.6 至共同祖先的上游差异覆盖约 259 个文件，包括网络、渲染和打包演进。

**采用路线 A。** 目前已在 Sonoma 上跑通 Fork 的 GPU 光流，当前工程风险集中在依赖构建与实时呈现。Qt Vulkan、libplacebo、MoltenVK 都是路线 B 也会遇到的依赖。切回 v1.9.6 还需要重新适配 Direct Mapping、调度和 UI 生命周期。上游的 macOS、Windows 及其他变更保留原有归属，Sonoma 修改记录见 `patches/`。源代码和发行包对照见 [上游 v1.9.6](https://github.com/chiaki-ng/chiaki-ng/releases/tag/v1.9.6)、[上游 v1.10.1](https://github.com/chiaki-ng/chiaki-ng/releases/tag/v1.10.1)、[Fork v1.1.0-fg](https://github.com/SalihKocaturk/chiaki-ng-60fps/releases/tag/v1.1.0-fg)。

## 发行包实测

| 包 | Info.plist | 主程序 arm64 最低系统 / SDK | FreeType arm64 最低系统 / SDK | 本机结果 |
|---|---|---|---|---|
| 已安装 v1.9.6 | 13.0 | 13.0 / 14.5 | 14.0 / 14.4 | 用户已验证运行。256 个 Mach-O 的最低版本均 ≤14.3.1，部分内嵌库有残留构建机 RPATH |
| 官方 v1.10.1 | 13.0 | 13.0 / 15.5 | 15.0 / 15.4 | 243 个 Mach-O 中 211 个要求 15.0，另有 19 个要求 14.4。FreeType 强链接 `/usr/lib/libhvf.dylib`，本机文件及 dyld 缓存均无该库 |
| Fork v1.1.0-fg | 15.0 | 15.0 / 15.5 | 15.0 / 15.4 | 243 个 Mach-O 中 213 个要求 15.0，另有 19 个要求 14.4。Finder 的最低版本判断与实际二进制一致 |

Fork 的 ARM64 CI 在 `macos-15` 安装 Homebrew 依赖并用 `macdeployqt` 打包。原 CMake 在 `project()` 之后按宿主系统主版本强制覆盖 ARM64 deployment target。Sonoma 构建在 `project()` 前设置 14.0 和 arm64，并对打包后的每个 Mach-O 重新检查最低系统与链接闭包。较新的 SDK 值与较新的最低运行系统是两项不同的证据。

## 依赖矩阵

| 模块或依赖 | 当前选型 | 最低 macOS 要求 | macOS 14 证据 | 风险 | 处理 |
|---|---|---:|---|---|---|
| 客户端 / CMake | Fork + Sonoma 补丁 | 14.0 目标 | SDK 14.4，ARM64 Apple Clang | 原 CMake 强制覆盖、第三方 API 不可用 | 独立构建选项，检查 Mach-O、签名及运行 |
| Qt | 6.8.3 源码 | 14.0 目标 | 本地配置明确启用 Vulkan | conda Qt 6.8.4 无 `QVulkanInstance`。只有 CLT 时 Qt 的完整 Xcode 版本探测为空 | 本地源码构建 Qt Base、Shader Tools、Declarative、SVG，实际验证 Clang 与 SDK 版本。PSN 使用原有系统浏览器回退 |
| FFmpeg | 7.1.1 conda-forge | 核心 dylib 11.0 | 本机可用 VideoToolbox，另有 H.264/HEVC 测试 | macOS 路径经软件 NV12 映射，发生硬件帧传输和纹理上传 | 保留 Fork 路径，以真实帧时间评估开销 |
| FreeType / HarfBuzz | conda-forge，完整版本见锁 | 关键 FreeType dylib 11.0 | 本地库无 `libhvf.dylib` 链接 | macOS 15 构建的 FreeType 路径可能引入 libhvf | 依赖包使用已检的本地闭包 |
| MoltenVK | 1.4.2 | 12.0 | M2 Pro 实测 Vulkan 装载、compute、64 位信号量及 720p / 1080p 插值 | 上游产物 SDK 26.5，部分 Metal 时间戳查询回退为模拟 | 使用验证过的驱动及 ICD，同包提供 Vulkan Loader，性能结论优先引用墙钟与呈现间隔 |
| Vulkan Loader / Headers | Loader 1.4.357，libplacebo 子模块 headers 1.4.345 | Loader 11.0 | 与 1.4.2 ICD 在 Sonoma 同时运行 | Vulkan portability 枚举与动态加载位置 | 从包内读取 ICD，Qt 也指向包内 Loader |
| libplacebo / shaderc | 7.387.0 / 2026.4.1 | 14.0 / 11.0 | 独立 GPU 测试运行了现有光流 shader | 接口版本差异、GPU 时间查询约束 | 固定 Git SHA 与包版本，单测使用同一源码 |
| Opus / SpeexDSP / SDL | 1.6.1 / 1.2.1 / SDL2 兼容层与 SDL3 | 见最终 Mach-O 清单 | GUI 及 SDL 启动是独立验收项 | SDL2 兼容层运行时动态加载 SDL3 | 把 SDL3 纳入动态闭包，实际控制器与音频交给 PS5 流验收 |
| OpenSSL / curl / json-c | OpenSSL 3.5.9，固定 curl 子模块，固定 json-c 包 | 见最终清单 | 原协议及 OAuth 实现保留 | 需保留 WebSocket 支持与系统 CA | 使用源码静态编译 fork 原 curl，保留 `/etc/ssl/cert.pem` 证书路径 |
| Protobuf / nanopb / miniupnpc | Protobuf 5.29.3，固定 nanopb 子模块，miniupnpc 2.2.8 | 14.0 编译目标 | `chiaki-unit` 本机跑通 | 生成器运行时与外部源码下载 | 固定 protobuf、子模块及 miniupnpc 源码 SHA-256 |

## 渲染结论

Fork 用 libplacebo 执行 Vulkan compute。M2 Pro 走通用路径，以 Y 平面的多尺度块匹配估计双向运动，再生成中点的 Y 与 UV。NVIDIA 专有扩展仅用于其独立分支。此算法在 Sonoma 上实测运行，未引入 macOS 15/26 专有 API。Mac 路径由 VideoToolbox 解码，经 FFmpeg 传输到软件 NV12，再由 libplacebo 上传。Direct Mapping 是渲染和排队模式，Mac 当前路径仍有传输开销。

发布版含 Fast、Balanced、High、缓冲选项和计划出帧统计。Sonoma 构建默认 Fast、VSync 开、0 ms；当输入时间戳跳变或恢复时，从新真实帧重新建立插值基准。HDR 走原有渲染并保留设置的源帧率。最终性能及 PS5 实机状态见 `TEST_REPORT.md`。

## 第二阶段复核

P2.5 候选包独立使用 `local.chiaki.sonoma-framegen-p25`。在迁移后的 macOS 14.3.1 工作区复用固定依赖并重新编译，161 个 Mach-O 的 arm64、最低系统和加载依赖检查全部通过。实测 HDR10 数据经 VideoToolbox、FFmpeg、MoltenVK 到 libplacebo 时仍保持 10 位、BT.2020/PQ 和静态 HDR10 元数据。显示器端 HDR 及 4× 呈现尚未验证，详情见 `PHASE2_PERFORMANCE.md`。

## 第三阶段复核

HDR120 候选版沿用 macOS 14.3.1 工具链与兼容性补丁。161 个 Mach-O 的 ARM64 架构、最低系统及依赖检查通过。HDR10 合成与 4× 已通过无窗口 GPU 读回。XDR 显示及实机 120 FPS 尚待验证，见 `PHASE3_HDR120.md`。
