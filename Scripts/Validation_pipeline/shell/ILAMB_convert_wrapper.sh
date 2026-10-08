#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=/dev/null
source "${SCRIPT_DIR}/_env_wrapper.sh" "${1:-}" || exit 1
if [[ "${1:-}" == *.env ]]; then shift || true; fi

CANDIDATES=()
if [[ -n "${ILAMB_CONVERT_PATH:-}" ]]; then CANDIDATES+=("${ILAMB_CONVERT_PATH}"); fi
CANDIDATES+=("${SHELL_DIR}/convert_to_ILAMB.sh")
CANDIDATES+=("${SCRIPT_DIR}/convert_to_ILAMB.sh")
CANDIDATES+=("/mnt/data/ILAMB_convert.sh")

REAL=""
for c in "${CANDIDATES[@]}"; do
  if [[ -f "$c" ]]; then REAL="$c"; break; fi
done

if [[ -z "${REAL}" ]]; then
  echo "[ILAMB_convert] Could not find a conversion script."
  echo "  Looked at:"
  for c in "${CANDIDATES[@]}"; do echo "   - $c"; done
  echo "  -> Fix: set ILAMB_CONVERT_PATH in pipeline_config.env to the exact file, or copy your convert script into ${SHELL_DIR}/"
  exit 1
fi

echo "[ILAMB_convert] using: ${REAL}"
chmod +x "${REAL}" || true
exec bash "${REAL}" "$@"
