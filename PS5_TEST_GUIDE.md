# PS5 局域网验收

1. 关闭正在串流的旧版客户端，打开 `dist/Chiaki-ng-FrameGen-Sonoma.app`。测试版与旧版可以并存。
2. 让 PS5 与 Mac 处于同一局域网。在 PS5 启用 Remote Play，并用原来用于串流的副账号打开配对页面。需要获取 PSN Account ID 时，在测试版使用外部浏览器流程。输入 PS5 显示的配对码，完成测试版注册。
3. 在 **Settings → Video** 选 **Vulkan**、**Direct Mapping**、**VSync**、**VideoToolbox**，或使用能自动选择 VideoToolbox 的 **Auto**。本轮使用 SDR 的 H.264 或 H.265。选择 **720p**，将 **Frame Generation** 开启、质量设为 **Fast**、缓冲设为 **0 ms**。应用若提示重启，重开后再连接。
4. 先选原生 30 FPS 游戏，分别测试固定机位下的移动、快速转镜和场景切换，再切换到 1080p。可沿用副账号串流、主账号及 DualSense 直接在 PS5 上游玩的方式。
5. 切换补帧关闭、720p Fast、1080p Fast 和 1080p Balanced。每组先观察稳定后的画面与音频；在稳定设置下连续运行 30 分钟。若对延迟敏感，记录同一游戏同一场景的开关对照。
6. 如需对照 HDR，选择 H.265 HDR。此时使用真实帧呈现。保留 HDR 配置后可切回 SDR 再测补帧。

可从应用的 Stream 统计叠层查看计划帧率及生成计数。也可在项目目录用终端启动本地 App，复现后退出，然后只提取统计行。

```bash
dist/Chiaki-ng-FrameGen-Sonoma.app/Contents/MacOS/Chiaki-ng-FrameGen-Sonoma \
  2>&1 | awk '/\[fgmeasure\]|\[framegen\] (sched|resources|compute optical flow)/ {print; fflush()}' \
  > build/ps5-framegen-stats.log
```

`[fgmeasure]` 的 `lat_avg_ms` 与 `lat_p99_ms` 是解码帧交给直映射渲染队列至客户端呈现的时间，`img_gap_p99_ms` 是新画面呈现事件间隔，`lost` 是按期望间隔估算的空缺槽数。反馈时给出分辨率、编码、快慢场景、是否开启 VSync、测试时长和统计行即可。请勿分享完整会话日志、配置导出、配对码、登录重定向地址或 PSN 凭据。
