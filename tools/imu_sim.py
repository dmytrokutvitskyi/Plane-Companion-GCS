#!/usr/bin/env python3
from __future__ import annotations

import argparse
import json
import math
import os
import socket
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from plan import PlanFlyer, load_plan, load_started_unix
from protocol import CRC_CHECK, crc16_ccitt_false, encode_frame

PLAN_PATH = Path(__file__).resolve().parents[1] / "plans" / "active.json"
PLAN_RESYNC_S = 0.25

CANFD_MTU = 72
CAN_RAW = 1
CAN_RAW_FD_FRAMES = 5


def open_can(iface: str) -> socket.socket:
    sock = socket.socket(socket.AF_CAN, socket.SOCK_RAW, CAN_RAW)
    sock.setsockopt(socket.SOL_CAN_RAW, CAN_RAW_FD_FRAMES, 1)
    sock.bind((iface,))
    return sock


def send_canfd(sock: socket.socket, payload: bytes) -> None:
    header = struct.pack("=IBBBB", 0x123, len(payload), 0x01, 0, 0)
    frame = header + payload.ljust(64, b"\x00")
    if len(frame) != CANFD_MTU:
        raise RuntimeError("CAN FD frame must be 72 bytes")
    sock.send(frame)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Plane Companion IMU simulator")
    parser.add_argument("--uart", default="/tmp/ttyIMU", help="UART PTY path")
    parser.add_argument("--can", default="", help="SocketCAN interface, e.g. vcan0")
    parser.add_argument("--hz", type=float, default=50.0)
    parser.add_argument("--count", type=int, default=0, help="Stop after N frames; 0 = run forever")
    parser.add_argument("--corrupt-crc", action="store_true")
    parser.add_argument("--drop-rate", type=float, default=0.0)
    parser.add_argument("--stall-sec", type=float, default=0.0)
    parser.add_argument("--stall-after", type=int, default=25)
    parser.add_argument("--nan-altitude", action="store_true")
    parser.add_argument("--burst", action="store_true")
    parser.add_argument("--seed-garbage", action="store_true")
    parser.add_argument("--plan", default=str(PLAN_PATH), help="Active autopilot plan JSON")
    return parser.parse_args()


def sample_attitude(t: float) -> tuple[float, float, float, float]:
    roll = 15.0 * math.sin(t)
    yaw = (t * 20.0) % 360.0
    altitude = 100.0 + 2.0 * math.sin(t * 0.3)
    pitch = 8.0 * math.cos(t * 0.3)
    return roll, pitch, yaw, altitude


def main() -> int:
    args = parse_args()
    if crc16_ccitt_false(b"123456789") != CRC_CHECK:
        print("CRC self-check failed", file=sys.stderr)
        return 1

    uart_fd = os.open(args.uart, os.O_WRONLY | os.O_NOCTTY)
    can_sock = open_can(args.can) if args.can else None
    period = 1.0 / args.hz if args.hz > 0 else 0.02
    seq = 0
    t0 = time.monotonic()
    last_step = t0
    stalled = False
    plan_path = Path(args.plan)
    plan_mtime = 0.0
    flyer: PlanFlyer | None = None
    plan_started: float | None = None
    plan_elapsed = 0.0

    try:
        if args.seed_garbage:
            os.write(uart_fd, b"\x00\x11\x22\xaa")
        while args.count == 0 or seq < args.count:
            if args.stall_sec > 0 and not stalled and seq >= args.stall_after:
                time.sleep(args.stall_sec)
                stalled = True

            now = time.monotonic()
            elapsed = now - t0
            dt = now - last_step
            last_step = now
            if plan_path.is_file():
                mtime = plan_path.stat().st_mtime
                if flyer is None or mtime != plan_mtime:
                    try:
                        flyer = PlanFlyer(load_plan(plan_path))
                        plan_started = load_started_unix(plan_path)
                        if plan_started is not None:
                            plan_elapsed = max(0.0, time.time() - plan_started)
                            flyer.step(plan_elapsed)
                        else:
                            plan_elapsed = 0.0
                        plan_mtime = mtime
                        dt = 0.0
                    except (OSError, ValueError, json.JSONDecodeError):
                        pass
            if flyer is not None:
                if plan_started is not None:
                    wall_elapsed = max(0.0, time.time() - plan_started)
                    if abs(wall_elapsed - plan_elapsed) > PLAN_RESYNC_S:
                        try:
                            flyer = PlanFlyer(load_plan(plan_path))
                            flyer.step(wall_elapsed)
                            plan_elapsed = wall_elapsed
                            dt = 0.0
                        except (OSError, ValueError, json.JSONDecodeError):
                            pass
                if dt > 0.0:
                    plan_elapsed += dt
                roll, pitch, yaw, altitude = flyer.step(dt)
            else:
                roll, pitch, yaw, altitude = sample_attitude(elapsed)
            if args.nan_altitude:
                altitude = float("nan")

            frame = encode_frame(seq, int(elapsed * 1000.0), roll, pitch, yaw, altitude)
            if args.corrupt_crc:
                bad = bytearray(frame)
                bad[28] ^= 0xFF
                frame = bytes(bad)

            drop = (
                args.drop_rate > 0.0
                and ((seq * 1103515245 + 12345) & 0x7FFFFFFF) / 0x7FFFFFFF < args.drop_rate
            )
            if not drop:
                repeats = 8 if args.burst and seq % 10 == 0 else 1
                for _ in range(repeats):
                    os.write(uart_fd, frame)
                    if can_sock is not None:
                        send_canfd(can_sock, frame)

            seq += 1
            sleep_for = period - ((time.monotonic() - t0) - (seq - 1) * period)
            if sleep_for > 0 and (not args.burst or seq % 10 != 0):
                time.sleep(sleep_for)
    except KeyboardInterrupt:
        return 0
    finally:
        os.close(uart_fd)
        if can_sock is not None:
            can_sock.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
