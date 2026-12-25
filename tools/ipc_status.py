#!/usr/bin/env python3
from __future__ import annotations

import argparse
import socket
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from protocol import IPC_MAGIC, IpcType, pack_ipc_health_req, unpack_ipc


def query(path: str):
    with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as sock:
        sock.settimeout(2.0)
        sock.connect(path)
        sock.send(pack_ipc_health_req())
        return unpack_ipc(sock.recv(128))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--ipc", default="/tmp/companion-run/ipc.sock")
    args = parser.parse_args()
    info = query(args.ipc)
    print(
        {
            "magic": info.magic,
            "type": int(info.type),
            "seq": info.seq,
            "state": info.state,
            "crc_errors": info.crc_errors,
            "dropped": info.dropped_frames,
            "uptime_s": info.uptime_s,
            "slot": info.slot,
            "hz": info.hz,
        }
    )
    return 0 if info.magic == IPC_MAGIC and info.type == IpcType.HEALTH_ACK else 1


if __name__ == "__main__":
    sys.exit(main())
