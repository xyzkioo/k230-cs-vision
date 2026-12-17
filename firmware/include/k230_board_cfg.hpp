#pragma once

// =============================================================================
// 01Studio CanMV-K230 (2. RT-Smart SDK) 板级硬件配置集中文件
// 说明：如你的 01Studio 批次或 SDK 版本中枚举名/引脚号有细微差异，只需改此文件即可。
// =============================================================================

#ifndef K230_HOST_MOCK
#include "k_vicap_comm.h"

#ifndef CHESS_SENSOR_GC2093_ENUM
#define CHESS_SENSOR_GC2093_ENUM  GC2093_MIPI_CSI2_1280X720_90FPS_10BIT_LINEAR
#endif

#ifndef CHESS_SENSOR_OV5647_ENUM
#define CHESS_SENSOR_OV5647_ENUM  OV5647_MIPI_CSI2_1280X720_60FPS_10BIT_LINEAR
#endif

#ifndef CHESS_VICAP_DEV_ID
#define CHESS_VICAP_DEV_ID        VICAP_DEV_ID_2
#endif

#ifndef CHESS_VICAP_CHN_ID
#define CHESS_VICAP_CHN_ID        VICAP_CHN_ID_1
#endif

#ifndef CHESS_PREVIEW_CHN_ID
#define CHESS_PREVIEW_CHN_ID (CHESS_VICAP_CHN_ID == VICAP_CHN_ID_1 ? VICAP_CHN_ID_2 : VICAP_CHN_ID_1)
#endif
#endif

namespace chess::board {

// -----------------------------------------------------------------------------
// 2. UART 串口配置（对接树莓派 3.3V TTL，务必与树莓派共地 GND）
//    注意：/dev/uart0 通常是 RT-Smart 系统控制台调试口，不要占用它给树莓派发二进制！
// -----------------------------------------------------------------------------
constexpr const char* DEFAULT_UART_DEV = "/dev/uart2";
constexpr int DEFAULT_UART_BAUD = 921600;

} // namespace chess::board
