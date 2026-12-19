#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HOST="${1:-${MISTER_HOST:-192.168.0.134}}"
USER="${MISTER_USER:-root}"
TARGET="${USER}@${HOST}"

# Optional: load MISTER_PASS from .env if present
if [ -f "${SCRIPT_DIR}/.env" ]; then
    set -a
    # shellcheck disable=SC1091
    source "${SCRIPT_DIR}/.env"
    set +a
fi

SSH_CMD=(ssh -o StrictHostKeyChecking=accept-new)
SCP_CMD=(scp -o StrictHostKeyChecking=accept-new)
if [ -n "${MISTER_PASS:-}" ] && command -v sshpass >/dev/null 2>&1; then
    SSH_CMD=(sshpass -p "${MISTER_PASS}" "${SSH_CMD[@]}")
    SCP_CMD=(sshpass -p "${MISTER_PASS}" "${SCP_CMD[@]}")
fi

MISTER_BIN="${SCRIPT_DIR}/Main_MiSTer/bin/MiSTer"
ZMX_PLUGIN="${SCRIPT_DIR}/zmxdrive/zmxdrive.zxm"
MSX_RBF="${SCRIPT_DIR}/MSX_MiSTer/output_files/MSX.rbf"
RBF_DATE="${RBF_DATE:-$(date +%Y%m%d)}"

if [ ! -f "${MISTER_BIN}" ] && [ ! -f "${ZMX_PLUGIN}" ] && [ ! -f "${MSX_RBF}" ]; then
    echo "ERROR: No build artifacts found. Run 'make' first."
    exit 1
fi

echo "==> Target: ${TARGET}"
echo "==> Stopping MiSTer process before copying binaries..."
"${SSH_CMD[@]}" "${TARGET}" "killall MiSTer 2>/dev/null || true; sleep 1"

if [ -f "${MISTER_BIN}" ]; then
    echo "==> Copying MiSTer -> /media/fat/MiSTer"
    "${SCP_CMD[@]}" "${MISTER_BIN}" "${TARGET}:/media/fat/MiSTer"
fi

if [ -f "${ZMX_PLUGIN}" ]; then
    echo "==> Copying zmxdrive.zxm -> /media/fat/zmxdrive.zxm"
    "${SCP_CMD[@]}" "${ZMX_PLUGIN}" "${TARGET}:/media/fat/zmxdrive.zxm"
fi

if [ -f "${MSX_RBF}" ]; then
    echo "==> Copying MSX.rbf -> /media/fat/_Computer/MSX_${RBF_DATE}.rbf"
    "${SCP_CMD[@]}" "${MSX_RBF}" "${TARGET}:/media/fat/_Computer/MSX_${RBF_DATE}.rbf"
fi

echo "==> Rebooting MiSTer..."
"${SSH_CMD[@]}" "${TARGET}" "sync && reboot" || true
echo "==> Deploy complete."
