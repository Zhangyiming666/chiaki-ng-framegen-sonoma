# Chiaki-ng FrameGen Sonoma

在 arm64 macOS Sonoma 14.3.1 上构建的独立 PS5 Remote Play 客户端。采用 Chiaki-ng-60fps 的 Vulkan 光流着色器，经 MoltenVK 在 Apple GPU 上执行。目标是将 30 FPS SDR 串流补帧至 60 FPS。

- 应用名为 **Chiaki-ng FrameGen Sonoma**，Bundle ID 为 `local.chiaki.sonoma-framegen`。
- Qt 使用独立应用名和偏好设置域。原版 Chiaki-ng 1.9.6 继续使用自己的配置与配对信息。
- Sonoma 建议组合已设为 Vulkan、Direct Mapping、VSync、Fast、0 ms。SDR 开启补帧时，客户端请求 30 FPS。HDR 按所选源帧率播放。
- 此构建的 PSN 页面使用 Chiaki 的外部浏览器流程，点击 **Open PSN in Browser** 后打开。新副本的 PS5 配对由用户在界面中完成。

从 `dist/` 打开本地开发 App 或挂载 DMG。实机验证步骤见 [PS5_TEST_GUIDE.md](PS5_TEST_GUIDE.md)。已实测范围及不足见 [TEST_REPORT.md](TEST_REPORT.md)；复现步骤见 [BUILD.md](BUILD.md)。

## 已知限制

- VideoToolbox 帧通过 FFmpeg 转为可上传的 NV12 后进入 Vulkan 渲染管线。GPU 光流与合成本身在 GPU 执行。
- HDR 插帧、120 FPS 与 4× 暂未交付。当前有效的质量档为 Fast、Balanced、High。
- 界面里的计划帧率来自调度器。日志中的新画面呈现次数由客户端呈现路径统计，观测范围截至呈现调用。唯一真实帧率和从手柄到实际屏幕扫描的延迟没有测量。
- 包使用本地 ad-hoc 开发签名，无 Developer ID 签名或 Apple 公证。
