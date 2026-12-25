#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
make -C "${ROOT}/firmware/mcu"
qemu-system-arm -machine mps2-an385 -cpu cortex-m3 -nographic -monitor none \
  -semihosting-config enable=off -S -gdb tcp::1234 \
  -kernel "${ROOT}/firmware/mcu/build/mcu_node.elf" >/tmp/mcu-qemu.log 2>&1 &
QEMU_PID=$!
trap 'kill "${QEMU_PID}" >/dev/null 2>&1 || true' EXIT
sleep 0.4
gdb-multiarch -batch -x "${ROOT}/tools/gdb/mcu.gdb" "${ROOT}/firmware/mcu/build/mcu_node.elf"
