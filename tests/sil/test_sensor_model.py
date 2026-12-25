import math
import struct
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from sensor_sim import Bmp390, FlightState, Icm42688, pack_nvm, pressure_from_altitude  # noqa: E402

PLAN_PATH = ROOT / "plans" / "straight-eight-circle.json"


def test_icm_holds_invalid_samples_until_low_noise() -> None:
    flight = FlightState(PLAN_PATH)
    icm = Icm42688(flight)
    before = icm.transfer(bytes([0x9D, 0x00, 0x00]))
    assert before[1] == 0x80
    icm.transfer(bytes([0x4E, 0x0F]))
    after = icm.transfer(bytes([0x9D, 0x00, 0x00]))
    assert after[1] != 0x80
    assert icm.regs[0x75] == 0x47
    assert icm.regs[0x4F] == 0x06
    assert icm.regs[0x50] == 0x06


def test_bmp_sets_and_clears_data_ready() -> None:
    flight = FlightState(PLAN_PATH)
    bmp = Bmp390(flight)
    assert bmp.regs[0x00] == 0x60
    bmp.write(bytes([0x1B, 0x33]))
    bmp.write(bytes([0x03]))
    status = bmp.read(1)
    assert status[0] & 0x60 == 0x60
    bmp.write(bytes([0x04]))
    raw = bmp.read(6)
    assert bmp.regs[0x03] & 0x60 == 0
    raw_press = raw[0] | (raw[1] << 8) | (raw[2] << 16)
    assert raw_press > 0


def test_baro_raw_pressure_stays_positive_on_route_altitudes() -> None:
    nvm = pack_nvm()
    par_p1 = (struct.unpack_from("<h", nvm, 5)[0] - 16384) / 1048576.0
    par_p5 = struct.unpack_from("<H", nvm, 11)[0] * 8.0
    for altitude in (110.0, 160.0, 210.0):
        pressure = pressure_from_altitude(altitude)
        raw = int(round((pressure - par_p5) / par_p1))
        assert 0 < raw < 0xFFFFFF


def test_gyro_z_unwraps_heading_across_zero() -> None:
    flight = FlightState(PLAN_PATH)
    flight.step()

    class Sweep:
        def __init__(self) -> None:
            self.yaw = 350.0

        def step(self, _dt: float) -> tuple[float, float, float, float]:
            return 0.0, 0.0, self.yaw, 110.0

    sweep = Sweep()
    flight._flyer = sweep
    flight._mtime = PLAN_PATH.stat().st_mtime
    flight.yaw = 350.0
    sweep.yaw = 10.0
    flight._last = time.monotonic() - 0.05
    flight.step()
    assert flight.gyro_z > 0.0
    assert abs(flight.gyro_z - 400.0) < 1.0
