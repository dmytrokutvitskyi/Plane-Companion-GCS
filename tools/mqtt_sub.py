from __future__ import annotations

import socket
import struct
from collections.abc import Callable


def _remaining(length: int) -> bytes:
    out = bytearray()
    while True:
        byte = length % 128
        length //= 128
        if length > 0:
            byte |= 0x80
        out.append(byte)
        if length == 0:
            return bytes(out)


def encode_connect(client_id: str) -> bytes:
    payload = (
        b"\x00\x04MQTT\x04\x02\x00\x1e"
        + struct.pack("!H", len(client_id))
        + client_id.encode()
    )
    return b"\x10" + _remaining(len(payload)) + payload


def encode_subscribe(packet_id: int, topics: list[str]) -> bytes:
    payload = struct.pack("!H", packet_id)
    for topic in topics:
        topic_b = topic.encode()
        payload += struct.pack("!H", len(topic_b)) + topic_b + b"\x00"
    return b"\x82" + _remaining(len(payload)) + payload


def encode_ping() -> bytes:
    return b"\xc0\x00"


def read_packet(sock: socket.socket) -> tuple[int, int, bytes]:
    first = _recv_exact(sock, 1)[0]
    multiplier = 1
    remaining = 0
    while True:
        encoded = _recv_exact(sock, 1)[0]
        remaining += (encoded & 127) * multiplier
        if encoded & 128 == 0:
            break
        multiplier *= 128
        if multiplier > 128 * 128 * 128:
            raise RuntimeError("MQTT remaining length overflow")
    payload = _recv_exact(sock, remaining) if remaining else b""
    return first >> 4, first, payload


def parse_publish(flags: int, payload: bytes) -> tuple[str, bytes]:
    if len(payload) < 2:
        raise ValueError("short MQTT PUBLISH")
    topic_len = struct.unpack("!H", payload[:2])[0]
    offset = 2 + topic_len
    if ((flags >> 1) & 0x03) > 0:
        offset += 2
    topic = payload[2 : 2 + topic_len].decode()
    return topic, payload[offset:]


def connect_and_subscribe(host: str, port: int, client_id: str, topics: list[str]) -> socket.socket:
    sock = socket.create_connection((host, port), timeout=5.0)
    sock.sendall(encode_connect(client_id))
    packet_type, _flags, payload = read_packet(sock)
    if packet_type != 2 or len(payload) < 2 or payload[1] != 0:
        sock.close()
        raise RuntimeError("MQTT CONNACK failed")
    sock.sendall(encode_subscribe(1, topics))
    packet_type, _flags, _payload = read_packet(sock)
    if packet_type != 9:
        sock.close()
        raise RuntimeError("MQTT SUBACK failed")
    sock.settimeout(1.0)
    return sock


def pump(sock: socket.socket, on_publish: Callable[[str, bytes], None]) -> None:
    packet_type, flags, payload = read_packet(sock)
    if packet_type == 3:
        topic, body = parse_publish(flags, payload)
        on_publish(topic, body)
    elif packet_type == 12:
        sock.sendall(encode_ping())


def _recv_exact(sock: socket.socket, size: int) -> bytes:
    buf = bytearray()
    while len(buf) < size:
        chunk = sock.recv(size - len(buf))
        if not chunk:
            raise ConnectionError("MQTT socket closed")
        buf.extend(chunk)
    return bytes(buf)
