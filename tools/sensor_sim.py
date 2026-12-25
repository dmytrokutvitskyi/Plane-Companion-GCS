#!/usr/bin/env python3
from __future__ import annotations
import argparse
import math
import os
import socket
import struct
import threading
import time
from pathlib import Path
from plan import PlanFlyer, load_plan, load_started_unix

SPI_MAGIC = 0x53
I2C_MAGIC = 0x49
ICM_WHOAMI = 0x47
BMP_ADDR = 0x76
BMP_CHIP_ID = 0x60
PLAN_PATH = Path(__file__).resolve().parents[1] / "plans" / "active.json"


def pressure_from_altitude(altitude_m: float) -> float:
    return 101325.0 * (1.0 - altitude_m / 44330.0) ** 5.255


def pack_nvm() -> bytes:
    par_t1 = 27504
    par_t2 = 20156
    nvm = bytearray(21)
    struct.pack_into("<H", nvm, 0, par_t1)
    struct.pack_into("<H", nvm, 2, par_t2)
    struct.pack_into("<h", nvm, 5, 16384 + 10486)
    struct.pack_into("<h", nvm, 7, 16384)
    struct.pack_into("<H", nvm, 11, 10000)
    return bytes(nvm)


class FlightState:
    def __init__(self, plan_path: Path) -> None:
        self.plan_path = plan_path
        self.lock = threading.Lock()
        self.roll = 0.0
        self.pitch = 0.0
        self.yaw = 0.0
        self.altitude = 110.0
        self.gyro_x = 0.0
        self.gyro_y = 0.0
        self.gyro_z = 0.0
        self._flyer: PlanFlyer | None = None
        self._mtime = 0.0
        self._started: float | None = None
        self._elapsed = 0.0
        self._last = time.monotonic()

    def step(self) -> None:
        now = time.monotonic()
        dt = now - self._last
        self._last = now
        roll, pitch, yaw, altitude = self.roll, self.pitch, self.yaw, self.altitude
        if self.plan_path.is_file():
            mtime = self.plan_path.stat().st_mtime
            if self._flyer is None or mtime != self._mtime:
                try:
                    self._flyer = PlanFlyer(load_plan(self.plan_path))
                    self._started = load_started_unix(self.plan_path)
                    self._elapsed = 0.0
                    if self._started is not None:
                        self._elapsed = max(0.0, time.time() - self._started)
                        self._flyer.step(self._elapsed)
                    self._mtime = mtime
                    dt = 0.0
                except (OSError, ValueError):
                    self._flyer = None
        if self._flyer is not None and dt >= 0.0:
            if self._started is not None:
                wall = max(0.0, time.time() - self._started)
                if abs(wall - self._elapsed) > 0.25:
                    self._flyer = PlanFlyer(load_plan(self.plan_path))
                    self._flyer.step(wall)
                    self._elapsed = wall
                    dt = 0.0
            self._elapsed += dt
            prev_roll = roll
            prev_pitch = pitch
            prev_yaw = yaw
            roll, pitch, yaw, altitude = self._flyer.step(dt)
            if dt <= 0.0:
                self.gyro_x = 0.0
                self.gyro_y = 0.0
                self.gyro_z = 0.0
            else:
                yaw_delta = ((yaw - prev_yaw + 540.0) % 360.0) - 180.0
                self.gyro_x = (pitch - prev_pitch) / dt
                self.gyro_y = (roll - prev_roll) / dt
                self.gyro_z = yaw_delta / dt
        with self.lock:
            self.roll = roll
            self.pitch = pitch
            self.yaw = yaw
            self.altitude = altitude

    def snapshot(self) -> tuple[float, float, float, float, float, float, float]:
        with self.lock:
            return self.roll, self.pitch, self.yaw, self.altitude, self.gyro_x, self.gyro_y, self.gyro_z


class Icm42688:
    def __init__(self, flight: FlightState) -> None:
        self.flight = flight
        self.regs = bytearray(128)
        self.regs[0x4F] = 0x06
        self.regs[0x50] = 0x06
        self.regs[0x75] = ICM_WHOAMI
        self.regs[0x4E] = 0x00
        for addr in (0x1D, 0x1F, 0x21, 0x23, 0x25, 0x27, 0x29):
            self.regs[addr] = 0x80

    def refresh(self) -> None:
        if (self.regs[0x4E] & 0x0F) != 0x0F:
            return
        roll, pitch, _yaw, _alt, gyro_x, gyro_y, gyro_z = self.flight.snapshot()
        roll_r = math.radians(roll)
        pitch_r = math.radians(pitch)
        ax = -math.sin(pitch_r)
        ay = math.sin(roll_r) * math.cos(pitch_r)
        az = math.cos(roll_r) * math.cos(pitch_r)
        self._store_be16(0x1D, 0)
        self._store_be16(0x1F, int(ax * 2048.0))
        self._store_be16(0x21, int(ay * 2048.0))
        self._store_be16(0x23, int(az * 2048.0))
        self._store_be16(0x25, int(gyro_x * 16.4))
        self._store_be16(0x27, int(gyro_y * 16.4))
        self._store_be16(0x29, int(gyro_z * 16.4))

    def transfer(self, tx: bytes) -> bytes:
        if not tx:
            return b""
        self.refresh()
        cmd = tx[0]
        reg = cmd & 0x7F
        read = (cmd & 0x80) != 0
        rx = bytearray(len(tx))
        if read:
            for i in range(1, len(tx)):
                addr = (reg + i - 1) & 0x7F
                rx[i] = self.regs[addr]
        elif len(tx) >= 2:
            self.regs[reg] = tx[1]
        return bytes(rx)

    def _store_be16(self, addr: int, value: int) -> None:
        value = max(-32768, min(32767, value))
        packed = struct.pack(">h", value)
        self.regs[addr] = packed[0]
        self.regs[addr + 1] = packed[1]


class Bmp390:
    def __init__(self, flight: FlightState) -> None:
        self.flight = flight
        self.nvm = pack_nvm()
        self.regs = bytearray(128)
        self.regs[0x00] = BMP_CHIP_ID
        self.regs[0x01] = 0x01
        self.regs[0x03] = 0x10
        self.regs[0x1B] = 0x00
        self.regs[0x1C] = 0x02
        self.regs[0x04:0x07] = bytes([0x00, 0x00, 0x80])
        self.regs[0x07:0x0A] = bytes([0x00, 0x00, 0x80])
        self.regs[0x31 : 0x31 + 21] = self.nvm
        self.pointer = 0

    def refresh(self) -> None:
        pwr = self.regs[0x1B]
        if (pwr & 0x30) != 0x30 or (pwr & 0x03) != 0x03:
            self.regs[0x03] = 0x10
            return
        _roll, _pitch, _yaw, altitude, _gx, _gy, _gz = self.flight.snapshot()
        pressure = pressure_from_altitude(altitude)
        par_t1 = struct.unpack_from("<H", self.nvm, 0)[0] / 0.00390625
        par_t2 = struct.unpack_from("<H", self.nvm, 2)[0] / 1073741824.0
        par_p1 = (struct.unpack_from("<h", self.nvm, 5)[0] - 16384) / 1048576.0
        par_p5 = struct.unpack_from("<H", self.nvm, 11)[0] * 8.0
        raw_temp = int(round(par_t1 + 25.0 / par_t2))
        raw_press = int(round((pressure - par_p5) / par_p1))
        raw_press = max(0, min(0xFFFFFF, raw_press))
        raw_temp = max(0, min(0xFFFFFF, raw_temp))
        self.regs[0x04] = raw_press & 0xFF
        self.regs[0x05] = (raw_press >> 8) & 0xFF
        self.regs[0x06] = (raw_press >> 16) & 0xFF
        self.regs[0x07] = raw_temp & 0xFF
        self.regs[0x08] = (raw_temp >> 8) & 0xFF
        self.regs[0x09] = (raw_temp >> 16) & 0xFF
        self.regs[0x03] = 0x70

    def write(self, data: bytes) -> None:
        if not data:
            return
        self.pointer = data[0]
        if len(data) >= 2:
            self.regs[self.pointer] = data[1]

    def read(self, length: int) -> bytes:
        self.refresh()
        start = self.pointer
        out = bytes(self.regs[start : start + length])
        self.pointer = (self.pointer + length) & 0x7F
        if start <= 0x06 and start + length > 0x04:
            self.regs[0x03] &= ~0x20
        if start <= 0x09 and start + length > 0x07:
            self.regs[0x03] &= ~0x40
        return out


def serve_spi(path: str, icm: Icm42688, stop: threading.Event) -> None:
    if os.path.exists(path):
        os.unlink(path)
    server = socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET)
    server.bind(path)
    server.listen(4)
    server.settimeout(0.2)
    os.chmod(path, 0o660)
    try:
        while not stop.is_set():
            try:
                conn, _ = server.accept()
            except socket.timeout:
                continue
            threading.Thread(target=spi_client, args=(conn, icm, stop), daemon=True).start()
    finally:
        server.close()
        if os.path.exists(path):
            os.unlink(path)


def spi_client(conn: socket.socket, icm: Icm42688, stop: threading.Event) -> None:
    with conn:
        conn.settimeout(0.5)
        while not stop.is_set():
            try:
                req = conn.recv(128)
            except socket.timeout:
                continue
            if not req:
                return
            if len(req) < 3 or req[0] != SPI_MAGIC:
                return
            length = req[1] | (req[2] << 8)
            tx = req[3 : 3 + length]
            rx = icm.transfer(tx)
            conn.send(bytes([SPI_MAGIC, length & 0xFF, (length >> 8) & 0xFF]) + rx)


def serve_i2c(path: str, bmp: Bmp390, stop: threading.Event) -> None:
    if os.path.exists(path):
        os.unlink(path)
    server = socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET)
    server.bind(path)
    server.listen(4)
    server.settimeout(0.2)
    os.chmod(path, 0o660)
    try:
        while not stop.is_set():
            try:
                conn, _ = server.accept()
            except socket.timeout:
                continue
            threading.Thread(target=i2c_client, args=(conn, bmp, stop), daemon=True).start()
    finally:
        server.close()
        if os.path.exists(path):
            os.unlink(path)


def i2c_client(conn: socket.socket, bmp: Bmp390, stop: threading.Event) -> None:
    with conn:
        conn.settimeout(0.5)
        while not stop.is_set():
            try:
                req = conn.recv(128)
            except socket.timeout:
                continue
            if not req:
                return
            if len(req) < 4 or req[0] != I2C_MAGIC:
                return
            addr = req[1]
            wr_len = req[2]
            rd_len = req[3]
            wr = req[4 : 4 + wr_len]
            if addr != BMP_ADDR:
                conn.send(bytes([I2C_MAGIC, 1, 0]))
                continue
            if wr:
                bmp.write(wr)
            data = bmp.read(rd_len) if rd_len else b""
            conn.send(bytes([I2C_MAGIC, 0, len(data)]) + data)


def main() -> int:
    parser = argparse.ArgumentParser(description="SPI ICM-42688 and I2C BMP390 stand simulator")
    parser.add_argument("--spi", default="/tmp/companion-run/spi.sock")
    parser.add_argument("--i2c", default="/tmp/companion-run/i2c.sock")
    parser.add_argument("--plan", default=str(PLAN_PATH))
    args = parser.parse_args()
    Path(args.spi).parent.mkdir(parents=True, exist_ok=True)
    flight = FlightState(Path(args.plan))
    icm = Icm42688(flight)
    bmp = Bmp390(flight)
    stop = threading.Event()
    threading.Thread(target=serve_spi, args=(args.spi, icm, stop), daemon=True).start()
    threading.Thread(target=serve_i2c, args=(args.i2c, bmp, stop), daemon=True).start()
    try:
        while True:
            flight.step()
            time.sleep(0.02)
    except KeyboardInterrupt:
        stop.set()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
