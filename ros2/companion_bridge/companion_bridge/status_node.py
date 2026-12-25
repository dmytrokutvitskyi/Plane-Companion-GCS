#!/usr/bin/env python3
import json
import os
import sys
from pathlib import Path

import rclpy
from rclpy.node import Node
from std_msgs.msg import String

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
from protocol import TOPIC_STATUS
from telemetry_codec import decode_status

try:
    import paho.mqtt.client as mqtt
except ImportError:
    mqtt = None


class StatusNode(Node):
    def __init__(self) -> None:
        super().__init__("companion_status_bridge")
        self.pub = self.create_publisher(String, "companion/status", 10)
        if mqtt is None:
            self.get_logger().error("paho-mqtt is required")
            return
        if hasattr(mqtt, "CallbackAPIVersion"):
            self.client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="ros2-bridge")
        else:
            self.client = mqtt.Client(client_id="ros2-bridge")
        self.client.on_message = self.on_message
        host = os.environ.get("COMPANION_MQTT_HOST", "127.0.0.1")
        port = int(os.environ.get("COMPANION_MQTT_PORT", "1883"))
        self.client.connect(host, port, 30)
        self.client.subscribe(TOPIC_STATUS)
        self.client.loop_start()

    def close(self) -> None:
        if mqtt is None or not hasattr(self, "client"):
            return
        self.client.loop_stop()
        self.client.disconnect()

    def on_message(self, _client, _userdata, message) -> None:
        try:
            status = decode_status(bytes(message.payload))
        except (ValueError, UnicodeDecodeError):
            return
        out = String()
        out.data = json.dumps(
            {
                "state": status.state,
                "crc_errors": status.crc_errors,
                "dropped_frames": status.dropped_frames,
                "uptime_s": status.uptime_s,
                "active_slot": status.active_slot,
                "hz": status.hz,
                "mqtt_connected": status.mqtt_connected,
            },
            separators=(",", ":"),
        )
        self.pub.publish(out)


def main() -> None:
    rclpy.init()
    node = StatusNode()
    try:
        rclpy.spin(node)
    finally:
        node.close()
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()
