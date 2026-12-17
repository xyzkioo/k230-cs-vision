# K230 RT-Smart C++ 3 线程二阶段象棋视觉工程

面向 **第十五届全国大学生光电设计竞赛（赛题 1：智能车光电象棋对抗）**，适配 **01Studio CanMV-K230（`2. RT-Smart SDK` 纯大核实时 C++） + 树莓派主控 + 差速底盘**。

## Ubuntu 解压与编译步骤

```bash
tar -xzf k230_chess_vision.tar.gz
cd k230_chess_vision
export K230_SDK_ROOT=/path/to/your/01studio_k230_rtsmart_sdk
./build.sh
```

编译成功后生成 `build_k230/main.elf`。

## 模型没训练前：上板自检 3 步走

1. 将 `build_k230/main.elf` 与 `sdcard_deploy/config.txt`（默认 `run_mode = 0` 无模型自检模式）拷进 K230 的 `/sdcard/`；
2. 一次性将 `sdcard_deploy/init.sh` 中的启动逻辑写入板子 `/bin/init.sh`；
3. 上电 2~3 秒自动运行：
   * 查看 K230 调试口输出 `Camera FPS=60.0`；
   * 树莓派跑 `python3 rpi_receiver/k230_uart_rx.py --port /dev/serial0 --baud 921600` 验证 60 Hz 零错包；
   * 查看 `/sdcard/calib_imgs/frame_0000.bmp` 调曝光并运行 `python3 tools/calibrate_homography.py --image frame_0000.bmp` 生成 `H` 和 `slot_roi` 填入 `config.txt`；
   * 改 `run_mode = 1` 连拍真车数据集；等 `.kmodel` 训好拷入 `/sdcard/` 后改 `run_mode = 2` 即为正式比赛模式。
