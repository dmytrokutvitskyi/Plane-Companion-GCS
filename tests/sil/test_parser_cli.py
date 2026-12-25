import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from protocol import crc16_ccitt_false, encode_frame  # noqa: E402


def test_crc_check_value():
    assert crc16_ccitt_false(b"123456789") == 0x29B1


def test_frame_length_and_crc():
    frame = encode_frame(9, 180, 1.0, 2.0, 3.0, 4.0)
    assert len(frame) == 30
    magic, version, msg_type, seq = struct.unpack_from("<HBBI", frame, 0)
    assert magic == 0xAA55
    assert version == 1
    assert msg_type == 1
    assert seq == 9
    crc = struct.unpack_from("<H", frame, 28)[0]
    assert crc == crc16_ccitt_false(frame[:28])
