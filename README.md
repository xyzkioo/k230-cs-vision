# K230 光电象棋双阶段视觉系统（`black20b` + `AA56 v1`）

适配 **01Studio CanMV-K230（RT-Smart）** 的光电象棋赛双阶段实时视觉方案：GC2093 90 FPS 采图、YOLOv8n 448×256 全黑底两阵营检测、ResNet-18（`layer4-first`）96×96 14 细类按需分类、ST7701 800×480 横屏调试叠加、UART2 921600 `AA56 v1`（最多 32 目标，CRC16）对接上位机（树莓派 / 香橙派），支持 A/B OTA 安全开机自启。

- **实板性能**：空场稳态 **49.97 FPS**（`AvgInfer ≈ 19.5 ms`），有 9–11 个棋子多目标实测 **48.85 FPS**（`20.08 ms`），LCD 零丢帧。
- **离线模型指标（全黑底 33 图 695 框，K230 nncase INT8 仿真）**：一级 `det20` Precision **87.86%** / Recall **92.66%** / F1 **90.20%**；二级 `cls20b` 14 细类 Top-1 **96.12%**（筛选后 **97.65%**）。

---

## 目录结构

```text
.
├── README.md                  # 本说明
├── ARCHIVE_EXPERIMENTS.md     # 历史方案、对照实验、排障记录与已清理文件归档
├── AI_CONTEXT.md              # 详细研发与板端联调记录
├── ENVIRONMENT.md             # Python 运行环境说明
├── firmware/                  # K230 C++ 视觉固件源码（含 AA56 协议、ST7701 LCD、Pi 联调与标定工具）
│   ├── include/               # ai_pipeline.hpp, vision_aa56.hpp, piece_tracker.hpp, uart_protocol.hpp ...
│   ├── src/                   # main.cpp, ai_pipeline.cpp, camera_capture.cpp, debug_preview.cpp, uart_sender.cpp
│   ├── integration/           # AA56 树莓派监控/回放/单测脚本（monitor.py, test_monitor.py）
│   └── tools/                 # 单应矩阵标定脚本（calibrate_homography.py）
├── autostart/                 # 开机自启守护器、RT-Smart 入口汇编与 A/B OTA 打包/刷写工具
├── scripts/
│   ├── compile_k230.sh        # 一键交叉编译生成 vb-32.elf（依赖本地 deps/）
│   ├── stage1_black20/        # 一阶段黑底 det20 训练与导出脚本
│   └── stage2_cls20b/         # 二阶段黑底 cls20b 训练与导出脚本
├── deploy/                    # 当前板上实跑成品（含 SHA256SUMS）
│   ├── sdcard/                # vb-32.elf, black20b.cfg, autostart.conf, det20.kmodel, cls20b.kmodel, vision-autostart.elf
│   ├── ota/                   # 新板开机自启 A/B OTA 包（vision-autostart-ota.kdimg, ota-apply.elf）
│   └── pi_integration/        # AA56.md 协议规范、verify.py、K230-Pi-AA56.zip
└── weights/                   # 当前 black20b 方案的 PyTorch 最佳权重与 ONNX（便于微调与重新量化）
```

> **本地保留但不上传 GitHub 的大体积依赖（见 `.gitignore`）**：
> `deps/sdk/`（K230 MPP/nncase RT-Smart SDK）、`deps/riscv64-linux-musleabi_for_x86_64-pc-linux-gnu/`（RISC-V 交叉工具链）、`datasets/black20/`（全黑底优选数据集 562/35/33）、`.venv/`、`canmv_k230/`、`K230BurningTool_linux_x86_64_normal_v2.2.9/`。

---

## 快速使用

### 1. 日常更新固件 / 配置 / 模型（无需重刷 OTA）
将 `deploy/sdcard/` 下的文件通过 `adb push` 或读卡器放入 K230 的 `/sdcard/` 后重启即可：
- 开机启动入口：`/sdcard/autostart.conf`（两行：`/sdcard/vb-32.elf`、`/sdcard/black20b.cfg`）
- 紧急跳过自启：在 `/sdcard/` 新建空文件 `no-autostart`
- 查看运行日志：`/sdcard/vision-live.log`、`/sdcard/vision-autostart.log`

### 2. 新板首次安装开机自启（A/B OTA 槽位 B，保留原厂槽位 A）
将 `deploy/ota/` 和 `deploy/sdcard/` 文件拷入 `/sdcard/`，在板端 MSH 执行：
```bash
/sdcard/ota-apply.elf /sdcard/vision-autostart-ota.kdimg
reboot
```

### 3. 本地交叉编译固件
确认 `deps/sdk/` 和 `deps/riscv64-linux-musleabi_for_x86_64-pc-linux-gnu/` 就绪后：
```bash
bash scripts/compile_k230.sh
# 产物输出到 build/k230_board/vb-32.elf
```

### 4. 上位机串口联调（AA56 v1）
- 接线：K230 `UART2 TX (GPIO11 / 物理5脚)` → 上位机 `RX`，共地，3.3V TTL，**`921600 8N1`**。
- 详细字节定义与回放命令见 [`deploy/pi_integration/AA56.md`](deploy/pi_integration/AA56.md) 与 `firmware/integration/monitor.py`。

---

## 赛前待办
1. 用 `firmware/tools/calibrate_homography.py` 标定实车单应矩阵 `H`（当前 `black20b.cfg` 为单位矩阵，AA56 固定输出像素坐标 PX）。
2. 在真实赛道灯光下测试运动模糊，必要时将 `exposure_us = 0` 改为固定短曝光，并在正式赛时将 `[preview] fps` 设为 `0`。
3. 接上位机实测端到端 UART2 921600 收包与控制闭环。
