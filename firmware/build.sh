#!/usr/bin/env bash
# =============================================================================
# 01Studio K230 (2. RT-Smart SDK) 一键交叉编译脚本（在 Ubuntu / 官方 Docker 中执行）
# 用法：
#   export K230_SDK_ROOT=/path/to/k230_rtsmart_sdk
#   ./build.sh
# 编译产物：build_k230/main.elf -> 拷到 TF 卡 /sdcard/main.elf 即可开机自启
# =============================================================================
set -euo pipefail

: "${K230_SDK_ROOT:?Please export K230_SDK_ROOT=/path/to/your/k230_rtsmart_sdk}"

toolchain_name=riscv64-linux-musleabi_for_x86_64-pc-linux-gnu
TOOLCHAIN_PREFIX="${K230_TOOLCHAIN_PREFIX:-${SDK_TOOLCHAIN_DIR:-$HOME/.kendryte/k230_toolchains}/$toolchain_name/bin/riscv64-unknown-linux-musl-}"
source_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
build_dir="$source_dir/build_k230"
config_option=()
if [[ -n "${K230_MPP_CONFIG_DIR:-}" ]]; then
    config_option+=("-DK230_MPP_CONFIG_DIR=$K230_MPP_CONFIG_DIR")
fi

cmake -S "$source_dir" -B "$build_dir" \
    -DCMAKE_SYSTEM_NAME=Generic \
    -DCMAKE_SYSTEM_PROCESSOR=riscv64 \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER="${TOOLCHAIN_PREFIX}g++" \
    -DK230_SDK_ROOT="${K230_SDK_ROOT}" \
    "${config_option[@]}"

cmake --build "$build_dir" --parallel "$(nproc)"
echo "[OK] Build finished: build_k230/main.elf"
echo "     Copy build_k230/main.elf + sdcard_deploy/config.txt to /sdcard/"
