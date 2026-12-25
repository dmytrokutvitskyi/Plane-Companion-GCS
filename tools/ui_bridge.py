#!/usr/bin/env python3
from __future__ import annotations

import argparse
import asyncio
import base64
import hashlib
import json
import socket
import threading
import time
from pathlib import Path

from plan import MAX_PLAN_BYTES, load_plan, parse_plan, save_plan
from protocol import PANEL_SCHEMA, TOPIC_STATUS, TOPIC_TELEMETRY, PanelSnapshot, Status, Telemetry
from telemetry_codec import decode_status, decode_telemetry
from mqtt_sub import connect_and_subscribe, encode_ping, pump

ROOT = Path(__file__).resolve().parents[1]
UI = ROOT / "ui"
PLAN_PATH = ROOT / "plans" / "active.json"
WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
MAX_WS_PAYLOAD = 1 << 20
CONTENT_TYPES = {
    ".html": "text/html; charset=utf-8",
    ".js": "application/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".ttf": "font/ttf",
}


class PanelHub:
    def __init__(self) -> None:
        self.telemetry = Telemetry()
        self.status = Status()
        self.link = "down"
        self.clients: set[asyncio.Queue[str]] = set()
        self.loop: asyncio.AbstractEventLoop | None = None

    def snapshot(self) -> PanelSnapshot:
        return PanelSnapshot(
            schema=PANEL_SCHEMA,
            telemetry=self.telemetry,
            status=self.status,
            link=self.link,
        )

    def publish_threadsafe(self) -> None:
        if self.loop is None:
            return
        payload = json.dumps(self.snapshot().to_json_dict(), separators=(",", ":"))
        self.loop.call_soon_threadsafe(self._fanout, payload)

    def _fanout(self, payload: str) -> None:
        stale: list[asyncio.Queue[str]] = []
        for queue in self.clients:
            if queue.full():
                stale.append(queue)
                continue
            queue.put_nowait(payload)
        for queue in stale:
            self.clients.discard(queue)


HUB = PanelHub()


def mqtt_worker(host: str, port: int) -> None:
    topics = [TOPIC_TELEMETRY, TOPIC_STATUS]
    while True:
        sock: socket.socket | None = None
        try:
            sock = connect_and_subscribe(host, port, "ui-bridge", topics)
            HUB.link = "up"
            HUB.publish_threadsafe()
            last_ping = time.monotonic()
            while True:
                try:
                    pump(sock, on_mqtt)
                except socket.timeout:
                    if time.monotonic() - last_ping >= 10.0:
                        sock.sendall(encode_ping())
                        last_ping = time.monotonic()
        except (OSError, RuntimeError, ValueError, ConnectionError):
            HUB.link = "down"
            HUB.publish_threadsafe()
            time.sleep(1.0)
        finally:
            if sock is not None:
                sock.close()


def on_mqtt(topic: str, body: bytes) -> None:
    if topic == TOPIC_TELEMETRY:
        HUB.telemetry = decode_telemetry(body)
        HUB.link = "up"
        HUB.publish_threadsafe()
    elif topic == TOPIC_STATUS:
        HUB.status = decode_status(body)
        HUB.link = "up"
        HUB.publish_threadsafe()


def websocket_accept(key: str) -> str:
    digest = hashlib.sha1((key + WS_GUID).encode()).digest()
    return base64.b64encode(digest).decode()


def http_response(status: str, body: bytes = b"", content_type: str = "text/plain") -> bytes:
    header = (
        f"HTTP/1.1 {status}\r\n"
        f"Content-Type: {content_type}\r\n"
        f"Content-Length: {len(body)}\r\n"
        "Connection: close\r\n"
        "\r\n"
    )
    return header.encode() + body


def ws_frame(payload: bytes, opcode: int = 0x1) -> bytes:
    header = bytearray([0x80 | opcode])
    n = len(payload)
    if n < 126:
        header.append(n)
    elif n < 65536:
        header.append(126)
        header.extend(n.to_bytes(2, "big"))
    else:
        header.append(127)
        header.extend(n.to_bytes(8, "big"))
    return bytes(header) + payload


async def handle(reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
    try:
        request = await reader.readuntil(b"\r\n\r\n")
    except (asyncio.IncompleteReadError, asyncio.LimitOverrunError):
        writer.close()
        return
    line = request.split(b"\r\n", 1)[0].decode("ascii", "replace")
    parts = line.split(" ")
    method = parts[0] if parts else "GET"
    path = parts[1] if len(parts) > 1 else "/"
    path = path.split("?", 1)[0]
    headers = request.decode("latin1")
    if path.startswith("/ws") and "Upgrade: websocket" in headers:
        key = ""
        for raw in headers.split("\r\n"):
            if raw.lower().startswith("sec-websocket-key:"):
                key = raw.split(":", 1)[1].strip()
        writer.write(
            (
                "HTTP/1.1 101 Switching Protocols\r\n"
                "Upgrade: websocket\r\n"
                "Connection: Upgrade\r\n"
                f"Sec-WebSocket-Accept: {websocket_accept(key)}\r\n"
                "\r\n"
            ).encode()
        )
        await writer.drain()
        await serve_panel(reader, writer)
        return

    if path == "/plan":
        await handle_plan(method, headers, reader, writer)
        return

    rel = "index.html" if path in ("/", "/index.html") else path.lstrip("/")
    file_path = (UI / rel).resolve()
    if UI.resolve() not in file_path.parents and file_path != UI.resolve():
        writer.write(http_response("403 Forbidden"))
    elif not file_path.is_file():
        writer.write(http_response("404 Not Found"))
    else:
        body = file_path.read_bytes()
        ctype = CONTENT_TYPES.get(file_path.suffix, "application/octet-stream")
        writer.write(http_response("200 OK", body, ctype))
    await writer.drain()
    writer.close()


def content_length(headers: str) -> int:
    for raw in headers.split("\r\n"):
        if raw.lower().startswith("content-length:"):
            try:
                return int(raw.split(":", 1)[1].strip())
            except ValueError:
                return -1
    return -1


async def handle_plan(
    method: str,
    headers: str,
    reader: asyncio.StreamReader,
    writer: asyncio.StreamWriter,
) -> None:
    if method == "GET":
        if not PLAN_PATH.is_file():
            writer.write(http_response("404 Not Found"))
        else:
            body = PLAN_PATH.read_bytes()
            writer.write(http_response("200 OK", body, "application/json; charset=utf-8"))
        await writer.drain()
        writer.close()
        return
    if method != "POST":
        writer.write(http_response("405 Method Not Allowed"))
        await writer.drain()
        writer.close()
        return
    length = content_length(headers)
    if length < 0 or length > MAX_PLAN_BYTES:
        writer.write(http_response("400 Bad Request", b"invalid plan size"))
        await writer.drain()
        writer.close()
        return
    try:
        body = await reader.readexactly(length)
        plan = parse_plan(body)
        save_plan(PLAN_PATH, plan)
        load_plan(PLAN_PATH)
    except (
        asyncio.IncompleteReadError,
        ValueError,
        json.JSONDecodeError,
        UnicodeDecodeError,
        OSError,
    ):
        writer.write(http_response("400 Bad Request", b"invalid plan"))
        await writer.drain()
        writer.close()
        return
    payload = PLAN_PATH.read_bytes()
    writer.write(http_response("200 OK", payload, "application/json; charset=utf-8"))
    await writer.drain()
    writer.close()


async def serve_panel(reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
    queue: asyncio.Queue[str] = asyncio.Queue(maxsize=8)
    HUB.clients.add(queue)
    queue.put_nowait(json.dumps(HUB.snapshot().to_json_dict(), separators=(",", ":")))
    sender = asyncio.create_task(ws_sender(writer, queue))
    try:
        while True:
            hdr = await reader.readexactly(2)
            opcode = hdr[0] & 0x0F
            masked = hdr[1] & 0x80
            length = hdr[1] & 0x7F
            if length == 126:
                length = int.from_bytes(await reader.readexactly(2), "big")
            elif length == 127:
                length = int.from_bytes(await reader.readexactly(8), "big")
            if length > MAX_WS_PAYLOAD:
                break
            mask = await reader.readexactly(4) if masked else b"\x00\x00\x00\x00"
            payload = bytearray(await reader.readexactly(length))
            for i in range(length):
                payload[i] ^= mask[i % 4]
            if opcode == 8:
                break
            if opcode == 9:
                writer.write(ws_frame(bytes(payload), 0xA))
                await writer.drain()
    except (asyncio.IncompleteReadError, ConnectionError):
        pass
    finally:
        sender.cancel()
        HUB.clients.discard(queue)
        writer.close()


async def ws_sender(writer: asyncio.StreamWriter, queue: asyncio.Queue[str]) -> None:
    try:
        while True:
            payload = await queue.get()
            writer.write(ws_frame(payload.encode()))
            await writer.drain()
    except (ConnectionError, asyncio.CancelledError):
        pass


async def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--mqtt-host", default="127.0.0.1")
    parser.add_argument("--mqtt-port", type=int, default=1883)
    args = parser.parse_args()

    HUB.loop = asyncio.get_running_loop()
    thread = threading.Thread(
        target=mqtt_worker, args=(args.mqtt_host, args.mqtt_port), daemon=True
    )
    thread.start()

    server = await asyncio.start_server(handle, args.host, args.port)
    print(f"UI http://{args.host}:{args.port}", flush=True)
    async with server:
        await server.serve_forever()


if __name__ == "__main__":
    asyncio.run(main())
