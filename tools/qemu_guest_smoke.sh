#!/usr/bin/env bash
set -euo pipefail

KERNEL="${1:?kernel image}"
INITRD="${2:?initrd}"
DISK="${3:?guest disk image}"

qemu-system-aarch64 \
  -machine virt -cpu cortex-a57 -m 1024 -smp 2 \
  -nographic -no-reboot \
  -kernel "${KERNEL}" \
  -initrd "${INITRD}" \
  -drive file="${DISK}",if=none,format=raw,id=hd0 \
  -device virtio-blk-device,drive=hd0 \
  -append "root=/dev/vda rw console=ttyAMA0 init=/init-companion.sh"
