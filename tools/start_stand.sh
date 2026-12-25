#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="${PLANE_COMPANION_IMAGE:-plane-companion-build}"
VOLUME="${PLANE_COMPANION_VOLUME:-plane-companion-src}"
NETWORK="${PLANE_COMPANION_NETWORK:-plane-acc}"

if ! docker image inspect "${IMAGE}" >/dev/null 2>&1; then
  if docker image inspect uav-companion-build >/dev/null 2>&1; then
    docker tag uav-companion-build "${IMAGE}"
  else
    docker build -t "${IMAGE}" "${ROOT}"
  fi
fi

docker volume create "${VOLUME}" >/dev/null
docker network create "${NETWORK}" >/dev/null 2>&1 || true

if ! docker ps -a --format '{{.Names}}' | grep -qx plane-mqtt; then
  docker run -d --name plane-mqtt --network "${NETWORK}" -v "${VOLUME}:/src" -w /src "${IMAGE}" \
    bash -lc '
set -euo pipefail
bash tools/setup_env.sh >/tmp/setup.log
sed -i "s/listener 1883 127.0.0.1/listener 1883 0.0.0.0/" certs/mosquitto.conf
mosquitto -c certs/mosquitto.conf >/tmp/mosq.log 2>&1 &
sleep 0.3
python3 tools/sensor_sim.py --spi /tmp/companion-run/spi.sock --i2c /tmp/companion-run/i2c.sock >/tmp/sensor_sim.log 2>&1 &
sleep 0.3
COMPANION_MQTT=1 COMPANION_MQTT_PORT=1883 COMPANION_CA= COMPANION_CERT= COMPANION_KEY= COMPANION_SLOT=A ./build/linux/src/daemon/companiond >/tmp/companiond.log 2>&1 &
python3 tools/imu_sim.py --uart /tmp/ttyIMU --hz 50 --count 0
'
else
  docker start plane-mqtt >/dev/null
fi

if ! docker ps -a --format '{{.Names}}' | grep -qx plane-ui; then
  docker run -d --name plane-ui --network "${NETWORK}" -v "${VOLUME}:/src" -w /src -p 8080:8080 "${IMAGE}" \
    python3 tools/ui_bridge.py --host 0.0.0.0 --port 8080 --mqtt-host plane-mqtt --mqtt-port 1883
else
  docker start plane-ui >/dev/null
fi

if ! docker ps -a --format '{{.Names}}' | grep -qx plane-ros; then
  docker run -d --name plane-ros --network "${NETWORK}" -v "${VOLUME}:/src" -w /src ros:humble-ros-base \
    bash -lc '
set -eo pipefail
if ! python3 -c "import paho.mqtt.client" >/dev/null 2>&1; then
  apt-get update
  apt-get install -y --no-install-recommends python3-paho-mqtt
fi
source /opt/ros/humble/setup.bash
export COMPANION_MQTT_HOST=plane-mqtt
export COMPANION_MQTT_PORT=1883
exec python3 ros2/companion_bridge/companion_bridge/status_node.py
'
else
  docker start plane-ros >/dev/null
fi
