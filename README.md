# Plane Companion

Onboard companion computer for a model plane. It sits beside the flight controller, reads the sensors, and shows the live flight picture on a ground station.

![Plane Companion GCS](docs/plane-companion-gcs.png)

## Why it exists

A flight controller keeps the aircraft stable. The companion computer takes the next job: collect sensor frames, check link health, publish telemetry, and give the operator a clear ground picture.

Plane Companion is a working stand for that role. UART carries the flight IMU stream. SPI reads an ICM-42688-P. I2C reads a BMP390 barometer. `companiond` turns those inputs into MQTT telemetry, and the GCS shows attitude, altitude, link state, and the flown path.

## Who it is for

- Embedded and robotics teams that need a companion node beside PX4 or another flight controller
- Operators who want a ground station for live attitude, sensors, and route progress
- Developers who need one place to run Linux daemons, sensor buses, MQTT, ROS 2 status, and a browser GCS

## What the stand shows

The GCS keeps flight values read-only. **Load plan JSON** and **Restart** are the operator controls.

- Primary flight display: roll, pitch, heading, altitude
- Autopilot flight view: planned path and flown trail
- Health chain: IMU rate, CRC, MQTT, slot, baro, SPI `WHO_AM_I`

Default route: `plans/straight-eight-circle.json`.

## Run it

Docker is required. From the repository root:

```bash
docker build -t plane-companion-build .

docker volume create plane-companion-src
docker run --rm -v plane-companion-src:/src -v "$PWD:/repo:ro" -w /src plane-companion-build \
  bash -lc 'cp -a /repo/. /src/ && rm -rf /src/.git && cmake -S . -B build/linux -G Ninja -DCOMPANION_BUILD_TESTS=OFF && cmake --build build/linux --target companiond && cp plans/straight-eight-circle.json plans/active.json'

bash tools/start_stand.sh
```

Open [http://127.0.0.1:8080](http://127.0.0.1:8080).

If the flight view has no route yet, load `plans/straight-eight-circle.json` with **Load plan JSON**.

`tools/start_stand.sh` starts three containers: `plane-mqtt` for sensors and `companiond`, `plane-ui` for the GCS, and `plane-ros` for the ROS 2 status bridge.

## How to use it

1. Open the GCS and wait for **ARMED**, **LINK UP**, and **MQTT UP**.
2. Watch attitude on the primary flight display and the flown path on the right.
3. Check SPI `WHO_AM_I` `0x47` and the barometer reading.
4. Load a plan JSON or press **Restart** to fly the route again.
