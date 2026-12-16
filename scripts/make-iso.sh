#!/bin/bash
# Build a bootable GRUB ISO (BIOS) around build/kernel.bin.
#
# Usage: scripts/make-iso.sh [output.iso]
# Needs: grub-mkrescue with the i386-pc platform, xorriso, mtools
#   (Debian/Ubuntu: sudo apt-get install grub-pc-bin grub-common xorriso mtools)
#
# The ISO boots in QEMU (-cdrom), VirtualBox, VMware or on real x86 hardware
# with legacy BIOS boot and an Intel e1000 NIC.

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
KERNEL="${PROJECT_ROOT}/build/kernel.bin"
OUT="${1:-${PROJECT_ROOT}/build/cllm.iso}"

if [[ ! -f "${KERNEL}" ]]; then
    echo "ERROR: ${KERNEL} not found; run 'make' first" >&2
    exit 1
fi

if [[ ! -d /usr/lib/grub/i386-pc ]]; then
    echo "ERROR: GRUB BIOS modules (/usr/lib/grub/i386-pc) missing; install grub-pc-bin" >&2
    exit 1
fi

if command -v grub-file >/dev/null && ! grub-file --is-x86-multiboot "${KERNEL}"; then
    echo "ERROR: ${KERNEL} has no valid multiboot header" >&2
    exit 1
fi

STAGING="$(mktemp -d)"
trap 'rm -rf "${STAGING}"' EXIT

mkdir -p "${STAGING}/boot/grub"
cp "${KERNEL}" "${STAGING}/boot/kernel.bin"
cat > "${STAGING}/boot/grub/grub.cfg" <<'CFG'
set timeout=0
set default=0
serial --unit=0 --speed=115200
terminal_input serial console
terminal_output serial console

menuentry "CLLM unikernel" {
    multiboot /boot/kernel.bin
    boot
}
CFG

grub-mkrescue -o "${OUT}" "${STAGING}" -- -volid CLLM 2>/dev/null
echo "Wrote ${OUT}"
