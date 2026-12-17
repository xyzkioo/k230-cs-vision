#!/bin/bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/firmware"
SDK="$ROOT/deps/sdk"
CROSS="$ROOT/deps/riscv64-linux-musleabi_for_x86_64-pc-linux-gnu/bin/riscv64-unknown-linux-musl-"
BUILD_DIR="$ROOT/build/k230_board"

if [[ ! -d "$SDK" || ! -x "${CROSS}g++" ]]; then
    echo "[ERROR] Missing local dependencies under deps/sdk and deps/riscv64-linux-musleabi_for_x86_64-pc-linux-gnu" >&2
    exit 1
fi

mkdir -p "$BUILD_DIR" "$SDK/include/generated"

"${CROSS}gcc" -c "$ROOT/autostart/rt_entry.S" -o "$SDK/rt-entry.o"
sed -En \
    's/^CONFIG_([A-Za-z0-9_]+)=y$/#define CONFIG_\1 1/p; s/^CONFIG_([A-Za-z0-9_]+)=([0-9"].*)$/#define CONFIG_\1 \2/p' \
    "$ROOT/autostart/01studio-firmware-baseline.config" > "$SDK/config/k_autoconf_comm.h"
cp "$SDK/config/k_autoconf_comm.h" "$SDK/include/generated/autoconf.h"

MPP="$SDK/src/rtsmart/mpp"
"${CROSS}gcc" -c -O3 -mcmodel=medany -march=rv64imafdcv -mabi=lp64d \
    -I"$SDK/config" -I"$SDK/include" -I"$MPP/include" -I"$MPP/include/comm" \
    -I"$MPP/include/ioctl" -I"$MPP/userapps/api" \
    "$MPP/userapps/src/sensor/mpi_sensor.c" -o "$BUILD_DIR/sensor.o"
"${CROSS}gcc" -c -O3 -mcmodel=medany -march=rv64imafdcv -mabi=lp64d \
    -I"$SDK/config" -I"$SDK/include" -I"$MPP/include" -I"$MPP/include/comm" \
    -I"$MPP/include/ioctl" -I"$MPP/userapps/api" \
    "$MPP/userapps/src/sensor/mpi_sensor_type_to_mirror.c" -o "$BUILD_DIR/mirror.o"
"${CROSS}ar" rcs "$MPP/userapps/lib/libsensor.a" "$BUILD_DIR/sensor.o" "$BUILD_DIR/mirror.o"

cmake -S "$SRC" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_SYSTEM_NAME=Generic \
    -DCMAKE_SYSTEM_PROCESSOR=riscv64 \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCMAKE_C_COMPILER="${CROSS}gcc" \
    -DCMAKE_CXX_COMPILER="${CROSS}g++" \
    -DK230_SDK_ROOT="$SDK" \
    -DK230_MPP_CONFIG_DIR="$SDK/config" \
    -DCMAKE_CXX_FLAGS='-DCHESS_VICAP_DEV_ID=VICAP_DEV_ID_0 -DCHESS_VICAP_CHN_ID=VICAP_CHN_ID_0' \
    -DCMAKE_EXE_LINKER_FLAGS="$SDK/rt-entry.o -Wl,-e,rt_entry"

cmake --build "$BUILD_DIR" -j"$(nproc)"
"${CROSS}strip" -o "$BUILD_DIR/vb-32.elf" "$BUILD_DIR/main.elf"
file "$BUILD_DIR/vb-32.elf"
ls -lh "$BUILD_DIR/vb-32.elf"
