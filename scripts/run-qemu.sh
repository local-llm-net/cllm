#!/bin/bash
# Boot a CLLM release in QEMU with the HTTP server on http://localhost:8080
#
# Usage: ./run-qemu.sh [kernel.bin | cllm.iso]
#   default: kernel.bin next to this script, else build/kernel.bin
# Needs: qemu-system-i386 (Debian/Ubuntu: sudo apt-get install qemu-system-x86,
#   macOS: brew install qemu). Serial console on stdio; Ctrl-A X quits.
#
# Environment: PORT (host port, default 8080), MEM (default 128M)

set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
IMAGE="${1:-}"
if [[ -z "${IMAGE}" ]]; then
    for candidate in "${HERE}/kernel.bin" "${HERE}/../build/kernel.bin"; do
        if [[ -f "${candidate}" ]]; then IMAGE="${candidate}"; break; fi
    done
fi
if [[ -z "${IMAGE}" || ! -f "${IMAGE}" ]]; then
    echo "Usage: $0 [kernel.bin | cllm.iso]" >&2
    exit 1
fi

PORT="${PORT:-8080}"
MEM="${MEM:-128M}"

case "${IMAGE}" in
    *.iso) BOOT=(-cdrom "${IMAGE}" -boot d) ;;
    *)     BOOT=(-kernel "${IMAGE}") ;;
esac

echo "Booting ${IMAGE}; once it prints 'Entering network loop', try: curl -i http://localhost:${PORT}/health"
exec qemu-system-i386 "${BOOT[@]}" \
    -m "${MEM}" \
    -serial mon:stdio -display none -no-reboot \
    -netdev "user,id=net0,hostfwd=tcp::${PORT}-:8080" \
    -device e1000,netdev=net0
