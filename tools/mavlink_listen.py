#!/usr/bin/env python3
from __future__ import annotations

import argparse
import socket
import struct
import sys
import time
from collections.abc import Iterator

MAVLINK_STX = 0xFD
MSG_HEARTBEAT = 0
MSG_ATTITUDE = 30
CRC_EXTRA = {MSG_HEARTBEAT: 50, MSG_ATTITUDE: 39}


def crc_acc(crc: int, byte: int) -> int:
    tmp = byte ^ (crc & 0xFF)
    tmp = (tmp ^ (tmp << 4)) & 0xFF
    return ((crc >> 8) ^ (tmp << 8) ^ (tmp << 3) ^ (tmp >> 4)) & 0xFFFF


def mavlink_crc(header_and_payload: bytes, extra: int) -> int:
    crc = 0xFFFF
    for byte in header_and_payload:
        crc = crc_acc(crc, byte)
    return crc_acc(crc, extra)


def gcs_heartbeat() -> bytes:
    payload = struct.pack("<IBBBBB", 0, 6, 8, 0, 4, 3)
    header = bytes([MAVLINK_STX, len(payload), 0, 0, 1, 255, 190, 0, 0, 0])
    crc = mavlink_crc(header[1:] + payload, CRC_EXTRA[MSG_HEARTBEAT])
    return header + payload + struct.pack("<H", crc)


def parse_frames(buf: bytes) -> Iterator[tuple[int, bytes]]:
    i = 0
    while i + 12 <= len(buf):
        if buf[i] != MAVLINK_STX:
            i += 1
            continue
        plen = buf[i + 1]
        incompat = buf[i + 2]
        sig = 13 if incompat & 0x01 else 0
        total = 12 + plen + sig
        if i + total > len(buf):
            break
        msgid = buf[i + 7] | (buf[i + 8] << 8) | (buf[i + 9] << 16)
        payload = buf[i + 10 : i + 10 + plen]
        extra = CRC_EXTRA.get(msgid)
        if extra is not None:
            got = struct.unpack_from("<H", buf, i + 10 + plen)[0]
            expect = mavlink_crc(buf[i + 1 : i + 10 + plen], extra)
            if got != expect:
                i += 1
                continue
        yield msgid, payload
        i += total


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--bind", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=14550)
    parser.add_argument("--px4-port", type=int, default=14540)
    parser.add_argument("--timeout", type=float, default=8.0)
    args = parser.parse_args()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind((args.bind, args.port))
    sock.settimeout(0.5)
    heartbeat = gcs_heartbeat()
    saw_heartbeat = False
    saw_attitude = False
    deadline = time.time() + args.timeout
    try:
        while time.time() < deadline and not (saw_heartbeat and saw_attitude):
            sock.sendto(heartbeat, ("127.0.0.1", args.px4_port))
            try:
                data, _addr = sock.recvfrom(2048)
            except socket.timeout:
                continue
            for msgid, payload in parse_frames(data):
                if msgid == MSG_HEARTBEAT:
                    saw_heartbeat = True
                    print("heartbeat", flush=True)
                elif msgid == MSG_ATTITUDE and len(payload) >= 16:
                    roll, pitch, yaw = struct.unpack_from("<fff", payload, 4)
                    saw_attitude = True
                    print(f"attitude roll={roll:.3f} pitch={pitch:.3f} yaw={yaw:.3f}", flush=True)
    finally:
        sock.close()
    if not (saw_heartbeat and saw_attitude):
        print("timeout waiting for PX4 MAVLink", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
