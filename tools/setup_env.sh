#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CERT_DIR="${ROOT}/certs"
UART_PATH="${COMPANION_UART:-/tmp/ttyIMU}"
CAN_IFACE="${COMPANION_CAN:-vcan0}"

mkdir -p "${CERT_DIR}" /tmp/companion-run "${COMPANION_RUN:-/tmp/companion-run}"

if [[ ! -e "${UART_PATH}" ]]; then
  if command -v socat >/dev/null 2>&1; then
    socat -d -d pty,raw,echo=0,link="${UART_PATH}" pty,raw,echo=0,link=/tmp/ttyIMU-companion \
      >/tmp/socat-imu.log 2>&1 &
    echo "$!" >/tmp/socat-imu.pid
    for _ in $(seq 1 50); do
      [[ -e "${UART_PATH}" && -e /tmp/ttyIMU-companion ]] && break
      sleep 0.1
    done
  else
    echo "socat is required to create ${UART_PATH}" >&2
    exit 1
  fi
fi

if [[ "$(uname -s)" == "Linux" ]]; then
  if ip link show "${CAN_IFACE}" >/dev/null 2>&1; then
    ip link set "${CAN_IFACE}" up || true
  elif ip link add dev "${CAN_IFACE}" type vcan 2>/dev/null; then
    ip link set "${CAN_IFACE}" mtu 72 || true
    ip link set "${CAN_IFACE}" up
  else
    echo "vcan is unavailable in this kernel; UART path remains usable" >&2
  fi
fi

if [[ ! -f "${CERT_DIR}/ca.key" ]]; then
  openssl genrsa -out "${CERT_DIR}/ca.key" 4096
fi
if [[ ! -f "${CERT_DIR}/ca.crt" ]]; then
  openssl req -x509 -new -nodes -key "${CERT_DIR}/ca.key" -sha256 -days 3650 \
    -subj "/CN=plane-companion-demo-ca" -out "${CERT_DIR}/ca.crt"
fi

make_cert() {
  local name="$1"
  local cn="$2"
  if [[ -f "${CERT_DIR}/${name}.crt" ]] &&
    openssl x509 -in "${CERT_DIR}/${name}.crt" -noout -ext subjectAltName >/dev/null 2>&1; then
    return
  fi
  openssl genrsa -out "${CERT_DIR}/${name}.key" 2048
  openssl req -new -key "${CERT_DIR}/${name}.key" -subj "/CN=${cn}" -out "${CERT_DIR}/${name}.csr"
  cat > "${CERT_DIR}/${name}.ext" <<EXT
subjectAltName=DNS:localhost,IP:127.0.0.1
EXT
  openssl x509 -req -in "${CERT_DIR}/${name}.csr" -CA "${CERT_DIR}/ca.crt" -CAkey "${CERT_DIR}/ca.key" \
    -CAcreateserial -out "${CERT_DIR}/${name}.crt" -days 825 -sha256 -extfile "${CERT_DIR}/${name}.ext"
}

make_cert server localhost
make_cert companion companiond
make_cert ui ui-demo

if [[ ! -f "${CERT_DIR}/ota_priv.pem" ]]; then
  openssl genpkey -algorithm ED25519 -out "${CERT_DIR}/ota_priv.pem"
  openssl pkey -in "${CERT_DIR}/ota_priv.pem" -pubout -out "${CERT_DIR}/ota_pub.pem"
fi

chmod 644 "${CERT_DIR}"/*.key "${CERT_DIR}"/*.crt "${CERT_DIR}/ca.crt" || true

cat > "${CERT_DIR}/mosquitto.conf" <<EOF
user root
listener 1883 127.0.0.1
protocol mqtt
allow_anonymous true

listener 8883
protocol mqtt
cafile ${CERT_DIR}/ca.crt
certfile ${CERT_DIR}/server.crt
keyfile ${CERT_DIR}/server.key
require_certificate true
tls_version tlsv1.2

listener 9001
protocol websockets
cafile ${CERT_DIR}/ca.crt
certfile ${CERT_DIR}/server.crt
keyfile ${CERT_DIR}/server.key
require_certificate false
allow_anonymous true
tls_version tlsv1.2
EOF

echo "UART: ${UART_PATH}"
echo "CAN:  ${CAN_IFACE}"
echo "certs: ${CERT_DIR}"
echo "broker conf: ${CERT_DIR}/mosquitto.conf"
