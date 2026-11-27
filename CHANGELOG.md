# 变更记录

## Sonoma 本地开发版

- 基于 Chiaki-ng-60fps v1.1.0-fg。固定上游 v1.9.6 和 Fork 的源代码及子模块。
- 增加 macOS 14.0 / arm64 构建选项、独立 App 标识与 Qt 设置域。
- 自建启用 Vulkan 的 Qt 6.8.3。打包内置 Vulkan Loader 及 MoltenVK 驱动。
- 默认 Fast、VSync、0 ms。在 SDR 进行补帧。保留 HDR 原始呈现和关闭补帧选项。
- 跨 PTS 缺口、恢复帧以及 FIFO 清理时跳过中间帧，再用当前真实帧建立插值基准。
- 增加离线光流读回、VideoToolbox 和端到端应用内呈现测试。验证 miniupnpc 下载存档的 SHA-256。
- macOS 的 PSN 页面仅在点击按钮时打开系统浏览器。离线探测使用项目内的独立临时设置。
