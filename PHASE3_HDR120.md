# HDR10 与自适应 120 FPS 候选版

新版见 [120 FPS 吞吐量版](#120-fps-吞吐量版)。

App / DMG 位于 `releases/hdr120/dist`，配置域为 `local.chiaki.sonoma-framegen-hdr120`。P2 和 P2.5 安装包与配置保留。基于 `sonoma-p25-tested` 开发，源码在 `sonoma-hdr-fourx`。沿用 macOS 14.3.1 ARM64 工具链和固定依赖。

## 模式

**Settings → Video → Frame Generation** 提供 **Off / 60 FPS / 120 FPS (Experimental)**。**Game Source Cadence** 提供 **Auto / 30 FPS / 60 FPS**。源节奏用于决定倍率，原 **Settings → Stream** 的 30/60 FPS 决定向 PS5 请求的串流速率。

| 有效源帧率 | 目标 60 | 目标 120 |
|---|---|---|
| 30 | 2×，时相 0.5 | 4×，时相 0.25 / 0.5 / 0.75，可退到 2× |
| 60 | 原生直通 | 2×，可退回原生 60 |

Auto 在 NV12/P010 上传前比较可见数据和色彩属性，仅跳过字节相同的帧。源帧统计使用 24 个时间间隔和 42/51 FPS 迟滞阈值。60 FPS 视频中交替的精确重复帧能被识别为 30 FPS。编码后只有微小差异的画面可能保留，届时可手动选 30。4× 共用双向光流和运动场，每个时相独立写纹理。多时相路径加入短位移复查。测试中它修复了周期性纹理在四分之一时相反向跳动的问题，普通 2× 保留旧搜索。

Low Latency 继续用零缓冲与单帧队列。4× 计划在后一源帧交付后约 25 ms 显示真实帧，较 30→60 的 2× 多约一个 120 Hz 时隙。出现晚到相位时优先真实帧，刷新率不足及超期会降档。60→120 连续四次观测到提交过晚时会暂时回到原生 60 再重试。

## HDR 暗部核查

确认旧版在获取交换链图像后才给出色彩提示，HDR/SDR 切换可能仍使用旧交换链图像的颜色参数。候选版在切换时提前提示，再获取交换链图像。这个问题可以影响切换期间的画面，尚不能解释已进入稳定 HDR 后的发灰。

候选版按 P010 有限范围或全范围归一化，用 BT.2020 非恒定亮度矩阵恢复 RGB。时间域混合在 PQ 解码后的线性光中进行，再编码成 BT.2020/PQ FP16 RGB，并交给 libplacebo，HDR10 静态元数据沿用后源帧。光流继续使用亮度辅助纹理。运动补偿沿用原有空间取样，时间混合使用线性光。 读回验证有限范围代码 64 与全范围代码 0 都保持黑，测试峰值保留，合成相对线性光参考的最大 PQ 码值误差小于 0.00042。原生 HDR 可用 Off，无法识别的 HDR 表示和 HLG 保留原始呈现。实际 XDR 黑位、色调映射、高光及音画同步还需上机检查。叠层的 **HDR → HDR** 指输入与 Vulkan 交换链均报告 HDR 色彩空间。

## 无窗口 GPU 测试

暖机后，每对源帧的平均 GPU 查询与墙钟时间如下。测试不含 PS5 网络、解码队列、显示交换链或实际屏幕呈现。

| 条件 | 平均墙钟 / 对 | GPU 查询均值 / 对 |
|---|---:|---:|
| 1080p SDR 2× Fast | 6.25 ms | 5.50 ms |
| 1080p HDR10 2× Fast，有限范围 | 5.95 ms | 5.23 ms |
| 720p SDR 4× Fast | 5.65 ms | 4.91 ms |
| 1080p SDR 4× Fast | 8.91 ms | 7.72 ms |
| 1080p HDR10 4× Fast，有限范围 | 8.70 ms | 7.45 ms |
| 1080p HDR10 4× Fast，全范围 | 8.79 ms | 7.53 ms |

另外按 60 FPS 送入 1080p SDR 源帧对，逐对等待 GPU 完成。120 次的 P50/P95/P99 是 **10.12 / 13.99 / 17.24 ms**，**107/120** 超过 8.33 ms。该口径包含唤醒和逐对同步等待，反映保守的 GPU 就绪时间。不能据此直接换算屏幕有效 FPS。MoltenVK 的部分 Metal GPU 计时退回模拟，因此保留墙钟作为独立证据。日志在 `build/stage3-final-gpu.log`。

已通过 Chiaki CTest、源帧率判定测试、QML 字节码、GPU 多时相读回、161 个 Mach-O 的系统与架构检查、App 签名及 DMG 校验。PS5 实机的新画面呈现频率、P95/P99、截止时间丢弃率、音画同步和真实帧延迟仍待采集。

## 实机 A/B

1. 打开独立候选版并单独注册 PS5。保持 Vulkan 和 Direct Mapping，到 **Audio/Wifi** 勾选 **Show Stream Stats During Gameplay**。
2. 先测 1080p H.265 HDR。使用同一暗部及高光场景比较目标 Off 和 60，观察 HDR 状态、暗部层次、闪烁和延迟。
3. XDR 屏设为 ProMotion，依次比较 720p SDR 30→120、1080p SDR 30→120、1080p SDR 60→120 和 HDR 120。GT7 一轮将 **Stream** 设为 60。另做目标 60 的原生直通对照。
4. 如需记录，可从项目目录主动运行下列命令。终端只保存性能相关行。

```bash
releases/hdr120/dist/Chiaki-ng-FrameGen-Sonoma.app/Contents/MacOS/Chiaki-ng-FrameGen-Sonoma \
  2>&1 | awk '/\[fgmeasure\]|\[framegen\] produced=|\[present\] swapchain_create|\[hdr\] swapchain_hdr/ {print; fflush()}' \
  > build/hdr120-ps5-stats.log
```

`new_image_submit_fps` 统计新画面的客户端提交调用。`deadline_skips`、`duplicates`、`fourx_fallbacks` 和 `native60_fallbacks` 分别记录截止时间跳过、重复输入、4× 退档和原生 60 回退。解码帧交付到呈现调用的计时不包括屏幕扫描、控制器或 PS5 计算。

## 120 FPS 吞吐量版

独立 App 和 DMG 位于 `releases/hdr120-throughput/dist`。源码提交 `2d4bb1b7`，沿用 HDR120 的配对与偏好设置，与 P2.5 使用独立配置域。旧 App 和 DMG 已保留。当前分支的打包脚本默认输出到吞吐量版目录。

旧版 GT7 实机日志在有效输入约 60 FPS、目标 120 时，10 秒内因截止时间丢弃了 548 个中间帧，另有 45 个帧对处于原生 60 回退期。新画面提交速率约 60.4 FPS。新版取消 120 档的计算和提交截止时间、连续超期退档与基于 Qt 刷新率的降档。VSync 开启时用有界 Vulkan FIFO 逐帧呈现，已准备呈现的相位由 FIFO 定速，撤销相位之间的软件定时等待。VSync 关闭时用软件间隔控制提交。队列保留一组待呈现相位及最多一帧新输入，输入过快时替换尚未处理的旧输入。源时间戳断裂与渲染失败继续使用真实帧回退。

1080p 60→120 的 Fast 模式减少每像素运动候选，保留静态内容保护。关闭可选质量采样时省去一轮未用于合成的全局归约。中间帧按自身相位独立合成。此分支沿用原 HDR 线性光合成和色彩空间协商。

Sonoma 14.3.1 ARM64 上通过编译、CTest、QML 缓存编译、截止时间策略测试、MoltenVK 时相及 HDR PQ 读回、App 签名和 DMG 校验。重复跑无窗口 1080p SDR 测试时，60→120 Fast 逐对同步 GPU 就绪时间 P50/P95/P99 为 11.00/13.00/15.17 ms，普通 Fast 为 11.24/14.24/14.90 ms。吞吐量路径在该次测试中 115/120 对超过 8.33 ms。有限范围 HDR10 单中间帧批处理平均墙钟 5.35 ms/对。逐对同步与批处理都没有窗口、解码和显示输出，尚需 PS5 实机验证 120 提交、帧时间及 HDR 观感。日志见 `build/throughput-offline-repeat.log`。

实机验证使用内建屏 ProMotion、VSync、Vulkan、Direct Mapping、Fast、0 ms。GT7 选 60 FPS 串流，使用持续移动的赛道场景观察 `input`、`unique`、`generated` 和 `present`。120 FPS 下约 60 唯一输入帧应配合约 60 生成帧，约 30 唯一输入帧应配合约 90 生成帧。叠层统计的是新画面提交，物理显示输出需要实机验证。HDR 用同一暗部场景比较 Off、60、120，并记录叠层色彩状态。系统查询到内建屏 120 Hz、潜在 EDR 16，外接屏当前 100 Hz、潜在 EDR 1。
