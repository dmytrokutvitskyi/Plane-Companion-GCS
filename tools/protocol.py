from __future__ import annotations

import struct
from dataclasses import asdict, dataclass
from enum import IntEnum

MAGIC = 0xAA55
VERSION = 0x01
MSG_TYPE = 0x01
FRAME_SIZE = 30
CRC_CHECK = 0x29B1

IPC_MAGIC = 0xC0DA
IPC_STRUCT = struct.Struct("<HHI16sIII4sf")

TOPIC_TELEMETRY = "companion/telemetry"
TOPIC_STATUS = "companion/status"
PANEL_SCHEMA = "companion.panel.v1"


class IpcType(IntEnum):
    HEALTH_REQ = 1
    HEALTH_ACK = 2
    GET_STATUS = 3
    STATUS = 4
    ENTER_OTA = 5
    LEAVE_OTA = 6


@dataclass(frozen=True)
class ImuFrame:
    seq: int
    ts_ms: int
    roll: float
    pitch: float
    yaw: float
    altitude: float
    magic: int = MAGIC
    version: int = VERSION
    msg_type: int = MSG_TYPE
    crc16: int = 0


@dataclass(frozen=True)
class IpcMessage:
    magic: int
    type: IpcType
    seq: int
    state: str
    crc_errors: int
    dropped_frames: int
    uptime_s: int
    slot: str
    hz: float


@dataclass(frozen=True)
class Telemetry:
    seq: int = 0
    ts_ms: int = 0
    roll: float = 0.0
    pitch: float = 0.0
    yaw: float = 0.0
    altitude: float = 0.0
    state: str = "INIT"
    crc_errors: int = 0
    dropped_frames: int = 0
    uptime_s: int = 0
    active_slot: str = "A"
    hz: float = 0.0
    mqtt_connected: bool = False
    pressure_pa: float = 0.0
    baro_altitude_m: float = 0.0
    baro_temp_c: float = 0.0
    spi_whoami: int = 0
    baro_ok: bool = False
    spi_ok: bool = False


@dataclass(frozen=True)
class Status:
    state: str = "INIT"
    crc_errors: int = 0
    dropped_frames: int = 0
    uptime_s: int = 0
    active_slot: str = "A"
    hz: float = 0.0
    mqtt_connected: bool = False


@dataclass(frozen=True)
class PanelSnapshot:
    schema: str
    telemetry: Telemetry
    status: Status
    link: str

    def to_json_dict(self) -> dict:
        return {
            "schema": self.schema,
            "link": self.link,
            "telemetry": asdict(self.telemetry),
            "status": asdict(self.status),
        }


def crc16_ccitt_false(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def encode_frame(
    seq: int, ts_ms: int, roll: float, pitch: float, yaw: float, altitude: float
) -> bytes:
    return encode_imu_frame(
        ImuFrame(seq=seq, ts_ms=ts_ms, roll=roll, pitch=pitch, yaw=yaw, altitude=altitude)
    )


def encode_imu_frame(frame: ImuFrame) -> bytes:
    body = struct.pack(
        "<HBBIIffff",
        frame.magic,
        frame.version,
        frame.msg_type,
        frame.seq & 0xFFFFFFFF,
        frame.ts_ms & 0xFFFFFFFF,
        frame.roll,
        frame.pitch,
        frame.yaw,
        frame.altitude,
    )
    if len(body) != 28:
        raise RuntimeError("IMU body must be 28 bytes")
    packed = body + struct.pack("<H", crc16_ccitt_false(body))
    if len(packed) != FRAME_SIZE:
        raise RuntimeError("IMU frame must be 30 bytes")
    return packed


def pack_ipc(message: IpcMessage) -> bytes:
    return IPC_STRUCT.pack(
        message.magic,
        int(message.type),
        message.seq,
        message.state.encode()[:16].ljust(16, b"\x00"),
        message.crc_errors,
        message.dropped_frames,
        message.uptime_s,
        message.slot.encode()[:4].ljust(4, b"\x00"),
        message.hz,
    )


def pack_ipc_health_req(seq: int = 1) -> bytes:
    return pack_ipc(
        IpcMessage(
            magic=IPC_MAGIC,
            type=IpcType.HEALTH_REQ,
            seq=seq,
            state="",
            crc_errors=0,
            dropped_frames=0,
            uptime_s=0,
            slot="",
            hz=0.0,
        )
    )


def unpack_ipc(data: bytes) -> IpcMessage:
    magic, typ, seq, state, crc, dropped, uptime, slot, hz = IPC_STRUCT.unpack(
        data[: IPC_STRUCT.size]
    )
    return IpcMessage(
        magic=magic,
        type=IpcType(typ),
        seq=seq,
        state=state.split(b"\x00", 1)[0].decode(),
        crc_errors=crc,
        dropped_frames=dropped,
        uptime_s=uptime,
        slot=slot.split(b"\x00", 1)[0].decode(),
        hz=hz,
    )
