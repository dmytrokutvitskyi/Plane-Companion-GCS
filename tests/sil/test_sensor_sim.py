import os
import socket
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
STAND_CONTAINER = "plane-mqtt"


def _seqpacket_supported() -> bool:
    try:
        sock = socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET)
    except OSError:
        return False
    sock.close()
    return True


def _run_in_stand_container() -> None:
    if os.environ.get("UAV_SENSOR_SIM_IN_CONTAINER") == "1":
        raise AssertionError("AF_UNIX SOCK_SEQPACKET is required")
    proc = subprocess.run(
        [
            "docker",
            "exec",
            "-e",
            "UAV_SENSOR_SIM_IN_CONTAINER=1",
            "-w",
            "/src",
            STAND_CONTAINER,
            "python3",
            "-m",
            "pytest",
            "tests/sil/test_sensor_sim.py::test_spi_whoami_and_i2c_chip_id",
            "-q",
        ],
        cwd=ROOT,
        check=False,
        capture_output=True,
        text=True,
    )
    assert proc.returncode == 0, proc.stdout + proc.stderr


def _wait_socket(path: Path) -> None:
    for _ in range(50):
        if path.exists():
            return
        time.sleep(0.05)
    raise AssertionError(f"socket did not appear: {path}")


def test_spi_whoami_and_i2c_chip_id(tmp_path: Path) -> None:
    if not _seqpacket_supported():
        _run_in_stand_container()
        return
    spi = tmp_path / "spi.sock"
    i2c = tmp_path / "i2c.sock"
    proc = subprocess.Popen(
        [sys.executable, str(ROOT / "tools" / "sensor_sim.py"), "--spi", str(spi), "--i2c", str(i2c)],
        cwd=ROOT,
    )
    try:
        _wait_socket(spi)
        _wait_socket(i2c)
        with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as sock:
            sock.connect(str(spi))
            sock.send(bytes([0x53, 2, 0, 0xF5, 0x00]))
            rsp = sock.recv(16)
        assert rsp[0] == 0x53
        assert rsp[4] == 0x47

        with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as sock:
            sock.connect(str(i2c))
            sock.send(bytes([0x49, 0x76, 1, 1, 0x00]))
            rsp = sock.recv(16)
        assert rsp[0] == 0x49
        assert rsp[1] == 0
        assert rsp[3] == 0x60

        with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as sock:
            sock.connect(str(i2c))
            sock.send(bytes([0x49, 0x20, 1, 1, 0x00]))
            rsp = sock.recv(16)
        assert rsp[1] == 1

        with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as sock:
            sock.connect(str(spi))
            sock.send(bytes([0x53, 3, 0, 0x4E, 0x0F, 0x00]))
            sock.recv(16)
            sock.send(bytes([0x53, 3, 0, 0x9D, 0x00, 0x00]))
            rsp = sock.recv(16)
        assert rsp[4] != 0x80

        with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as sock:
            sock.connect(str(i2c))
            sock.send(bytes([0x49, 0x76, 2, 0, 0x1B, 0x33]))
            sock.recv(8)
            sock.send(bytes([0x49, 0x76, 1, 1, 0x03]))
            status = sock.recv(8)
            sock.send(bytes([0x49, 0x76, 1, 6, 0x04]))
            data = sock.recv(16)
        assert status[3] & 0x60 == 0x60
        raw_press = data[3] | (data[4] << 8) | (data[5] << 16)
        assert raw_press > 0
    finally:
        proc.terminate()
        proc.wait(timeout=2)
