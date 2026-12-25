#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="${1:?companiond binary}"
OUT="${2:?output bundle dir}"
KEY="${ROOT}/certs/ota_priv.pem"

mkdir -p "${OUT}/stage"
cp "${BIN}" "${OUT}/stage/companiond"
chmod +x "${OUT}/stage/companiond"
tar -cf "${OUT}/payload.tar" -C "${OUT}/stage" companiond
openssl dgst -sha256 -hex "${OUT}/payload.tar" | awk '{print $NF}' > "${OUT}/payload.sha256"
openssl dgst -sha256 -binary "${OUT}/payload.tar" > "${OUT}/payload.sha256.bin"
openssl pkeyutl -sign -inkey "${KEY}" -rawin -in "${OUT}/payload.sha256.bin" -out "${OUT}/payload.sig"
rm -rf "${OUT}/stage" "${OUT}/payload.sha256.bin"
echo "bundle ready: ${OUT}"
