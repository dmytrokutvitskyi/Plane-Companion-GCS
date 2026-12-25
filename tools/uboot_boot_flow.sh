#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SLOT="${COMPANION_SLOT:-A}"
echo "U-Boot slot ${SLOT}"
echo "bootargs console=ttyAMA0 companion.slot=${SLOT}"
if command -v mkimage >/dev/null 2>&1; then
  mkimage -A arm64 -O linux -T script -C none -d "${ROOT}/deploy/uboot/boot.cmd" \
    "${ROOT}/deploy/uboot/boot.scr"
  echo "wrote deploy/uboot/boot.scr"
else
  echo "mkimage is not installed; boot.cmd is the source script"
fi
if [[ -n "${COMPANION_UBOOT_BIN:-}" && -f "${COMPANION_UBOOT_BIN}" ]] &&
  command -v qemu-system-aarch64 >/dev/null 2>&1; then
  qemu-system-aarch64 -machine virt -cpu cortex-a57 -nographic -monitor none \
    -bios "${COMPANION_UBOOT_BIN}"
else
  echo "set COMPANION_UBOOT_BIN to a U-Boot image to boot QEMU virt"
fi
