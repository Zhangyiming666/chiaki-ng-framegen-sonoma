# 本地构建

构建已在 MacBook Pro M2 Pro、macOS 14.3.1、Apple Clang 15、macOS 14.4 SDK 上执行。请从项目根目录运行。脚本使用当前 Command Line Tools，在项目内下载和构建依赖。首次从源码编译 Qt 会花较长时间，后续使用 Ninja 增量编译。

```bash
scripts/bootstrap-sonoma.sh
scripts/build-qt.sh
scripts/build-sonoma.sh
scripts/package-sonoma.py
scripts/make-dmg.sh
```

`CHIAKI_BUILD_JOBS` 可指定并行数。源码构建默认部署目标为 arm64 / macOS 14.0。依赖记录来自 `scripts/conda-osx-arm64.lock`，Qt 和 MoltenVK 存档核对 SHA-256，Fork 与 libplacebo 使用固定提交。构建路径可以包含空格，专用 pkg-config 包装器会转义头文件和链接路径。

`upstream/` 保留 v1.9.6 基准。实际修改在 `framegen-fork/` 的 `sonoma-arm64` 分支。将交付脚本与补丁复制到一个新项目目录后，bootstrap 会克隆固定版本并应用补丁。已经修改过的工作目录由当前 Git 状态决定，不会自动重置。

## 测试入口

```bash
scripts/test-videotoolbox.sh
scripts/test-offline.sh
scripts/test-presentation.sh
scripts/audit-app.py dist/Chiaki-ng-FrameGen-Sonoma.app --arm64-only
```

`scripts/test-presentation.sh` 会顺次打开测试版窗口并自动退出。`build/` 保留构建日志、Mach-O 清单、合成媒体与测试输出。`dist/` 存放本地开发签名的 App 与 DMG。打包器将 Qt 平台插件、QML 模块、GPU 驱动及所有应用链接的非系统库放进包内，再核对每个 Mach-O 的 arm64 架构、部署目标和依赖位置。

## 开源材料

`framegen-fork/` 含完整 Chiaki 修改源码、子模块和原许可证。Qt、libplacebo 和 MoltenVK 的固定来源见 bootstrap。App 的 `Contents/Resources/Licenses` 提供版权许可和依赖清单。此交付面向当前机器的本地开发与验证。对外再发布时需随发行形式提供相应源代码及所有适用许可材料，详见 `THIRD_PARTY.md`。

## 第二阶段并行构建

此分支默认写入 `build/p25-client` 和 `releases/p25/dist`。原 `dist/` 是用户实测的 P2 稳定版，另有 `releases/p2-stable/dist/` 封存副本。在迁移后的本机工作区，Vulkan Qt 与已安装依赖可复用，libplacebo 用当前路径重新配置。首次构建可用 `CHIAKI_MINIUPNPC_SOURCE` 指向已按源码 SHA-256 验证的本地 miniupnp 源码目录，以替代联网获取。

用 `scripts/test-stage2-hdr-decode.sh` 执行无窗口 HDR10 解码与 GPU 映射测试。候选应用的手动呈现探针另支持 `--offline-low-latency`、`--offline-vsync on|off`、`--offline-buffer-ms`。实际驾驶对照与指标定义见 `PHASE2_PERFORMANCE.md`。

## HDR 与 120 FPS 候选包

本分支默认编译到 `build/hdr120-client`，默认打包到 `releases/hdr120-throughput/dist`。`scripts/test-offline.sh` 执行 SDR/HDR 时相、PQ 和 1080p 60→120 GPU 验证。`PHASE3_HDR120.md` 记录实机步骤。
