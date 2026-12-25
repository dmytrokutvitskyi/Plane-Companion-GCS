import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
VIEW = ROOT / "ui" / "flight_view.js"


def _node(script: str) -> dict:
    result = subprocess.run(
        ["node", "-e", script],
        check=True,
        capture_output=True,
        text=True,
    )
    return json.loads(result.stdout)


def test_lerp_angle_crosses_zero_and_negative_yaw() -> None:
    data = _node(
        f"""
        require({json.dumps(str(VIEW))});
        const a = FlightView.lerpAngle(350, 10, 0.5);
        const b = FlightView.lerpAngle(10, -10, 0.5);
        const c = FlightView.lerpAngle(-20, 20, 0.5);
        process.stdout.write(JSON.stringify({{ a, b, c }}));
        """
    )
    assert abs(data["a"] - 0.0) < 1e-6 or abs(data["a"] - 360.0) < 1e-6
    assert abs(data["b"] - 0.0) < 1e-6
    assert abs(data["c"] - 0.0) < 1e-6


def test_chase_camera_stays_behind_the_nose() -> None:
    data = _node(
        f"""
        require({json.dumps(str(VIEW))});
        const cam = FlightView.chaseCamera(0, 0, 110, 0);
        process.stdout.write(JSON.stringify(cam));
        """
    )
    assert abs(data["x"]) < 1e-6
    assert abs(data["y"] - 200) < 1e-6
    assert abs(data["alt"] - 238) < 1e-6
    assert data["yaw"] == 0
    assert data["pitch"] == -40


def test_rear_view_holds_for_heading_roll_and_pitch() -> None:
    data = _node(
        f"""
        require({json.dumps(str(VIEW))});
        let rear = 0;
        let front = 0;
        let oppositeRear = 0;
        for (let yaw = 0; yaw < 360; yaw += 5) {{
          for (const roll of [-44, -20, 0, 20, 44]) {{
            for (const pitch of [-8, 0, 8]) {{
              const pose = {{ x: 12, y: -8, alt: 140, roll, pitch, yaw }};
              if (FlightView.isRearView(pose)) rear += 1;
              else front += 1;
              const cam = FlightView.chaseCamera(pose.x, pose.y, pose.alt, yaw + 180);
              if (FlightView.isRearView(pose, cam)) oppositeRear += 1;
            }}
          }}
        }}
        process.stdout.write(JSON.stringify({{ rear, front, oppositeRear }}));
        """
    )
    assert data["front"] == 0
    assert data["rear"] > 0
    assert data["oppositeRear"] == 0


def test_camera_yaw_opposite_aircraft_is_front_view() -> None:
    data = _node(
        f"""
        require({json.dumps(str(VIEW))});
        const pose = {{ x: 0, y: 0, alt: 110, roll: 0, pitch: 0, yaw: 90 }};
        const cam = FlightView.chaseCamera(pose.x, pose.y, pose.alt, pose.yaw + 180);
        process.stdout.write(JSON.stringify({{
          rear: FlightView.isRearView(pose),
          front: !FlightView.isRearView(pose, cam),
        }}));
        """
    )
    assert data["rear"] is True
    assert data["front"] is True
