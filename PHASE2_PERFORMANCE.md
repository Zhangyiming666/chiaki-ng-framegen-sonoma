# 第二阶段性能与兼容性报告

## 版本和验证状态

| 阶段 | 状态 | 可用产物 |
|---|---|---|
| P2 稳定 SDR 2× | 用户已用 PS5 实测 | 原 `dist/`，另封存于 `releases/p2-stable/dist/`。源码和构建工作区均标记为 `sonoma-p2-stable` |
| P2.5 低延迟 | ARM64 构建、Chiaki CTest、截止时间测试、QML 编译、签名及 DMG 校验通过；PS5 A/B 待测 | `releases/p25/dist/`。源码分支 `sonoma-p25-pacing`，提交 `2a580122` |
| P3 HDR 2× | 实测 HDR10 解码、传输及 GPU 映射 | 离线实验夹具和测试脚本。线性光合成、HDR 显示与音画对照待验证 |
| P4 SDR 4× | 已核对固定中点着色器和复用边界 | 720p 4× 合成和呈现尚无发布包 |
| P5 HDR 4× | 等待 P3 和 P4 的验证 | 无发布包 |

P2.5 的 Bundle ID 为 `local.chiaki.sonoma-framegen-p25`，Qt 使用独立的 `ChiakiFrameGenSonomaP25` 偏好设置。使用候选版时需要为它注册 PS5。原稳定版及其设置域继续可用。打包后的 161 个 Mach-O 均为 arm64，最低版本为 11.0、12.0 或 14.0，无包外依赖。构建机为 Apple M2 Pro、macOS 14.3.1、Apple Clang 15.0.0、SDK 14.4，目标 arm64 / macOS 14.0。沿用 Qt 6.8.3、FFmpeg 7.1.1、MoltenVK 1.4.2、Vulkan Loader 1.4.357、libplacebo 7.387.0 和原兼容性补丁。完整依赖见 `scripts/conda-osx-arm64.lock` 与 `COMPATIBILITY_REPORT.md`。

## P2 基准证据

| 1080p SDR 合成输入，约 30 FPS | 新画面提交 / 秒 | 帧交付至呈现调用均值 / P99 | 新画面间隔 P50 / P99 |
|---|---:|---:|---:|
| 关闭补帧 | 29.6 | 23.30 / 53.05 ms | 33.34 / 74.95 ms |
| 2× Fast | 59.7 | 20.76 / 42.43 ms | 13.39 / 30.84 ms |
| 2× Balanced | 59.2 | 22.17 / 66.24 ms | 14.09 / 29.50 ms |

来源是先前的 `build/presentation-summary.log` 后段约 10 秒窗口。整屏刷新率在采样中有变化，样本也包含有意插入的恢复事件，不能据实推算 PS5 驾驶时的延迟差异。约 60 次提交/秒与约 31 ms 的 P99 帧间隔可以同时出现。统计到客户端呈现调用为止，屏幕扫描、手柄输入、PS5 计算及网络尚无同场景同步测量。

本阶段重跑无窗口 GPU 测试，60 对帧暖机后平均墙钟耗时为 720p Fast **4.64 ms**、1080p Fast **6.38 ms**、1080p Balanced **7.93 ms**。对应 GPU 查询均值为 **4.16、5.63、7.02 ms**。MoltenVK 在本机报告部分 Metal 时间戳查询模拟回退。墙钟反映无显示的分批吞吐条件，GPU 查询可辅助判断着色器预算。日志为 `build/stage2-baseline-gpu.log`。

## 管线审计

| 阶段 | 找到的路径和现有口径 | 实机仍缺 |
|---|---|---|
| 网络接收 | `senkusha.c` 在连接初始化测协议 RTT。Takion 会处理接收间隙，解码器另有交付间隔统计 | 稳定游戏段的 RTT、接收抖动分布及真实断续情况 |
| 解码 | `ffmpegdecoder.c` 通过 VideoToolbox 解码；接口提供交付和 PTS 统计。PTS 由源速率与到达间隔估算 | 单独的压缩包入队到解码完成的 P50/P95/P99 |
| GPU 映射 | `QmlBackend::prepareFrameForPresentation` 经 `av_hwframe_transfer_data` 得到软件 NV12 或 P010，再由 libplacebo 上传。Direct Mapping 保留原有渲染路径，仍有 CPU 帧交接 | 实机下载、映射及上传耗时分布 |
| 光流 / 合成 | libplacebo 提交异步 GPU shader。Apple 路径走 compute；回收/尺寸变更有等待，CUDA/NVIDIA 专用分支另有信号量等待 | 实机同步等待及独立 GPU 阶段耗时。驱动计时的模拟回退已记录 |
| 渲染队列 | 原 2× 队列最多 3 个待处理帧，另有待呈现的真实帧。当渲染晚到，原路径使用 `max(due, now) + 半个源周期`，会把真实帧一起推迟 | 流量与输入一致时的队列峰值、覆盖和截止时间丢弃 |
| Swapchain / VSync | 当前 Vulkan swapchain depth 为 1。VSync 默认走 FIFO，关闭时请求 IMMEDIATE，有失败回退。代码已有 start-frame、submit 和 swap 时长诊断 | 固定 60 Hz 与 ProMotion 下实际选定模式和等待时间 |
| 呈现 / 音频 | P2.5 的 FPS 以新画面呈现调用除以日志窗口时长，另报 P50/P95/P99、计划生成数、队列峰值及超期跳过。音频独立缓存与播放 | 屏幕端帧率、唯一源帧率、音画同步偏差和手柄端到端延迟 |

当前仍有 PTS 跳变和恢复帧保护。GPU 合成对相同输入的离线读回误差为 0，现有应用没有统计内容唯一性。原着色器有局部遮挡和 HUD 保护，全画面场景切换回退当前停用。后台窗口的开销未测，尚无数据支持归因给它。

## P2.5 的行为

在候选版的 **Settings → Video → Frame Generation Latency** 选择 **Low Latency**。Balanced 保持原有调度，Low Latency 的生成缓冲固定为 0，待处理队列只保留最新一帧。真实帧的截止时间锚定到解码后的视频交付时刻；合成前估算剩余时间，合成提交后再检查，时间不足时直接显示真实帧。预算参考 GPU 分段计时并限制在 3–10 ms，另留 2 ms 给渲染提交。已有更新的源帧时，待呈现的真实帧可提前释放。这个策略会主动放弃一部分生成帧。现有成对插值仍需要等到后一张源帧，未引入运动外推。

此次没有自行启动窗口。新策略的实机延迟改善、平均呈现率及掉帧幅度仍待对照，旧基准的数据不能作为 P2.5 的成绩。

## HDR 与 4×

`scripts/test-stage2-hdr-decode.sh` 生成受控 1080p HEVC Main 10 夹具。VideoToolbox 把 30 帧全部解码为 P010。应用相同的 libplacebo 映射代码在 MoltenVK 上生成 `r16` + `rg16` 纹理，保留 10 位颜色、16 位采样、6 位移位、BT.2020/PQ、1000 nit mastering/MaxCLL 和 400 nit MaxFALL。此结果覆盖解码至映射。当前 2× shader 使用低精度亮度辅助纹理做光流，在 Y/UV 编码值分别混合，且当前入口绕过 HDR。P3 需要在 BT.2020 线性 RGB 上合成，携带相应色域、亮度标定和元数据，再实测 libplacebo 目标色彩、MoltenVK swapchain 和 XDR EDR。仅有色彩标志或高位深纹理无法证明 HDR 显示。 [Apple HDR 技术资料](https://developer.apple.com/documentation/metal/hdr-content) · [Apple Metal HDR 样例](https://developer.apple.com/documentation/metal/processing-hdr-images-with-metal)

现有 Y/UV shader 写死位移与混合权重 0.5，motion 和前后向光流本身在合成前已就绪。P4 可为同一次运动计算复用三组输出纹理，独立渲染 0.25、0.5、0.75。当前质量与 HUD 判断也基于中点，扩展时需核对不同时相的遮挡和权重。120 Hz 的 8.33 ms 是呈现节拍，720p 的无窗口 GPU 平均耗时只支持进一步试验，未测定多输出的 GPU 占用或物理呈现。

参考仓库已核验。原 Fork 可访问，为 AGPL-3.0。FzeNiX 链接返回 404，许可证与平台无法核实。SmoovPlay 可访问、MIT，公开要求 Windows 10/11，PS5 路径以 RIFE/TensorRT 为主，适合作为多时相调度参考，其公开数据不代表本机性能。 [原 Fork](https://github.com/SalihKocaturk/chiaki-ng-60fps) · [SmoovPlay](https://github.com/smoovplay/smoovplay)

## PS5 驾驶 A/B

1. 在同一段驾驶路线上，保持同一手柄连接方式、同一显示模式和亮度，分别跑一次 PS5 HDMI、PS5 串流关闭补帧、候选版 Balanced 2× Fast、候选版 Low Latency 2× Fast。每轮约 1–2 分钟，留出首次 shader 编译暖机。重复同一转弯和刹车点，记录转向修正、错过刹车点和可见停顿。
2. 固定 1080p SDR、VSync On、0 ms 为首轮对照。第二轮只改变 VSync。第三轮在系统设置中分别试固定 60 Hz 与 ProMotion。最后在 Balanced 下对照 0 与 8 ms 缓冲；Low Latency 固定 0 ms。
3. 要记录数据，可以自行从终端启动候选 App，并只保留以下统计行。先在 **Audio/Wifi** 勾选 **Show Stream Stats During Gameplay** 也可以快速确认当前在生成帧。

```bash
releases/p25/dist/Chiaki-ng-FrameGen-Sonoma.app/Contents/MacOS/Chiaki-ng-FrameGen-Sonoma \
  2>&1 | awk '/\[fgmeasure\]|\[framegen\] produced=|\[present\] swapchain_create|Senkusha determined average RTT/ {print; fflush()}' \
  > build/p25-ps5-stats.log
```

日志中的帧交付从视频硬件帧已转换、准备交给 GUI 后开始计时，终点为客户端呈现调用。要比较完整操作延迟，可用同一台高帧率相机同时拍摄手柄动作与 HDMI/Mac 屏的首个可见变化。HDR 发布前要用固定场景比较 SDR/HDR 各自开、关补帧；4× 应先验证 720p 再扩到 1080p。两项测试都需要统计真实帧、独立生成帧和显示节拍。
