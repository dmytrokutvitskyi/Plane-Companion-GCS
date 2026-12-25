from __future__ import annotations

import struct

from protocol import Status, Telemetry


def _read_varint(data: bytes, offset: int) -> tuple[int, int]:
    shift = 0
    value = 0
    while offset < len(data):
        byte = data[offset]
        offset += 1
        value |= (byte & 0x7F) << shift
        if byte & 0x80 == 0:
            return value, offset
        shift += 7
        if shift > 35:
            break
    raise ValueError("truncated protobuf varint")


def _read_len(data: bytes, offset: int) -> tuple[bytes, int]:
    size, offset = _read_varint(data, offset)
    end = offset + size
    if end > len(data):
        raise ValueError("truncated protobuf bytes")
    return data[offset:end], end


def decode_telemetry(data: bytes) -> Telemetry:
    values: dict[str, object] = {
        "seq": 0,
        "ts_ms": 0,
        "roll": 0.0,
        "pitch": 0.0,
        "yaw": 0.0,
        "altitude": 0.0,
        "state": "INIT",
        "crc_errors": 0,
        "dropped_frames": 0,
        "uptime_s": 0,
        "active_slot": "A",
        "hz": 0.0,
        "mqtt_connected": False,
        "pressure_pa": 0.0,
        "baro_altitude_m": 0.0,
        "baro_temp_c": 0.0,
        "spi_whoami": 0,
        "baro_ok": False,
        "spi_ok": False,
    }
    offset = 0
    while offset < len(data):
        key, offset = _read_varint(data, offset)
        field = key >> 3
        wire = key & 7
        if field == 1 and wire == 0:
            values["seq"], offset = _read_varint(data, offset)
        elif field == 2 and wire == 0:
            values["ts_ms"], offset = _read_varint(data, offset)
        elif field == 3 and wire == 5:
            values["roll"] = struct.unpack_from("<f", data, offset)[0]
            offset += 4
        elif field == 4 and wire == 5:
            values["pitch"] = struct.unpack_from("<f", data, offset)[0]
            offset += 4
        elif field == 5 and wire == 5:
            values["yaw"] = struct.unpack_from("<f", data, offset)[0]
            offset += 4
        elif field == 6 and wire == 5:
            values["altitude"] = struct.unpack_from("<f", data, offset)[0]
            offset += 4
        elif field == 7 and wire == 2:
            raw, offset = _read_len(data, offset)
            values["state"] = raw.decode()
        elif field == 8 and wire == 0:
            values["crc_errors"], offset = _read_varint(data, offset)
        elif field == 9 and wire == 0:
            values["dropped_frames"], offset = _read_varint(data, offset)
        elif field == 10 and wire == 0:
            values["uptime_s"], offset = _read_varint(data, offset)
        elif field == 11 and wire == 2:
            raw, offset = _read_len(data, offset)
            values["active_slot"] = raw.decode()
        elif field == 12 and wire == 5:
            values["hz"] = struct.unpack_from("<f", data, offset)[0]
            offset += 4
        elif field == 13 and wire == 0:
            flag, offset = _read_varint(data, offset)
            values["mqtt_connected"] = flag != 0
        elif field == 14 and wire == 5:
            values["pressure_pa"] = struct.unpack_from("<f", data, offset)[0]
            offset += 4
        elif field == 15 and wire == 5:
            values["baro_altitude_m"] = struct.unpack_from("<f", data, offset)[0]
            offset += 4
        elif field == 16 and wire == 5:
            values["baro_temp_c"] = struct.unpack_from("<f", data, offset)[0]
            offset += 4
        elif field == 17 and wire == 0:
            values["spi_whoami"], offset = _read_varint(data, offset)
        elif field == 18 and wire == 0:
            flag, offset = _read_varint(data, offset)
            values["baro_ok"] = flag != 0
        elif field == 19 and wire == 0:
            flag, offset = _read_varint(data, offset)
            values["spi_ok"] = flag != 0
        else:
            offset = _skip(data, offset, wire)
    return Telemetry(
        seq=int(values["seq"]),
        ts_ms=int(values["ts_ms"]),
        roll=float(values["roll"]),
        pitch=float(values["pitch"]),
        yaw=float(values["yaw"]),
        altitude=float(values["altitude"]),
        state=str(values["state"]),
        crc_errors=int(values["crc_errors"]),
        dropped_frames=int(values["dropped_frames"]),
        uptime_s=int(values["uptime_s"]),
        active_slot=str(values["active_slot"]),
        hz=float(values["hz"]),
        mqtt_connected=bool(values["mqtt_connected"]),
        pressure_pa=float(values["pressure_pa"]),
        baro_altitude_m=float(values["baro_altitude_m"]),
        baro_temp_c=float(values["baro_temp_c"]),
        spi_whoami=int(values["spi_whoami"]),
        baro_ok=bool(values["baro_ok"]),
        spi_ok=bool(values["spi_ok"]),
    )


def decode_status(data: bytes) -> Status:
    values: dict[str, object] = {
        "state": "INIT",
        "crc_errors": 0,
        "dropped_frames": 0,
        "uptime_s": 0,
        "active_slot": "A",
        "hz": 0.0,
        "mqtt_connected": False,
    }
    offset = 0
    while offset < len(data):
        key, offset = _read_varint(data, offset)
        field = key >> 3
        wire = key & 7
        if field == 1 and wire == 2:
            raw, offset = _read_len(data, offset)
            values["state"] = raw.decode()
        elif field == 2 and wire == 0:
            values["crc_errors"], offset = _read_varint(data, offset)
        elif field == 3 and wire == 0:
            values["dropped_frames"], offset = _read_varint(data, offset)
        elif field == 4 and wire == 0:
            values["uptime_s"], offset = _read_varint(data, offset)
        elif field == 5 and wire == 2:
            raw, offset = _read_len(data, offset)
            values["active_slot"] = raw.decode()
        elif field == 6 and wire == 5:
            values["hz"] = struct.unpack_from("<f", data, offset)[0]
            offset += 4
        elif field == 7 and wire == 0:
            flag, offset = _read_varint(data, offset)
            values["mqtt_connected"] = flag != 0
        else:
            offset = _skip(data, offset, wire)
    return Status(
        state=str(values["state"]),
        crc_errors=int(values["crc_errors"]),
        dropped_frames=int(values["dropped_frames"]),
        uptime_s=int(values["uptime_s"]),
        active_slot=str(values["active_slot"]),
        hz=float(values["hz"]),
        mqtt_connected=bool(values["mqtt_connected"]),
    )


def _skip(data: bytes, offset: int, wire: int) -> int:
    if wire == 0:
        _, offset = _read_varint(data, offset)
        return offset
    if wire == 1:
        return offset + 8
    if wire == 2:
        _, offset = _read_len(data, offset)
        return offset
    if wire == 5:
        return offset + 4
    raise ValueError("unsupported protobuf wire type")
