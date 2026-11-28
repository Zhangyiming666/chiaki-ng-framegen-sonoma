# Chiaki-ng FrameGen Sonoma

在 arm64 macOS Sonoma 14.3.1 上构建的独立 PS5 Remote Play 客户端。采用 Chiaki-ng-60fps 的 Vulkan 光流着色器，经 MoltenVK 在 Apple GPU 上执行。目标是将 30 FPS SDR 串流补帧至 60 FPS，并实验性支持 HDR10 与最高 120 FPS。

**完整源码（含全部 Sonoma 分支与上游历史）在姊妹仓库 [Zhangyiming666/chiaki-ng-60fps-sonoma](https://github.com/Zhangyiming666/chiaki-ng-60fps-sonoma)。** 本仓库保存 Sonoma 适配补丁、构建与打包脚本、验证测试和阶段文档。

- 应用名为 **Chiaki-ng FrameGen Sonoma**，Bundle ID 为 `local.chiaki.sonoma-framegen`。
- Qt 使用独立应用名和偏好设置域。原版 Chiaki-ng 1.9.6 继续使用自己的配置与配对信息。
- Sonoma 建议组合已设为 Vulkan、Direct Mapping、VSync、Fast、0 ms。SDR 开启补帧时，客户端请求 30 FPS。HDR 按所选源帧率播放。
- 此构建的 PSN 页面使用 Chiaki 的外部浏览器流程，点击 **Open PSN in Browser** 后打开。新副本的 PS5 配对由用户在界面中完成。

从 `dist/` 打开本地开发 App 或挂载 DMG。实机验证步骤见 [PS5_TEST_GUIDE.md](PS5_TEST_GUIDE.md)。已实测范围及不足见 [TEST_REPORT.md](TEST_REPORT.md)；复现步骤见 [BUILD.md](BUILD.md)。

## 版本

| 阶段 | 状态 | 下载 |
|---|---|---|
| P2 稳定 SDR 2× | 用户已用 PS5 实测 | [Release v0.2-p2-stable](../../releases/tag/v0.2-p2-stable) |
| P2.5 低延迟 | 已构建并离线验证，实机 A/B 待测 | [Release v0.2.5-p25](../../releases/tag/v0.2.5-p25) |
| HDR / 120 候选 | 已构建并离线验证，HDR 与 4× 待实机验证 | [Release v0.3-hdr120](../../releases/tag/v0.3-hdr120) |
| 120 FPS 吞吐量 | 已构建并离线验证，120 提交与帧时间待实机验证 | [Release v0.3.1-hdr120-throughput](../../releases/tag/v0.3.1-hdr120-throughput) |

各阶段的详细行为与验证口径见 [CHANGELOG.md](CHANGELOG.md)、[PHASE2_PERFORMANCE.md](PHASE2_PERFORMANCE.md) 和 [PHASE3_HDR120.md](PHASE3_HDR120.md)。

## 源码

```
git clone https://github.com/Zhangyiming666/chiaki-ng-60fps-sonoma.git
git checkout sonoma-120-throughput   # 或 sonoma-arm64 / sonoma-p25-pacing / sonoma-hdr-fourx
```

构建步骤见 [BUILD.md](BUILD.md)。Sonoma 修改以补丁形式存于本仓库 `patches/`，与姊妹仓库的分支一一对应。

## 已知限制

- VideoToolbox 帧通过 FFmpeg 转为可上传的 NV12 后进入 Vulkan 渲染管线。GPU 光流与合成本身在 GPU 执行。
- HDR 插帧、120 FPS 与 4× 暂未交付。当前有效的质量档为 Fast、Balanced、High。
- 界面里的计划帧率来自调度器。日志中的新画面呈现次数由客户端呈现路径统计，观测范围截至呈现调用。唯一真实帧率和从手柄到实际屏幕扫描的延迟没有测量。
- 包使用本地 ad-hoc 开发签名，无 Developer ID 签名或 Apple 公证。macOS 首次打开需要右键 → **打开**，或在系统设置中允许。

## 许可

本项目基于 [chiaki-ng](https://github.com/chiaki-ng/chiaki-ng) 与 [SalihKocaturk/chiaki-ng-60fps](https://github.com/SalihKocaturk/chiaki-ng-60fps)，主要为 AGPL-3.0（含上游声明的 OpenSSL 特例）。Sonoma 补丁随上游同许可发布。第三方组件及许可见 [THIRD_PARTY.md](THIRD_PARTY.md)。
