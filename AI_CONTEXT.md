# K230 象棋视觉项目交接

最后修改：2026-12-17

## 工作区精简归档与 GitHub 私有仓库推送（2026-12-17）

整理并精简工作区至现行 `black20b` + `AA56 v1` 方案：保留 `firmware/`、`autostart/`、`scripts/`、`deploy/`（板上成品 `vb-32.elf`、`black20b.cfg`、`det20.kmodel`、`cls20b.kmodel`、OTA 包与 AA56 联调包）及 `weights/`（`black20` 一二级 `.pt`/`.onnx`）；本地编译依赖与数据集移至 `.gitignore` 忽略目录（`deps/`、`datasets/black20/`、`.venv/`、`canmv_k230/`、`K230BurningTool_*`）。历史实验与清理文件汇总至 `ARCHIVE_EXPERIMENTS.md`，共释放约 4.7 GB 旧实验/旧数据空间。验证 `scripts/compile_k230.sh` 从新目录完整交叉编译通过、`firmware/integration/test_monitor.py` 3/3 通过、`deploy/SHA256SUMS` 全部校验一致，并推送至私有仓库 `xyzkioo/k230-chess-vision`。

## 无线工具已合并（2026-12-16）

xyzkioo/orange-pi-wireless-dev 的 main 已合并 Linux 工具并推送，远端核对 dab5132。首页、Linux 手册和脚本标注 Linux WiFi Hotspot 与原作者 oblique，链接固定版本许可。

## Linux 双击入口（2026-12-16）

linux-wireless 分支 675d760 已推送。linux/ 下七个入口通过参数分发测试，实测 01 和 07。创建本机 SSH 别名 opi（192.168.78.213，已核对指纹），.local-hotspot 复用已有工具，.viewer 为本地查看器，均未上传。VS Code、VNC 和密码登录未完整复测。

## Linux 无线开发手册（2026-12-16）

~/Tools/orange-pi-wireless-dev 的 linux-wireless 分支已推送至 xyzkioo/orange-pi-wireless-dev，提交 2f3d9df，未合并 main。linux/README.md 与五个脚本通过语法和模拟参数检查，未上板复测。原桌面工具文件夹未改。

## 香橙派双热点（2026-12-15）

重启测试时 23:38:07 新 DHCPDISCOVER 和 ACK，23:41 ap0 关联时长 184 秒，192.168.78.213 ping 2/2，SSH 指纹一致。未发切网命令。电脑已连接 SCAUNET_1x，未核实板端开机瞬间可见网络。
23:34:13 主动切换成功。ap0 DHCPACK orangepi5pro 192.168.78.213，MAC 与板端一致。23:36 ping 2/2，SSH ED25519 指纹与手机网记录相同。电脑上行仍为手机热点，未验证重启自动选择。
23:32 上次 SSH 进程已退出且结果为空，热点仍在运行，板子手机侧 IPv6 可达。切换脚本改为按回车开始，保留 SSH 错误和退出码，待重试。
已打开 ~/OrangePi-Handoff/switch-lab.sh 交互 SSH，计划由板端 systemd 定时切至 OPi-Lab，失败尝试回手机。待确认认证及执行结果。
~/OrangePi-Handoff/verify-opi.py 通过本机交互核对 OPi-Lab 两端凭据，仅记录匹配状态到 verify-result.txt，电脑和板端均匹配，未修改网络。
SSH 已成功登录 orangepi5pro，证据 ~/OrangePi-Handoff/wifi-check.log。板端 wlan0 手机网 10.158.11.182，优先级 998，OPi-Lab 999，均自动连接。扫描可见 OPi-Lab 2447 MHz 信号 100。历史 23:10:14 连接失败 no-secrets，不能断定密码错误。未切网或修改板端。
SSH 复查：板端可达，未在默认 known_hosts 找到记录。按前次观测指纹固定到专用 board.known_hosts，严格验证通过，待板端用户密码认证。
手机热点下已用截图 MAC 核对板子 IPv6 fe80::8ecd:feff:fe42:78a5%wlp2s0，SSH 握手成功，待用户认证。~/OrangePi-Handoff/check-wifi.sh 为只读检查，输出 wifi-check.log。
新增可选 opi-follow.sh，已验证 status 两端均 2447 MHz。未启用、未实测切换。ap0 当前无关联，租约仅手机，板端连接原因需查 NetworkManager。
手机搜不到 OPi-Lab 时，iw 显示 wlp2s0 信道 8、ap0 信道 6。已修改 ~/Tools/wifi+热点/opi-hotspot.sh，启动时跟随上行 2.4 GHz 信道，其他情况保留 6。重启后实测两个接口均为信道 8，realme-GT-7-Pro 已接入，尚未确认香橙派。仅启动时选信道。
用户确认板子已连手机。关闭手机热点后观察 30 秒，ap0 接收计数为 0、无关联和租约。待用手机作为客户端验证 OPi-Lab 是否可见和可接入。
上板检查：电脑 OPi-Lab 已在信道 6 启动，首次观察时 ap0 无关联设备，DHCP 租约为空，尚未获得板端 IP 或测试 SSH。
按用户选择，开机或断线后优先 OPi-Lab (999)，其次哈基米南北路多 (998)，不抢占已有连接。~/OrangePi-Handoff/opi_dual.py 改自 OrangePi-Phone.zip，临时目录已测试权限、备份、优先级。已识别扩容后分区 61876469760 字节。首次 umount busy，已用 udisksctl 正常卸载并重试。22:59:15 已确认 .dual-verified 成功标记，旧首次配置已备份，两份配置已写入并回读，内核日志及 lsblk 确认卸载，待上板验证。

## 关机延迟与关闭热点（2026-12-15）

现路径 ~/Tools/wifi+热点，新增“关闭香橙派热点”和 opi-stop.sh，检查 ap0 地址后调用 create_ap --stop ap0。已验证未运行分支，未重开实机热点。上次启动日志 20:33:41 注销、20:34:10 unattended-upgr 延迟锁超时后关机，自动更新日志至 20:34:31 仍提示等待。当前 dpkg --audit 无输出。

## 临时热点测试（2026-12-15）

工具已移动到 ~/Tools/wifi+hotpoint，旧路径作废。启动器和脚本按自身位置解析路径。操作与故障排查见该目录 README.md。已在中文、空格和加号目录验证启动链及依赖解析，未中断原热点重启。

按用户要求已撤除桌面和菜单入口。文件管理器打开 ~/tools，双击“香橙派热点”（可执行文件，源码 opi-deps/launcher.c），调用 opi-launch.sh 和 opi-hotspot.sh。已验证程序启动和重复运行保护，原热点窗口 Ctrl+C 停止。

第三次热点启动成功。ap0 信道 6，192.168.78.1/24，wlp2s0 信道 153，Meta 保持在线。路由抽查 192.168.78.2 走 ap0，此地址仅为示例。暂未观察到板端 DHCP 租约或 SSH 登录。

第二次确认频段错配，工具跟随校园网选了 5 GHz，无法使用信道 6。已明确指定 --freq-band 2.4 -c 6，待第三次验证。
首次测试 ap0 创建后约两秒被移除，NetworkManager 报错 76，原因待确认。第二次改用独立临时 MAC，错误记录 ~/tools/opi-error.log，待核验。
~/tools/linux-wifi-hotspot 提交 ad674da，iw 和 hostapd 解包于 ~/tools/opi-deps。~/tools/opi-hotspot.sh 启动临时局域网，信道 6，电脑端 192.168.78.1，Ctrl+C 停止。已打开终端等待本地认证，未设自启。

## Orange Pi 5 Pro 首次联网（2026-12-15）

19:54:50 已确认 ~/OrangePi-Handoff/.wifi-verified 成功标记，配置写入并回读通过，lsblk 确认卡已卸载。下一步在 Windows 开启同名同密码热点后首次上板，待验证 IP 和 SSH，无需重复写卡。
本机 mt7921e 的 iw list 报告支持 managed 与 AP 并发，尚未实测。若留在 Ubuntu，可尝试独立虚拟热点接口，或以同名同密码手机热点替代。未改网络。
本机 Meta 已确认为独立 TUN，不占无线接口配额。保留 Clash 和校园网，建热点后需核对板端实际 IP 的路由及 SSH。
GitHub 调研：候选 lakinduakash/linux-wifi-hotspot 的 create_ap -n（仅局域网）。本机 MT7922，校园网 5765 MHz 信道 153，待验证 2.4 GHz 并发。未安装或启用热点。

首次运行失败，未写卡。复现 lsblk 未返回 children，已在主目录 OrangePi-Handoff/opi.py 加 --tree，原件 opi.py.orig。只读验证唯一匹配，已重开终端，写入仍待确认。

按 ~/OrangePi-Handoff/HANDOFF.md 走 Ubuntu 离线写卡、Windows 移动热点与 SSH。USB 整盘 62534975488 字节，ext4 分区 7144979968 字节，实查 orangepi5pro 1.0.8、内核 6.1.99，写入前仅有模板。已检查 opi.py 并打开交互终端，待用户本机输入。成功后 ~/OrangePi-Handoff/.wifi-verified 标记可供核对。未验证首次启动与 SSH。

## 数据帧核对（2026-12-14）

include/vision_aa56.hpp 编码 AA56 v1，目标点为框底边中点，长度 18+8N。src/main.cpp 只打印首包及序号 100、250 的启动样包。此次 ADB 15037 未发现设备，引用 build/deploy20/latest.log 历史记录。

## 香橙派 5 Pro 连接咨询（2026-12-14）

本机 Ubuntu 22.04 已通过 Wi-Fi 联网，有 SSH 客户端，当前未检测到有线网卡。若 5 Pro 已启动 Linux 并启用 SSH，建议先用网线接同一路由器。板端系统和连接用途待确认，尚未连接或修改设备。

已用 nmcli 确认本机 wlp2s0 支持热点，未实际开启。无路由器时，可在板端配置 Wi-Fi 连接电脑热点；若无显示器且未预设 Wi-Fi，可通过 USB 网卡和网线直连，电脑有线 IPv4 设为共享，板端用 DHCP。尚未确认板端镜像和外设条件。

## black20b 有目标运行补测（2026-12-14）

build/deploy20/latest.log 末 30 个统计窗口平均 48.85 FPS、20.08 ms，目标数 9–11，二级累计 104 次。无同步真值，不能推断召回率。当前红方仅己方进入二级，单位 H 尚未标定，需核查按像素原点排序与推板实际优先级。

## 当前板载自启 black20b（2026-12-14，覆盖下方历史状态）

/sdcard/vb-32.elf + /sdcard/black20b.cfg，一级 det20.kmodel，二级 cls20b.kmodel，均已回读比对并重启。LCD HUD 和 AA56 UART2 921600 保持原配置。build/deploy20/steady.log 15 个窗口平均 49.97 FPS，目标数 [0]，二级共调用 0 次。未核验棋子真值。ADB 记录 build/deploy20/adb.log，恢复旧版可将 build/deploy20/autostart.conf 写回 /sdcard/autostart.conf 后重启，旧模型和 mix18.cfg 保留。

## 全黑底二级复训（2026-12-14）

build/cls20/REPORT.md 与 sources.csv。新增 Windows 第二套 3243 个裁剪，A 共 6908，B 排除 234 个预测与标注冲突样本后 6674。INT8 14 类同集 cls18 670/695、A 661/695、B 668/695。models/black20-stage2-B.zip 已校验。保留板上 mix18.cfg 与 cls18，B 未上板，无独立 Windows 验证。Windows 分区已卸载。

## 用户指定保留全黑底 black20（2026-12-14）

首选数据集 datasets/black20/data.yaml，独立副本及 datasets/black20.zip 已校验，含 562/35/33 张和对应一级 best.pt、ONNX、kmodel。后续清理保留此版本。未删除其他数据、未切换板上 mix18。

## 黑底来源确认与 black20（2026-12-14）

用户确认 Windows 第一套红底，第二套和 18-001 全黑底。后续按来源区分，禁止用大面积红色直接判定红底。build/gallery/black20.html 更新用途。第一套隔离，第二套 236 张加 18-001 训练 162 张，含 28 张待核对阵营图。训练 398 原图加 164 派生图。build/black20/REPORT.md 及 models/K230-black20-candidate.zip。INT8 测试 F1 90.20%，当前黑棋 10/14、历史 5/24，不切换 mix18 自启。

## aug19 数据量复核（2026-12-14）

Windows 旧训练清单 675 张 + 18-001 去文件副本后 233 张，按 SHA-256 无交集合计 908 张，不含 Windows 验证与测试。旧图 574 张因至少一个大面积红色框整图排除（258 张仅部分红方框触发），另有 10 张无有效红方框、3 张目视排除，剩 88。新图扣 2 近重复、1 单独补测、35 验证、33 测试、28 训练疑似异常，剩 134。初筛不等同于确认不可用，未删除源图。

## aug19 一级增强复训完成，未切换自启（2026-12-14）

- 继续使用 mix18.cfg，旧一级配 cls18。build/aug19/REPORT.md、metrics.json 详列回归结果。models/K230-aug19-candidate.zip 已校验，仅为离线候选。全网络权重 build/aug19/full19/weights/best.pt，KPU 模型 det19full.kmodel。
- 88 张 Windows 旧训练图、134 张过滤后新图、168 张派生近景；恢复 Windows 增强并添加透视、模糊及遮挡。Windows 盘只读挂载后已卸载。4 帧实拍未参与训练和校准。
- 33 图 INT8 仿真 F1 为 90.74%，但当前棋盒黑方中心一对一命中 12/14、历史斜视 6/24，低于板上旧版 14/14、14/24。均为两帧累加，非独立棋子。后续需要实拍正式配色多角度样本。冻结版仅作对照。

## 一级增强复核（2026-12-14）

Windows det_2cls_384/args.yaml 与 build/train18/det_filtered/args.yaml 对比，Mosaic 0.7→0.4、HSV 0.015/0.7/0.4→0.008/0.34/0.32、scale 0.35→0.32。build/deploy18/scale_check.py 对两帧做 ONNX 缩放补边，0.28 阈值，新版原尺寸 0 框，半宽 2 框，旧版原尺寸 12–13 框。非增强消融，不能单独归因。未改变板端配置。

## 当前开机配置 mix18（2026-12-14，取代下方 vision18）

- 棋盒近景新版一级漏检，build/deploy18/2.bmp 同图浮点最高分 det18f 0.155，旧版 0.804，阈值 0.28。切回 det-448x256.kmodel，保留 cls18.kmodel，vb-32.elf + /sdcard/mix18.cfg 已回读并重启，AA56 红方。原 vision18.cfg 和 vision32.cfg 保留。
- build/deploy18/mix-steady.log 前 13 窗平均 48.08 FPS，12–13 个目标，AA56 样包含 10–11 个黑方记录，红方可能重复框。未核实逐子准确率。下次需加近景密集、多尺度实拍回归测试。见 compare.py、compare.log、adb.log。

## 18-001 新模型已替换并重启验证（2026-12-14）

- models/K230-18-001-AA56.zip 已校验，含 det18f.kmodel、cls18.kmodel、vision18.cfg。当前自启 /sdcard/vb-32.elf + /sdcard/vision18.cfg，旧模型及 vision32.cfg 原位保留。新配置仍用单位 H。
- build/train18/REPORT.md、metrics.json、manifest.csv、review.csv 记录核对与评测。入选 det_filtered/weights/best.pt（过滤 28 张可疑训练图）和 cls-best.pt。det18.kmodel 仅为未过滤对照。
- 33 张 695 框 nncase INT8 仿真，一级 F1 71.74% → 89.65%，二级标注裁剪全量 81.15% → 96.40%。正常编号 20 (1) 单独补测。后续需实机核对密集棋子、推板运动、缓存、UART 和帧率。

- build/deploy18/ 下 adb.log 记录 ADB 15037 部署，模型与配置逐字节回读通过。旧入口备份 autostart.conf，恢复时上传至 /sdcard/autostart.conf 并重启。steady.log 重启后 16 个空场窗口平均 50.23 FPS、19.35 ms，两模型加载成功，LCD HUD 提交，UART2 921600，3 个 AA56 日志样包 CRC 通过。无目标未触发二级，未接 TTL。build/train18/REPORT.md 为部署前离线评测。

## 工作区清理（2026-12-14）

- [清理清单](build/cleanup-20261214.tsv)记录 277 个文件，共释放约 2.05 GiB。已删核验过的下载包、审计复现副本及缓存，并按用户确认删除三次 YOLO11/26 训练的 24 个 epoch 检查点，保留每次 best.pt、last.pt 和训练记录。复现及回读文件的保留路径见清单。
- 当前 AA56 ELF、两份 kmodel、原始 PT 哈希复核一致，交叉工具链和 ADB 可用，串口解析单元测试通过。未修改板端或 Windows 文件。

## Windows 训练工程已找到（2026-12-14）

- 补充下文缺失信息。D:\Work\Vision_train\guangdiansai\k230_v2_experiment 中两份最佳 PT 与交接包 SHA-256 均一致。[本地副本](windows_training/k230_v2_experiment)含训练及导出脚本、参数和评测记录。保留 Windows 路径，train_yolo_compare.py 会删除重建数据目录，切勿直接在原工程运行。图片和标签保留在 Windows，本次只读挂载已卸载。
- Windows yolo_2cls_full 训练 675、验证 67、测试 30。[来源](windows_training/train_sources.csv)有 613 张哈希匹配，其余 62 张按文件名补全。[颜色初筛](windows_training/color_review.csv)第一套 436 张、第二套 239 张，大面积红色红方框分别为 4962/5321、456/1500。按导出脚本重建，一级前 40 张均来自第一套，二级 160 张来自前 7 张。Linux 的本地 test 不能视作此模型的独立测试。

## 红底棋子来源核查（2026-12-14）

- [报告与排除清单](build/color_audit/README.md)。比赛通知 PDF 第 7 页明确黑底红字、黑底白字。旧交接包已有红底白字，12 月 14 日的棋盒回放未加入部署模型。一级使用 calib_det 排序前 40 张做 INT8 校准，二级 120 张拟合及校准中 56 张初筛为大面积红色。两模型已在隔离目录复现并与 ADB 回读逐字节一致。
- 纠正此前仅用 SHA-256 排查的局限。120 张检测图库有 11 张与本地 test 高度近似，其中 7 张用于当前一级量化。原 YOLOv8 训练清单缺失。不可用旧划分作正式配色验收，另建按采集场次隔离的黑底真棋测试集。原始数据、板端和训练默认配置未改。

## 32 目标协议已经上板（2026-12-14）

- 用户确认正式棋子为黑底红字和黑底白字，已有支架。尚未完成装车标定。当前 AA56 v1，UART2 921600 8N1，红方，PX，N≤32。两次 ADB reboot 后均有 preload exec，LCD ST7701 和两级模型正常。按 [新联调包](K230-Pi-AA56.zip) 对接，取代下方第一轮状态。
- 当前 /sdcard/autostart.conf 指向 /sdcard/vb-32.elf 和 /sdcard/vision32.cfg，回读相符。原版 vb-all.elf / preview-full.cfg 保留原位。要恢复 AA55 可将 build/aa56/backup/restore.conf 上传为 /sdcard/autostart.conf 并重启。未刷系统。构建脚本 build/aa56/compile.sh，已准备本地交叉工具链、板载 revision 对应的 MPP 与 RT-Smart 库。
- [ADB 记录](build/aa56/adb.log)、[协议回验](build/aa56/verify.log)、[运行日志](build/aa56/steady.log)。板端合成 32 目标和 33 截断通过，棋盒历史图 KPU 重放 24 次检出 11～15 条均完整编码。重启后 53 个窗口平均 48.88 FPS，第 4 窗曾降至 19.9，最后 30 窗平均 49.52。CH340 本次未连接，仅从板端写成功日志核验样包，尚未验证 Pi 实际收包和正式棋子精度。

## Pi 两轮联调（2026-12-14）

- [视觉组回复](k230_chess_vision_v2_handoff/k230_chess_vision/integration/03-K230-回复.md) 和 [联调包](K230-Pi-联调.zip) 采用 03-K230.md，取代此前文本提议。板端保持 AA55、921600、PX、上限 6。Pi UART3 GPIO9 RX 直连待验。请使用 integration/monitor.py，旧 rpi_receiver 示例接线和 mm 命名不适用。
- 本地候选代码 [uart] uart_protocol = aa56，默认 aa55。见 integration/candidate.cfg。AA56 版本 1 仅 PX、禁槽口、H 单位阵，32 个目标、独立置信度、CRC16、细类 6/7，230400 时限频。主机 mock、C++ 样包、Python 733 帧历史实包回放及伪串口通过。未交叉编译或替换上板，实物精度及标定待验。

## K230 对树莓派联调回复（2026-12-14）

见 [F1 至 J 回复](K230_视觉联调回复.txt)。当前 921600 二进制、CRC8、像素坐标、最多 6 个目标。230400 文本、CRC16、32 目标、轴中点毫米坐标为待确认方案，未修改固件。

## 棋盒密集场景（2026-12-14）

build/box/display.png 为 LCD 实拍回读，N15 含鼠标滚轮误框。单独采集的 frame_0001/2.bmp 使用 replay.py 离线 FP32 复跑，红马两次通过，不能与实时逐帧对齐。已恢复原自启入口，restored.log 48 FPS。after.bin 241 包 CRC 通过，0/1/2 个红马分别 10/142/89 包，需排查重复框或误分类。未改部署配置。


## UART 屏显说明（2026-12-14）

CH340 接收实测 921600 8N1，5 秒 3224 字节，248 个空目标包，49.6 包/秒，CRC8 全过。空场样本 build/uart_rx/empty.bin，脚本 build/uart_rx/check.py。brltty-udev 抢占 CH340 后临时停止服务并重新绑定，重插可能复发。放棋后 build/uart_rx/pieces.bin 实测 5 秒 244 包，48.8 Hz，CRC 全过，每包均达 6 目标上限，类别字节仅 0x00、0x05、0x10，未核对实物。

01Studio 40 针排针的物理 5 脚（SCL2 / IO11）复用为 UART2 TX，3 脚（SDA2 / IO12）为 RX，6 脚 GND。

TX 为最近约一秒完整写入的视觉包数，非接收确认。小端 13+6N 字节，N≤6，空目标也发。当前 360p 448 配置 H 为单位阵，槽口关闭，接车前需标定。详见 include/uart_protocol.hpp 和 src/main.cpp。

## 开机自动启动实板落盘与重启验证（2026-12-06）

- 已通过板载官方 `/dev/ota` A/B 分区机制完成开机自启部署并重启实测通过，未修改原厂槽位 A（`ef7bd2b` 完整保留作 U-Boot 自动回退）。
- 升级 [vision_start.c](experiments/k230_vision_autostart/vision_start.c) 并交叉编译为 `rtapp.elf.gz`：默认等待 SD 卡与 ISP 标定文件就绪后，通过 `fork()` + `setsid()` 在独立会话中启动 `/sdcard/vb-all.elf /sdcard/preview-full.cfg`，父进程立即退出释放前台控制台（`adb shell` / `msh />` 开机即响应，不再像原厂 `smart_ipc` 那样卡住终端）。支持 `/sdcard/no-autostart` 紧急跳过开关，以及 `/sdcard/autostart.conf`（两行：ELF 路径、配置路径）免重刷切换启动目标；运行输出落盘至 `/sdcard/vision-live.log`，启动记录追加至 `/sdcard/vision-autostart.log`。
- 使用同代 01Studio OTA v1 兼容内核 `rtt-prerelease.bin`（`b7f1545`，与 `ef7bd2b` 同 TOC/MPP/OTA v1 ABI）与新 `rtapp.elf.gz` 打包为 [vision-autostart-ota.kdimg](build/k230_vision_autostart/vision-autostart-ota.kdimg)（2,227,906 字节），经 [ota_apply.c](experiments/k230_vision_autostart/ota_apply.c) 流式写入 `/dev/ota`，板端完成双分区回读 SHA-256 校验并切换至槽位 B。
- 实板 `reboot` 冷启动验证通过：设备自动上线，`version` 显示槽位 B `b7f1545`，无需 Ctrl-C 即可直接执行 MSH 命令；`/sdcard/vision-autostart.log` 记录 `preload exec /sdcard/vb-all.elf /sdcard/preview-full.cfg`；`list_process` 显示 PID 2 `/sdcard/vb-all.elf` 运行中；`/proc/umap/sysbind` 确认 `vicap 0/1 -> kd_vo 0/0` HDMI 预览送帧（`SendCnt=141`）；`/sdcard/vision-live.log` 稳定输出 **54.0–54.1 FPS**、平均推理 **17.7 ms**、UART2 `/dev/uart2 @ 921600` 写包 **54–55/秒**。见 [重启验证日志](build/k230_vision_autostart/reboot-verify.log) 与 [ADB 完整记录](K230_ADB_2026-12-06.log)。
- 后续按实机屏幕（01Studio 800×480 ST7701 MIPI LCD）更新 [debug_preview.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/debug_preview.cpp) 支持 `lcd`/`st7701`/`st7701_480x800`（自动 90° GDMA 旋转，`rot_buf_nr=3`）及 `st7701_480x854`、`st7701_480x640`、`hx8399`、`hdmi`/`hdmi_vesa`/`hdmi_auto`。更新 `/sdcard/vb-all.elf` 并将 `/sdcard/preview-full.cfg` 改为 `output = lcd`（未改动 OTA），再次 `reboot` 实测冷启动成功：`[Preview] Panel st7701 (800x480, rot90=1) pos=(80,60)`，`/proc/umap/vo` 确认 Video 层 0 和 OSD 层 4 均以 `Rot=2`、3 缓冲零丢帧（`NoBufDrop=0`）输出，吞吐维持 **54.0 FPS**、平均推理 **17.6 ms**、UART2 54–55 包/秒。见 [LCD 冷启动日志](build/k230_vision_autostart/postboot-lcd-live.log)。
- 针对用户反馈漏检，在 [camera_capture.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/camera_capture.cpp) 打印实机首帧 `chn0` 内存排布，确认 `stride=(640,640,640)`、`phys=(0x20000000,0x20038400,0x20070800)`、`diff=(230400,230400)` 与 `640×360` 紧密平面完全一致（排除了 RGB 平面错位）。将 `/sdcard/preview-full.cfg` 更新为 `exposure_us = 0`（开 ISP 自动曝光，画面均值 RGB 从过曝 `208` / p95 `253` 恢复到正常 `113` / p95 `142`）与 `det_conf_thresh = 0.30`，板端已重启生效，帧率保持 **53–54 FPS**。
- 实机测试贴边棋子时触发 K230 AI2D 硬件警告 `[Warn]: left padding is not supported when width <= 32!, may cause hardware panic!` 导致画面卡死。已在 [ai_pipeline.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/ai_pipeline.cpp) 修复 `make_padded_square_roi`（贴边时向内平移保持 `≥ 34×34` 完整正方形，取消 AI2D 左补边）并在 `run_stage2_classify` 增加 `w <= 32 || h <= 32` 防御拦截，重编上传 `/sdcard/vb-all.elf` 并重启 K230 验证恢复稳定运行。
- 完成代码全面审查并落地稳定性加固：修复 [camera_capture.hpp](k230_chess_vision_v2_handoff/k230_chess_vision/include/camera_capture.hpp) `LatestSlot::wake_all()` 条件变量无锁唤醒竞态；将 [ai_pipeline.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/ai_pipeline.cpp) 单帧推理路径中的 `.expect()` 全部替换为 `.is_ok()` 容错跳过并增加输出张量维度校验；为 [uart_sender.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/uart_sender.cpp) 增加非阻塞完整帧循环写与短重试防止半包；升级 [piece_tracker.hpp](k230_chess_vision_v2_handoff/k230_chess_vision/include/piece_tracker.hpp) `PieceClassCache` 为最近邻 + 同帧一对一防串棋 + 每 1.5 秒强制重验防误认锁死（本机 C++ 单测通过）；显式设置 [camera_capture.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/camera_capture.cpp) `chn0` `scale_enable`。已重编上传 `/sdcard/vb-all.elf`（回读一致）并实机验证 54.0 FPS、LCD 零丢帧、UART2 54–55 包/秒。
- 针对远距小棋子漏检，导出同源原生 16:9 模型 `512×288`（3024 anchor、0 灰边）与 `448×256`（2352 anchor、上下仅 2 px 灰边）。在 62 图 16:9 视角评测集上（`1409` 枚小棋子），`384×256` / `448×256` / `512×288` 的 FP32 小棋子召回依次为 **67.21% / 75.51% (+8.30 pp) / 79.56% (+12.35 pp)**，Precision 均约 83%。同步将 [camera_capture.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/camera_capture.cpp) 与 [debug_preview.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/debug_preview.cpp) 改为双分辨率通道（`chn0` 按配置输出 `640×360` 或 `1280×720`，`chn1` 保持 `640×360` 绑定 LCD 并自动缩放检测框），并将 [ai_pipeline.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/ai_pipeline.cpp) 二阶段最小边门控改为按画幅自适应（`max(16, 32 × H / 720)`，360p 下为 `16 px`、720p 下为 `32 px`）。板端开 ST7701 LCD + UART2 四档实测：`640×360 + 384×256` **54.0 FPS**（AvgInfer 17.7 ms）、`640×360 + 448×256` **50.0 FPS**（AvgInfer 19.5 ms）、`1280×720 + 448×256` **45.0 FPS**（AvgInfer 21.6 ms）、`1280×720 + 512×288` **38.5 FPS**（AvgInfer 25.3 ms）。当前已将板端默认 `/sdcard/preview-full.cfg` 切换为速度与远距平衡的 `640×360 + 448×256`（`/sdcard/det-448x256.kmodel`）并实机运行稳定 **50.0 FPS**（LCD 零丢帧、UART2 50–51 包/秒），见 [bench-448.log](build/yolov8_512/bench-448.log)、[board-448-live.log](build/yolov8_512/board-448-live.log) 与 [board-512-live.log](build/yolov8_512/board-512-live.log)。

- 针对用户实测多目标掉至 40+ FPS，进一步复查全链路并修复三处多目标隐蔽问题：1）[piece_tracker.hpp](k230_chess_vision_v2_handoff/k230_chess_vision/include/piece_tracker.hpp) 新增 **400 ms 失败冷却**（`is_in_cooldown`/`record_failure`）防止二阶段 `<0.55` 拒识的远/糊棋子每帧死循环抢占预算并饿死后方棋子，同时在无二阶段预算（`allow_reverify=false`）时保持已确认棋子不断链不闪烁，重验周期放宽至 `3000 ms`；2）[ai_pipeline.cpp](k230_chess_vision_v2_handoff/k230_chess_vision/src/ai_pipeline.cpp) 将 360p 二阶段最小边调至 `22 px`（720p 保持 `32 px`），并限制进入 NMS 的最大原始框为 `128` 防止强反光触发 O(N²) 尖峰；3）将 `/sdcard/preview-full.cfg` 二阶段模型切至轻裁版 `/sdcard/cls-layer4-first.kmodel`（2.60 ms/次）。已重编上传 `/sdcard/vb-all.elf` 与 `/sdcard/preview-full.cfg`（逐字节回读一致），实板 `--probe-stage2` 每帧满载二阶段稳定 **45.0 FPS**（`AvgInfer 21.55 ms`），正常活态稳定 **50.0–50.1 FPS**（`AvgInfer 19.48 ms`，LCD 零丢帧），日志见 [board-448-cooldown-live.log](build/yolov8_512/board-448-cooldown-live.log)。

## 两级推理、UART2 与 HDMI 联调（2026-12-06）

- K230 后台运行 `/sdcard/vb-all.elf /sdcard/preview-full.cfg`，VICAP 640×360，YOLOv8n 384×256，原版 ResNet-18 96×96。二级在正常模式对合格己方候选按缓存及每帧 1 次的预算触发，关闭槽口。HDMI 独立输出，OSD 12 FPS，左上显示实测 FPS、检测数 N、当前帧二级调用 S2、最近一秒 UART 写包数 TX。有分类结果时在框旁显示类别缩写。
- Linux termios 的 TCGETS 在板载串口驱动返回 invalid cmd 0x5401。切到同版 SDK UART HAL 和 01Studio 的 FPIOA UART2 GPIO11 TX、GPIO12 RX，设置并回读 921600、8N1。板端正常联调约 54 FPS，UART 写包约 54–55 个/统计窗。未接收侧核验，H 仍是测速用单位矩阵，尚未完成实车标定。
- 单独以 `--probe-stage2` 强制二级跑中心 ROI，确认两级同跑约 45 FPS、UART 写包约 45–46 个/窗。探针不将结果当作棋子发包，测试后已停止探针并恢复正式调试模式。使用 VO 写回从实际合成输出获取 [正常联调截图](build/k230_preview/vision-live.png) 和 [二级探针截图](build/k230_preview/vision-probe.png)。
- 原始 VICAP 抓图在固定曝光、自动曝光及增益 16 的对照中都近黑，说明此时的黑底已出现在 OSD 之前。当前视野无可辨识棋子，真实目标框、二级真棋分类及树莓派验包需现场联调。见 [ADB 联调日志](K230_ADB_2026-12-06.log#L4543)。

## K230 HDMI 双路调试预览（2026-12-06）

- 新增可选 `[preview]`。在板端部署使用 VICAP dev0 chn0 做 RGB 推理，chn1 的 640×360 NV12 直接绑定 VO 视频层，OSD 独立刷新，默认用 HDMI 配置每秒 12 次。OSD 只消费最近的检测框，不等待显示缓冲；结果时间戳超过 100 ms 时清空。视频与检测框来自独立通道，尚未实现传感器序号逐帧配对。配置没有预览段时，预览默认关闭。
- 已通过主机构建和按板载 MPP 版本交叉编译，独立部署并逐字节回读 `/sdcard/vb-preview.elf`，以 `/sdcard/preview-hdmi.cfg` 启动调试。驱动确认 1280×720 HDMI、视频层 0 和 OSD 层 4 均在接收帧，`/proc/umap/sysbind` 确认 VICAP 0/1 到 VO 0/0 的绑定。LT9611 在初始化时报告 MIPI 行数警告，尚未现场目视确认 HDMI 图片和棋子框。实体 HDMI 调试已在 MSH 后台启动，并在退出旧 ADB 会话后从新会话读到驱动统计。此配置关闭 UART 和二级分类。
- 使用同一 ELF 和模型，分别关闭、打开 HDMI 预览，各取 13 个稳定窗口，实测 54.001 / 54.003 FPS，平均推理主体 17.134 / 17.633 ms，增加约 0.50 ms。本轮场景无检出框且 UART 关闭，暂不代表有棋子、持续绘框或实车控制时延。板端测试 CSV 与驱动计数在 `build/k230_preview`。见 [ADB 启动及驱动记录](K230_ADB_2026-12-06.log#L4240)。

## 屏幕预览评估（2026-12-06）

- 当前测速和交接主程序为 headless，UART 只发目标坐标、阵营、类别和置信度，不发画面。优先在树莓派用现有消息画俯视示意或状态，以独立刷新线程消费最新结果；若需要原相机画面加框，使用独立视频输出或预览流程，限制预览刷新并确保显示不占用推理帧缓冲。关闭或开启预览的检测 FPS、视觉到控制 P95 延迟尚未实测。本轮仅评估，未改程序和板端。

## 推板真车视觉方案复评（2026-12-06）

- 保留 (640×360) VICAP、90 FPS 采集设置、YOLOv8n (384×256) 为真车速度基线。约 60 FPS 是板端纯检测场景，真实棋子、UART 和车辆运动的延迟未验收。矩形模型在有效 16:9 画面尺寸不变的条件下有实测速度收益，但原生 16:9 INT8 小棋子对照只有 4 张图，需车载真场景确认目标持续率。
- 核实测速配置已关闭 `enable_slot_check`，遗留 `slot_roi=520,560,240,160` 也完全在 640×360 画面下方。槽口缓存不解释现有测速，开放式推板不应以该分支为性能优先项。先核对树莓派实车控制触发条件。当前棋子分类缓存按同阵营距离取首个匹配，命中会移动缓存位置并刷新时间，未做同帧一对一分配；推板旁密集和遮挡场景应优先验证串棋，分类结果宜绑定已选目标轨迹，疑似换目标时重认。
- 测速和交接模板的 H 都为单位矩阵，坐标不能据此解释为实车毫米。源码投影的是检测框底边中点，验收要校准其与棋子实际地面圆心的偏差，并验证进球全轮廓与退车后驻留。若采用按分值抢棋，还需区分现有 `Minor` 合并的 1 分和 2 分档，检查源码中 Unknown 2 分、Minor 1 分的排序影响。
- 建议先按原二级模型建立端到端真车基线，再 A/B 比较轻剪枝和按目标触发分类。验收覆盖密集邻棋、近场遮挡、推行侧滑和完整越线，记首次对准成功率、错误换棋或重认、整棋入区成功率、120 秒终局得分和视觉到控制 P95 延迟。本轮仅复评，未改代码或板端配置。

## 推板方案与槽口功能评估（2026-12-06）

- 用户采用普通推板。按随附 2026-11-17 实物赛道细则，PDF 第 4–5、8 页，推板可用于使棋子贴地滑动，不能铲起、覆盖、承托或夹持。车体在全过程含推板的长宽高均不超过 300 mm，整车小于 2.5 kg。常规赛以终场己方棋子完整进入己方球门、无压线且直接接触比赛面为准。
- 若车头为开放式推板，现有 `slot_roi` 的每帧二级分类不宜作为默认路径。该分支会提前 `continue`，使 ROI 内的棋子不进入普通目标列表，并绕过该列表的二级预算。应先核对树莓派实车控制是否依赖 `slot_status`，再关闭槽口检查或改为推板前方接触/跟踪状态；分类在接触前触发，贴近后依赖目标跟踪，失去目标或改变身份时重新确认。本轮只评估，未改代码与板端配置。
- 按赛题优先验收完整推入、错推和推板遮挡后的丢棋。67 mm 棋子的中心应离球门内边界超过半径 33.5 mm，再加定位裕量。现有粗类 `Minor` 合并相/仕与兵，若用于按分选棋应区分 2 分和 1 分档；马与炮同为 3 分。

## 二级分类带标签精度对照（2026-12-06）

- 使用 `datasets/guangdiansai_eval_clean` 的 57 张有 14 细类标注的项目测试图。图像等比缩放填入 640×360，按真值框执行板端同口径的 1.12 倍方形裁剪，并使用真值阵营计算粗类。1510 个已标注目标中，534 个满足应用框短边 ≥32 px 的二级门槛。按板端阈值 0.55 判粗类，拒识计入分母。该评估单独测二级分类，未计入检测漏检、框漂移或阵营判断错误。见 [评估脚本](experiments/k230_cls_model/evaluate_labeled.py)。
- FP32 原版 / 只去最后一个残差块 / 去整个 layer4 的细类 top-1 为 94.01% / 93.45% / 87.08%，粗类全样本正确率为 94.38% / 93.45% / 84.27%，分别拒识 19 / 17 / 60 个框，错误放行 11 / 18 / 24 个框。32–48 px 子集有 364 框，三档粗类分别为 96.70% / 95.88% / 85.16%。同源仅缩输入至 80 / 64 的粗类为 93.45% / 88.20%。见 [全量 FP32 原值](build/k230_cls_model/accuracy-fp32.jsonl)。
- nncase INT8 仿真按每类 4 个框抽取同一批 56 个标注样本，三档细类分别命中 51 / 51 / 45，粗类 50 / 48 / 46，32–48 px 子集粗类 34 / 32 / 30（37 个框）。57 张图的字节哈希均存在于项目 YOLO test，无一与该 YOLO train 或 val 重复；原始 ResNet 的训练样本清单未知。见 [INT8 抽样结果](build/k230_cls_model/accuracy-int8.jsonl)。
- 更新模型候选优先级。只去最后一个残差块在带标签集上更接近原版，且板端每次分类耗时 2.60 ms，低于原版 3.90 ms。去整个 layer4 的 40/40 来自校准图库、仅衡量与原模型的输出一致性；在项目标注集上下降 10.11 个百分点，暂不建议替换原版。默认模型未修改。

## 二级 ResNet-18 裁层对照（2026-12-06）

- 对 96×96 的 14 细类 ONNX 逐层统计，原模型 333.10 M 卷积 MAC，layer4 占 75.50 M MAC 及约 75% 的卷积权重。保留前部已训练权重，从不同阶段截取特征，接全局平均池化和线性头，用 120 张无标签校准图拟合原模型 logits，再用同一批图做 INT8 校准。按文件 SHA-256 去重，另留 40 张只做一致性检查。见 [导出脚本](experiments/k230_cls_model/shorten_resnet18.py)。
- 相同 90 FPS 采集、640×360 VICAP、384×256 检测、96×96 分类输入，固定中心 ROI 每帧跑一次二级。完整 ResNet-18、保留 layer4 首块、保留完整 layer3、保留 layer3 首块的 KPU 分类 run 分别为 3.501 / 2.310 / 1.284 / 1.047 ms，分类总耗时 3.898 / 2.600 / 1.737 / 1.304 ms，整链 50.01 / 54.00 / 54.00 / 54.03 FPS。各档取第 3–15 个窗口，均正常退出。见 [实测统计](build/k230_cls_model/summary.jsonl) 和 [ADB 命令与回显](K230_ADB_2026-12-06.log#L3815)。
- 保留完整 layer3 的 INT8 模型 2.75 MiB，板端 `/sdcard/cls-layer3-end.kmodel` 和 `/sdcard/rect-90-cls-layer3-end.cfg` 已上传并逐字节回读。40 张留出图上的 INT8 细类及带置信度门控粗类与原模型均一致；FP32 人工模糊和 32 px 降采样各有 1 张粗类偏离。只保留 layer3 首块的 FP32 粗类一致性从原图 38/40 降为降采样 33/40、模糊 34/40；裁到 layer2 原图仅 22/40，未上板。模型均作为实验候选，默认 96×96 分类模型未替换。留出图无真值、来自同一校准图库，仍需带真实棋子的现场质量验证。

## 90 FPS 配置及二级分类输入对照（2026-12-06）

- ADB 15037 部署并回读验证 `/sdcard/rect-256-90.cfg`，只把之前的矩形检测配置改成 `fps = 90`。没有替换原默认配置。用同一份板端 ELF 纯采集、关闭保存和 UART，各取 7 个窗口，60 配置与 90 配置均报告 CaptureLoop 90.0 FPS，均正常退出。这个结果修正了此前对 60 配置实际限帧的推断。计数口径为成功取帧，未记录 CSI 硬件帧序号。开启矩形检测后吞吐为 60.02 FPS。见 [ADB 完整记录](K230_ADB_2026-12-06.log#L3268)。
- 二级固定中心 ROI 探针，在相同 90 FPS 摄像头配置下每帧强制分类 1 次。保留 ResNet-18 同一权重、缩小输入并用同一批 160 图重编 INT8。96 / 80 / 64 三档的二级每次总耗时 3.899 / 3.651 / 3.504 ms，其中分类 run 为 3.499 / 3.344 / 3.206 ms。整链吞吐 50.02 / 51.31 / 51.38 FPS。分段按处理帧数加权，每档用第 3–15 窗。三档均正常退出；各档没有真实检出框，探针不评估缓存命中或识别准确率。
- 在无标签的 160 张校准图上，FP32 与 96 基准的细类 top-1 一致性为 80 档 160/160，64 档 158/160；以基准预测阵营计算的粗类一致性相同。每四张抽一张跑 INT8 模拟，细类 top-1 和带置信度门控的粗类一致性均为 80 档 40/40、64 档 39/40。80/64 已上传为独立实验模型及配置，未替换 96 基准。见 [分类测速汇总](build/k230_rect_autoboot/board-results/summary-90-stage2.jsonl)。
- 二级优化优先减少重复调用。现有棋盘路径缓存需两次一致后命中，槽位路径每帧分类且绕过上限。以实测 15.52 ms 纯检测和 3.90 ms 每次二级估算，60 FPS 的平均预算只够约 0.29 次分类/帧，需在有棋子和移动场景统计缓存命中、未命中及每帧调用数，再验证预算与分类时效。

## GC2093 采集帧率确认（2026-12-06）

- 板端 `list_sensor` 已列出 CSI2 枚举 35，GC2093 1280×720、90 FPS、双 lane。现有应用按 `fps = 60` 给 VICAP 输出通道设置帧率，VICAP 输出尺寸为 640×360。相机代码中请求达到传感器模式帧率时，通道 fps 字段设为 0，使用模式本身的帧率。上一轮的 60.01 FPS 是检测吞吐，采集线程的软件计数不足以确认实际独立帧率。尚未实测取消通道限帧后的独立帧率。见 [板端模式清单](K230_ADB_2026-12-06.log#L1605)。

## 矩形输入实板测速完成（2026-12-06）

- 在同一 ADB 交互会话发 Ctrl-C，等 Smart IPC/RTSP 完成退出后再发 `version`，板端返回 SDK 版本及 `msh />`。复用现有固件，未烧录。完整经过见 [ADB 命令和返回](K230_ADB_2026-12-06.log#L3053)。
- 修正启动器两处 RT-Smart 兼容性问题。对子进程 ELF 和配置使用绝对路径，使用板载 RT-Smart 内核的 waitpid 接口避开 SDK musl 的 wait4 空实现。ADB 15037 上传并回读校验 `/sdcard/rect-board.elf`，交互触发后在 SD 卡写成两份日志和状态。两次退出码均为 0，状态为 `both benchmarks completed`。原 `rect-boot.elf` 及失败记录留在板上。
- 同一 `vb-profile.elf`，摄像头 640×360、同源 YOLOv8n 权重、关闭二级分类和 UART。每档取第 3 至第 15 个窗口，FPS 按窗口均值，分段耗时按处理帧数加权。方形 / 矩形输入分别为 46.87 / 60.01 FPS，推理主体 21.117 / 15.510 ms，检测 run 19.903 / 14.435 ms，AI2D 1.088 / 0.977 ms，图像排队 5.618 / 3.880 ms，取帧阻塞 15.704 / 13.525 ms。两档测量场景均无检测框。见 [SD 卡回读日志和汇总](build/k230_rect_autoboot/board-results)。
- 更新了 [自启载荷包](build/k230_rect_autoboot/k230-rect-autoboot-payload.tar.gz)，defconfig 指向已实测的 `/sdcard/rect-board.elf`，文件清单校验通过。现有固件上验证的是 ADB 触发后程序自动顺序执行和写卡，开机触发仍未验证。

## USB 重连及 BurningTool 复查（2026-12-06）

- 重连后 ADB 15037 在线，transport ID 变为 39。`version` 只有回车回显，5 秒后退出 124。`rect-256.cfg` 成功读回且逐字节一致，`rect-boot.status` 仍不存在。见 [本次 ADB 命令和返回](K230_ADB_2026-12-06.log#L3029)。
- 找到项目内 Linux x86-64 K230BurningTool v2.2.9，`ldd` 未报告缺失库。板卡当前枚举为应用固件的 `1209:abd1`，未识别到 [嘉楠烧录指南](https://www.kendryte.com/k230_rtos/en/main/userguide/how_to_flash.html) 中的 Boot ROM USB `29f1:0230`。项目内未发现 `.kdimg` 或 `.img` 固件，已有自启 defconfig 和载荷包。此次仅检查文件、依赖和当前模式，未打开图形界面或写入设备。

## 沿用现有固件复查（2026-12-06）

- 用户确认沿用现有固件手动启动。ADB 15037 显示板卡在线，transport ID 为 38。用 `shell -tt -e none` 启动 `/sdcard/rect-boot.elf` 超时退出 124，板端无回显。随后三次 ADB 拉取均能收到板端文件不存在的应答，`rect-boot.status` 和两档测速日志均未生成。本轮没有取得实板数据；主机 sysfs 仍只看到之前的 USB CDC 串口 `/sys/class/tty/ttyACM0`。待可用 MSH 控制台接入后，从 SD 卡现场启动已上传的程序。详见 [ADB 实际命令和回显](K230_ADB_2026-12-06.log#L3002)。

## 矩形测速开机执行试验（2026-12-06）

- 按板载 `revision.txt` 对照 RT-Smart 提交 `931b74a85b0e5013166bb560587294542bba3844`，启动代码挂载分区后读取板卡配置，最终使用编译期 `CONFIG_RTT_AUTO_EXEC_CMD`。该版 SD 卡配置解析只处理 `auto_resize`，无 `/bin/init.sh` 或 `/sdcard/init.sh` 搜索执行逻辑。对应 01Studio 官方 defconfig 默认预加载 Smart IPC；板上未发现上述两个脚本和 MicroPython 启动文件。
- 交叉编译并上传 `/sdcard/rect-boot.elf`。程序只运行一次，以独占的 `rect-boot.status` 标识运行，依次执行板上 `vb-profile.elf` 搭配 `rect-384.cfg` 与 `rect-256.cfg`，分别把 stdout/stderr 写入 `rect-384-boot.log`、`rect-256-boot.log`。本机替身测试通过了两档顺序执行、错误停止和第二次启动不覆盖。板端回读 SHA-256 与本机一致，尚未验证 RT-Smart 下 fork/exec 运行行为。
- 基于板载 SDK 主仓提交的 01Studio 默认配置，生成了 [实验 defconfig](build/k230_rect_autoboot/k230_rtos_01studio_rect_autoboot_defconfig)，仅将自动执行命令改为 `/sdcard/rect-boot.elf`。这是本机配置文件，未编译固件镜像或刷写板卡。要进行首次开机自动执行验证，须构建并启动含此配置的固件，优先用备用启动卡保留当前环境。
- ADB 15037 手动启动用作冒烟验证，超时 124，板端状态文件和两份测速日志均未生成。源码见 [experiments/k230_rect_autoboot](experiments/k230_rect_autoboot)，逐条命令见 [开机执行试验日志](build/yolov8_rect/adb-autoboot-probe.log)。
- 再次尝试启动时，在 ADB 交互会话发送 Ctrl-C，板端回显 `RTSP service stopped` 和 `RTSP thread exited`，证实之前前台运行着 RTSP 示例。退出后未出现 MSH，ADB 一度掉线；重置 USB 链路后重新上线，`version` 仍超时，复查无 `rect-boot.status`。主机仅检测到内部 NVMe，未发现可用于自启验证的备用启动卡。生成 [开机测试文件包](build/k230_rect_autoboot/k230-rect-autoboot-payload.tar.gz)，含 defconfig、两个 ELF、三份模型、两份配置和文件校验清单，为构建镜像准备的载荷。见 [启动与恢复日志](K230_ADB_2026-12-06.log#L2910)。

## SD 卡本地测速记录（2026-12-06）

- 嘉楠 [HelloWorld 指南](https://www.kendryte.com/k230_rtos/zh/main/userguide/helloworld.html) 将 ELF 放到 `/sdcard/app/` 后由板端运行；[自动运行指南](https://www.kendryte.com/k230_rtos/zh/main/userguide/how_to_use_fast_boot.html) 说明启动命令由固件 `CONFIG_RTT_AUTO_EXEC_CMD` 配置。当前会话未修改板端自启或固件。
- 交接工程新增可选的 `main.elf <配置> --log <新 CSV 路径>`，限 `run_mode=2`。16 秒内按约 1 秒窗口汇总帧数、FPS、总推理、检测 AI2D 和检测 `run()` 耗时，采样结束后一次写卡。模式下关闭 UART，拒绝覆盖现有 CSV。
- 使用 `-DK230_HOST_MOCK=ON` 构建并运行两档，均生成 15 个有效 CSV 窗口；验证了已存在文件和缺失配置的失败路径。输出明确标记 `backend=host_mock`，不能作 KPU 实测。
- 已用板端 ADB `cp` 测试命令执行与回传的区别。将 `rect-256.cfg` 复制为独立探针文件的命令超时 124，随后 ADB 拉取确认新路径不存在。当前仍缺可用启动入口，新源码尚未交叉编译并部署到板端。见 [板端写文件探针](K230_ADB_2026-12-06.log#L2843)。

## YOLOv8n 矩形输入对照（2026-12-06）

同一交接权重独立导出 `384×384` 和 `384×256`（宽×高）。两份 ONNX 均有 64 个 Conv，实跑 ONNX 取各层输出形状计算卷积 MAC，分别为 1.5550 G 和 1.0367 G（-33.3%），输出候选从 3024 降到 2016。随机输入比对新方形导出与交接原 ONNX，最大坐标误差约 0.000061 px、得分误差小于 0.000001。640×360 采集的有效模型图像在两档都是 384×216，上下各由 84 px 灰边减至 20 px。

| FP32 评测视图 | 图像数 | 方形 / 矩形 F1 | 方形 / 矩形小棋子召回 |
| --- | ---: | ---: | ---: |
| 原始混合比例测试集 | 62 | 83.24% / 79.72% | 84.33% / 73.69% |
| 同批图等比放入 640×360 画布，保留全部标注 | 62 | 74.06% / 74.27% | 66.71% / 67.21% |
| 原生 16:9 测试子集 | 4 | 90.00% / 90.12% | 59/67 / 60/67 |

混合比例组只有 4 张达到宽高比 1.5，其他图使用矩形输入时有效图像也被缩小。画布组控制两档使用相同有效尺寸；原生 16:9 组仍需用更大的真车场景复测。本轮尺寸收益适用于固定 16:9 采集链。

同一批 40 张校准图、nncase 2.11、NoClip UINT8。4 张原生 16:9 图的 INT8 仿真，两档都命中 70/80 个目标、小棋子 57/67，方形 / 矩形 F1 为 87.50% / 86.96%。两套模型及配置已经 ADB 15037 上传至 `/sdcard/rect-{384,256}.*`。其余配置沿用 640×360 纯检测，矩形 kmodel 回读 SHA-256 与本机一致。两次 ADB 启动 `vb-profile.elf` 均超时 124，设备仍在线且可同步文件，未取得 KPU 实板耗时。

- 脚本位于 [experiments/yolov8_p3](experiments/yolov8_p3)。ONNX、kmodel、配置、评测及 ADB 回显位于 [build/yolov8_rect](build/yolov8_rect)。
- 重新插拔 USB 后复查，ADB 15037 识别设备在线，`rect-256.cfg` 回读与本机逐字节一致。MSH `mount` 仅回显并超时 124，交互 `version` 仍无命令结果，测速继续受板端命令会话阻塞。见 [复查日志](K230_ADB_2026-12-06.log#L2775)。
- 用户按板载 Reset 后，ADB 重新枚举且仍可回读 SD 卡配置，`shell -tt mount` 依旧超时 124。USB CDC 备用控制台为 `/dev/ttyACM0`，当前用户缺少访问权限，临时 ACL 操作需要本机管理员密码，本轮测速仍无板端数据。见 [Reset 后复查](K230_ADB_2026-12-06.log#L2795)。
- 用户授权后，已成功打开 `/dev/ttyACM0` 并以 115200 发送回车，未收到 MSH 提示符。sysfs 确认它与 CherryADB 都来自同一个 USB 复合设备，主机暂未检测到独立 USB-UART；[嘉楠 ADB 文档](https://www.kendryte.com/k230_rtos/en/v0.8/advanced_development_guide/how_to_use_adb.html) 将 CDC 用途列为 CanMV IDE 连接，[01Studio 硬件说明](https://wiki.01studio.cc/docs/canmv_k230/intro/canmv_k230/) 将大核调试口列为 UART3。官方示例 `adb shell free` 复试也未返回内存统计。后续可通过 UART3 独立调试口进 MSH，测速文件已在板上。见 [CDC 复查日志](K230_ADB_2026-12-06.log#L2811)。

## YOLOv8n P3 分类头减宽实验（2026-12-06）

用户选择继续 YOLOv8n。以交接包原版 384×384 ONNX 为同源基准，保持输出 `[1,6,3024]`，只缩减 P3 分类头两层普通 3×3 的隐藏通道。以 64 张交接包校准图上的原版 P3 响应进行加权岭回归，重拟合第二层和最终分类层。核验只有 P3 分类子图的六个权重或偏置张量改变，回归、主干及其他检测头权重保持一致。

同一份本机 YOLO 测试划分含 62 图、1,557 个目标，按 384×384 Letterbox 后短边 <32 px 计有 1,053 个小棋子。置信度 0.45、同类 NMS 阈值 0.45，按同阵营 IoU≥0.50 一对一匹配。校准图与该测试划分的文件 SHA-256 无交集。

| P3 隐藏通道 | FP32 F1 | 小棋子召回 | 全网卷积 GMAC |
| --- | ---: | ---: | ---: |
| 80 原版 | 83.24% | 888/1053（84.33%） | 1.5550 |
| 48 直接剪枝 | 53.65% | 314/1053（29.82%） | 1.4275 |
| 32 直接剪枝 | 53.59% | 314/1053（29.82%） | 1.3796 |
| 48 重拟合 | 83.37% | 897/1053（85.19%） | 1.4275 |
| 32 重拟合 | 82.90% | 875/1053（83.10%） | 1.3796 |

- nncase 2.11 使用同一 40 张校准图编译 NoClip UINT8。相同 8 张测试图、171 个小棋子上的 INT8 仿真，80/48/32 的 F1 为 86.88%/86.94%/84.24%，小棋子分别命中 140/141/130 个。48 作为优先实测候选。
- ADB 15037 已上传 80、48 重拟合、32 重拟合及其配置到板端 `/sdcard/p3-*`。回读的 `vb-profile.elf` 哈希与上轮一致。ADB 文件同步成功，MSH 一次命令和交互会话仅返回输入回显或超时，CDC 设备节点对当前用户返回 EACCES。USB 链路重置后设备重新在线，MSH 依旧超时，未取得板端计时。
- 可复现实验脚本位于 [experiments/yolov8_p3](experiments/yolov8_p3)，模型、指标和 ADB 输出位于 [build/yolov8_p3](build/yolov8_p3)。FP32 指标是同一小样本、同阈值的比较，暂不视为独立复现旧交接包的 T12 成绩。

## KPU 卷积和检测模型对照（2026-12-06）

K230 实测使用 nncase 2.11.0 生成的 UINT8 输入及权重、ReLU 卷积微模型，stride 1、对称 padding。微基准计时为 `interpreter.run()`，包含运行时和模型边界开销。正序、倒序各预热 25 次并计 180 次，以下为两轮中位数近似值。

- 96×96、32→32 通道。普通 1×1、3×3、5×5 为 0.99–1.00、1.15、1.55 ms。3×3 四组卷积及 depthwise 均约 1.04 ms。3×3 depthwise + 1×1 pointwise 为 1.18 ms，5×5 depthwise + 1×1 为 1.55–1.57 ms。
- 48×48、等输入输出宽度的普通 3×3。24/32/40/48/64 通道依次为 0.270、0.366、0.434、0.503、0.673 ms。
- 48×48、64→64 通道检测头模拟块。两层普通 3×3 为 0.900 ms，两组 3×3 depthwise + 1×1 为 0.738 ms，两组四组 3×3 + 1×1 为 0.840 ms，`1×1 64→32 → 3×3 32→32 → 1×1 32→64` 为 0.667 ms。合成块未训练和验证精度。
- 384×384 模型输入、640×360 VICAP、关闭二级和 UART，同一插桩 ELF。窄版 YOLOv8n、YOLOv6Lite-S、Lite-M、YOLOX-Nano 的模型 `run` 分别是 18.588、17.792、20.962、18.526 ms，吞吐为 49.86、51.40、44.48、50.01 FPS。现场均无检出，完整质量对照待同一标注集复测。历史 10 张抽样测试中 Lite-S 仅命中 7/42 个小目标。
- 交接包原版 384 输入 ONNX 含 39 个普通 3×3、25 个普通 1×1。按权重与输出形状计算，检测头占卷积 MAC 的 40.7%，其中 P3 约占总卷积 MAC 的 26.3%。窄版 kmodel 的源 ONNX 未在本机找到，原版 MAC 仅用于定位结构方向。
- 优先在保持 P3 输出网格和 384 输入的条件下，试检测头 32/48 通道瓶颈及 P3/P4 分支减宽。先用同一标注集确认远小棋子召回，再以当前开销下检测 `run()` 约 15 ms 作为一级 60 FPS 的候选验证目标。

整网、卷积和检测头测试的逐条命令与回显在 [ADB 日志](K230_ADB_2026-12-06.log#L2155)。实验代码和模型临时目录为 `/tmp/guangdiansai-vicap-261206/conv-study/`。

## 实板分段计时（2026-12-06）

另行部署 `/sdcard/vb-profile.elf`，沿用两份已验证的分辨率配置。四次运行均正常退出，设备保持在线。每次丢弃首 2 个窗口，对其余 13 个按输出帧数加权汇总。

| 指标 | 1280×720 | 640×360 |
| --- | ---: | ---: |
| 仅检测 FPS | 45.00 | 49.82 |
| VICAP dump 阻塞等待 | 16.585 ms | 15.664 ms |
| mmap 与元数据 | 0.340 ms | 0.194 ms |
| 图像入队至推理取出 | 2.413 ms | 4.772 ms |
| 检测 AI2D | 2.150 ms | 1.118 ms |
| 检测 nncase run | 19.346 ms | 18.617 ms |
| 检测输出映射、解码、NMS | 0.088 ms | 0.092 ms |
| 推理线程主体总耗时 | 21.617 ms | 19.862 ms |
| 归还帧缓冲 | 0.587 ms | 0.175 ms |
| 结果排队、排序组包 | 0.141 ms | 0.180 ms |
| 每帧额外跑一次固定中心 ROI 分类的 FPS | 38.55 | 41.91 |
| 单 ROI 分类准备、AI2D、run、聚合合计 | 3.897 ms | 3.892 ms |

检测 `run()` 占推理线程主体约 89%–94%，口径包含 nncase 运行时开销。取帧线程和推理线程并行，纯检测时板端入队约 67.50/69.52 帧每秒，覆盖约 22.50/19.70 帧每秒。VICAP dump 包含等帧时间，软件计时点从取帧返回附近开始，无法分出曝光、ISP 与缩放各自耗时。短场景所有窗口检出数为零，UART 关闭；固定 ROI 分类探针绕开真实候选和缓存，测的是单次新增调用成本。

- 逐条命令、窗口原值与列定义见 [ADB 日志](K230_ADB_2026-12-06.log#L1801)。
- 临时插桩脚本、工作副本和统计脚本位于 `/tmp/guangdiansai-vicap-261206/`。插桩 ELF 的 SHA-256 为 `df374662f4832c65c040a32831a2e0ee3b31b2a2c3c444a3e87e2899315a2877`。

## 续测结果（2026-12-06）

已用同一份板端 `/sdcard/vb-mpp00.elf` 和首轮部署的模型及配置跑完两档。GC2093 固定在 CSI2 的 1280×720 传感器模式，程序配置 60 FPS、6,000 µs 曝光、增益 4.0，使用 VICAP dev 0 / chn 0、384×384 检测模型，关闭 UART、槽口检查和二级分类。每档输出 15 个约 1 秒统计窗口，丢弃前 2 个后取其余 13 个的算术平均。两档都正常退出，设备仍在线。

| VICAP 实际输出 | 缩放 | FPS | AvgInfer | AI2D | DetBoxes |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1280×720 | 0 | 45.00 | 21.63 ms | 2.150 ms | 0.00 |
| 640×360 | 1 | 49.89 | 19.84 ms | 1.126 ms | 0.00 |

640×360 在当前场景的检测吞吐提高 10.9%，AI2D 耗时降低 47.6%。两档检出数均为零，尚未评估棋子召回率或二级分类负载。

- 默认 CRT 在 `_start_c` 重现了 Load Page Fault。实验入口按 RT-Smart ABI 从 `a0` 读取参数区、从 `a3` 设置用户栈。最小探针输出 `RTSMART_SMOKE argc=2 arg=hello`，重链接后的测速程序成功进入主函数。
- `mount sd00 /bin elm` 恢复 ISP 标定文件访问。旧 MPP 用枚举 32，板端 `list_sensor` 报枚举 35 才是 GC2093 1280×720@90 模式。按 `revision.txt` 获取 MPP `f258e4335f8f08b120eed1aa520862151309bad2`，用同版本头文件和静态库重建并选用 dev 0 / chn 0 后，两档均开始出帧。两处挂载是当前板端运行时状态。
- 原工程与原部署 ELF 保留。临时重建入口、链接脚本、构建脚本及成品在 `/tmp/guangdiansai-vicap-261206/`。成品 `vb-mpp00.elf` 的 SHA-256 为 `26690260f57f1c85c7d76ca276948e9103280c1841caef2506c4d452b34d9ca9`。
- [1280×720 实测回显](K230_ADB_2026-12-06.log#L1646) 和 [640×360 实测回显](K230_ADB_2026-12-06.log#L1715)。

## 首轮 VICAP 上板记录（2026-12-06）

- 已读 [原 v2.0 交接文档](k230_chess_vision_v2_handoff/HANDOFF.md)。测速方案对应本机 `/tmp/k230-capture.O5ZDtp/k230_capture_bench/README.md`，使用 `/tmp/k230-stage-test.rcTuOe/` 中已有的 RISC-V 测速 ELF 和配套模型。ADB 客户端使用真实的 `/tmp/k230-adb.59oZPx/platform-tools/adb`，连接 `127.0.0.1:15037`。
- K230 的 USB 设备为 `cherryadb/cherrysh`。初次上传时 `/sdcard` 尚未挂载，ADB 同时打印发送摘要与协议错误。通过板端 MSH 执行 `mount sd01 /sdcard elm` 后，重新上传成功。交互 MSH 使用 `TERM=xterm-256color adb … shell -tt -e none`，会话建立后先发空回车。
- 板端 `ls /sdcard` 确认 `vb261206.elf`（7,241,288 字节）、`vb261206-det.kmodel`（2,121,184 字节）、`vb261206-cls.kmodel`（11,429,928 字节）、`vb261206-1280.cfg`（1,200 字节）和 `vb261206-640.cfg`（1,199 字节）。ELF 经过 ADB 回读，SHA-256 和本机产物一致，为 `1e4695af23d0f0f7e0a0bc6b9e5beefdaaa493be3009c56f2b0127ac6c774857`。沿用板端既有部署，测速文件使用独立前缀。
- 两份测速配置仅更改 VICAP 输出宽高。设置为 GC2093、60 FPS、6,000 µs、模拟增益 4.0、384×384 窄版检测模型，禁用 UART、槽口检查和二级分类。
- 1280×720 与 640×360 均已在板端尝试前台和后台启动。四次实际启动都触发 `Exception 13: Load Page Fault`，`sepc=0x0000000200000014`。符号和反汇编定位到 ELF 启动代码 `_start_c` 的 `lw a1,0(a0)`，程序在打印配置和进入摄像头初始化前终止。两个分辨率均没有可用的 FPS、AvgInfer、AI2D 或 DetBoxes 样本。

- 板端 `revision.txt` 记录的 SDK 主仓提交为 `ef7bd2b2ff5247b68f88cfa53570866f66098757`。

## 文件索引

- [ADB 命令和板端回显](K230_ADB_2026-12-06.log)
- 原交接包部署产物在 `k230_chess_vision_v2_handoff/sdcard_ready/`。
- 测速本机临时配置与 ELF 回读在 `/tmp/guangdiansai-vicap-261206/`。

## 图片浏览（2026-12-14）

build/gallery/index.html 有 908 张源图和 4 张实拍的本地缩略图，preview.jpg 为对照。第二套 0436 和 0670 存在黑底红字误筛，勿将初筛结果视为真值。
