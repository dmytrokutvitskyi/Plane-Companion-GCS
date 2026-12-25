#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
make -C "${ROOT}/firmware/mcu"
QEMU_ARGS=(-machine mps2-an385 -cpu cortex-m3 -nographic -monitor none
  -semihosting-config enable=off
  -kernel "${ROOT}/firmware/mcu/build/mcu_node.elf")
if [[ "${MCU_GDB:-0}" == "1" ]]; then
  QEMU_ARGS+=(-S -gdb tcp::1234)
fi
qemu-system-arm "${QEMU_ARGS[@]}"
