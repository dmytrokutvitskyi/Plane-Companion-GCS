from __future__ import annotations

import json
import math
import time
from dataclasses import dataclass
from pathlib import Path


MAX_PLAN_BYTES = 65536
MAX_WAYPOINTS = 64
SPEED_DEFAULT_MPS = 20.0
SPEED_MIN_MPS = 0.5
SPEED_MAX_MPS = 80.0
STANDARD_GRAVITY_MPS2 = 9.80665
BANK_LIMIT_DEG = 45.0
TRACK_BACK_M = 6.0
TRACK_AHEAD_M = 10.0
TRACK_CURVATURE_M = 14.0
PITCH_LOOK_M = 8.0
SPLINE_ALPHA = 0.5
SPLINE_SAMPLES = 24
PATH_EPS_M = 1e-3


@dataclass(frozen=True)
class Waypoint:
    x_m: float
    y_m: float
    alt_m: float


@dataclass(frozen=True)
class FlightPlan:
    name: str
    speed_mps: float
    waypoints: tuple[Waypoint, ...]

    def to_json_dict(self) -> dict:
        return {
            "name": self.name,
            "speed_mps": self.speed_mps,
            "waypoints": [
                {"x_m": wp.x_m, "y_m": wp.y_m, "alt_m": wp.alt_m} for wp in self.waypoints
            ],
        }


def _finite(value: object, field: str) -> float:
    try:
        number = float(value)
    except (TypeError, ValueError) as exc:
        raise ValueError(f"{field} must be a number") from exc
    if not math.isfinite(number):
        raise ValueError(f"{field} must be finite")
    return number


def parse_plan(raw: bytes | str) -> FlightPlan:
    if isinstance(raw, bytes):
        if len(raw) > MAX_PLAN_BYTES:
            raise ValueError("plan file is too large")
        text = raw.decode("utf-8")
    else:
        text = raw
        if len(text.encode("utf-8")) > MAX_PLAN_BYTES:
            raise ValueError("plan file is too large")
    data = json.loads(text)
    if not isinstance(data, dict):
        raise ValueError("plan must be a JSON object")
    name = str(data.get("name") or "plan").strip() or "plan"
    speed = _finite(data.get("speed_mps", SPEED_DEFAULT_MPS), "speed_mps")
    if speed <= SPEED_MIN_MPS or speed > SPEED_MAX_MPS:
        raise ValueError(f"speed_mps must be between {SPEED_MIN_MPS} and {SPEED_MAX_MPS}")
    items = data.get("waypoints")
    if not isinstance(items, list) or len(items) < 2 or len(items) > MAX_WAYPOINTS:
        raise ValueError("waypoints must contain 2 to 64 points")
    waypoints: list[Waypoint] = []
    for index, item in enumerate(items):
        if not isinstance(item, dict):
            raise ValueError(f"waypoint {index} must be an object")
        waypoints.append(
            Waypoint(
                x_m=_finite(item.get("x_m"), "x_m"),
                y_m=_finite(item.get("y_m"), "y_m"),
                alt_m=_finite(item.get("alt_m"), "alt_m"),
            )
        )
    return FlightPlan(name=name[:40], speed_mps=speed, waypoints=tuple(waypoints))


def load_plan(path: Path) -> FlightPlan:
    return parse_plan(path.read_bytes())


def load_started_unix(path: Path) -> float | None:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError, UnicodeDecodeError):
        return None
    if not isinstance(data, dict) or "started_unix" not in data:
        return None
    try:
        value = float(data["started_unix"])
    except (TypeError, ValueError):
        return None
    if not math.isfinite(value):
        return None
    return value


def plan_payload(plan: FlightPlan, started_unix: float | None = None) -> dict:
    payload = plan.to_json_dict()
    payload["started_unix"] = time.time() if started_unix is None else started_unix
    return payload


def save_plan(path: Path, plan: FlightPlan) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(plan_payload(plan), indent=2) + "\n", encoding="utf-8")
    tmp.replace(path)


def _knot(previous: float, start: tuple[float, float, float], end: tuple[float, float, float]) -> float:
    distance = math.hypot(end[0] - start[0], end[1] - start[1])
    return previous + max(distance, PATH_EPS_M) ** SPLINE_ALPHA


def _lerp_point(
    start: tuple[float, float, float],
    end: tuple[float, float, float],
    start_t: float,
    end_t: float,
    t: float,
) -> tuple[float, float, float]:
    span = end_t - start_t
    if abs(span) < 1e-9:
        return start
    left = (end_t - t) / span
    right = (t - start_t) / span
    return (
        start[0] * left + end[0] * right,
        start[1] * left + end[1] * right,
        start[2] * left + end[2] * right,
    )


def _spline_point(
    p0: tuple[float, float, float],
    p1: tuple[float, float, float],
    p2: tuple[float, float, float],
    p3: tuple[float, float, float],
    u: float,
) -> tuple[float, float, float]:
    t0 = 0.0
    t1 = _knot(t0, p0, p1)
    t2 = _knot(t1, p1, p2)
    t3 = _knot(t2, p2, p3)
    t = t1 + (t2 - t1) * min(1.0, max(0.0, u))
    a1 = _lerp_point(p0, p1, t0, t1, t)
    a2 = _lerp_point(p1, p2, t1, t2, t)
    a3 = _lerp_point(p2, p3, t2, t3, t)
    b1 = _lerp_point(a1, a2, t0, t2, t)
    b2 = _lerp_point(a2, a3, t1, t3, t)
    return _lerp_point(b1, b2, t1, t2, t)


class PlanFlyer:
    def __init__(self, plan: FlightPlan) -> None:
        self.plan = plan
        self.distance_m = 0.0
        self.path_length_m = 0.0
        self.samples: list[tuple[float, float, float, float]] = []
        self.x_m = plan.waypoints[0].x_m
        self.y_m = plan.waypoints[0].y_m
        self.alt_m = plan.waypoints[0].alt_m
        self.yaw = 0.0
        self.roll = 0.0
        self.pitch = 0.0
        self._build_path()
        self._place()
        self.yaw = self._track_heading()
        self.roll = self._track_roll()
        self.pitch = self._track_pitch()

    def _control_points(self) -> list[tuple[float, float, float]]:
        points: list[tuple[float, float, float]] = []
        for waypoint in self.plan.waypoints:
            point = (waypoint.x_m, waypoint.y_m, waypoint.alt_m)
            if points and math.hypot(point[0] - points[-1][0], point[1] - points[-1][1]) < PATH_EPS_M:
                points[-1] = point
                continue
            points.append(point)
        if len(points) >= 2 and math.hypot(points[0][0] - points[-1][0], points[0][1] - points[-1][1]) < PATH_EPS_M:
            points.pop()
        return points

    def _build_path(self) -> None:
        points = self._control_points()
        self.samples = []
        if len(points) < 2:
            self.samples = [(0.0, self.x_m, self.y_m, self.alt_m)]
            self.path_length_m = 0.0
            return
        travelled = 0.0
        previous: tuple[float, float, float] | None = None
        count = len(points)
        for index in range(count):
            p0 = points[(index - 1) % count]
            p1 = points[index]
            p2 = points[(index + 1) % count]
            p3 = points[(index + 2) % count]
            for sample in range(SPLINE_SAMPLES):
                point = _spline_point(p0, p1, p2, p3, sample / SPLINE_SAMPLES)
                if previous is not None:
                    travelled += math.hypot(point[0] - previous[0], point[1] - previous[1])
                self.samples.append((travelled, point[0], point[1], point[2]))
                previous = point
        if previous is not None:
            first = self.samples[0]
            travelled += math.hypot(first[1] - previous[0], first[2] - previous[1])
            self.samples.append((travelled, first[1], first[2], first[3]))
        self.path_length_m = travelled

    def _point_at(self, distance: float) -> tuple[float, float, float]:
        if not self.samples or self.path_length_m < PATH_EPS_M:
            return self.x_m, self.y_m, self.alt_m
        target = distance % self.path_length_m
        low = 0
        high = len(self.samples) - 1
        while low < high:
            mid = (low + high) // 2
            if self.samples[mid][0] < target:
                low = mid + 1
            else:
                high = mid
        index = max(1, low)
        start = self.samples[index - 1]
        end = self.samples[index]
        span = end[0] - start[0]
        ratio = 0.0 if span < PATH_EPS_M else (target - start[0]) / span
        return (
            start[1] + (end[1] - start[1]) * ratio,
            start[2] + (end[2] - start[2]) * ratio,
            start[3] + (end[3] - start[3]) * ratio,
        )

    def _place(self) -> None:
        self.x_m, self.y_m, self.alt_m = self._point_at(self.distance_m)

    def _track_heading(self) -> float:
        back_x, back_y, _back_alt = self._point_at(self.distance_m - TRACK_BACK_M)
        ahead_x, ahead_y, _ahead_alt = self._point_at(self.distance_m + TRACK_AHEAD_M)
        dx = ahead_x - back_x
        dy = ahead_y - back_y
        if abs(dx) < 1e-6 and abs(dy) < 1e-6:
            return self.yaw
        return math.degrees(math.atan2(dx, -dy)) % 360.0

    def _track_roll(self) -> float:
        if self.path_length_m < PATH_EPS_M:
            return 0.0
        here = self._track_heading()
        saved = self.distance_m
        self.distance_m = (self.distance_m + TRACK_CURVATURE_M) % self.path_length_m
        ahead = self._track_heading()
        self.distance_m = saved
        delta = ((ahead - here + 540.0) % 360.0) - 180.0
        curvature = math.radians(delta) / TRACK_CURVATURE_M
        bank = math.degrees(math.atan2(self.plan.speed_mps ** 2 * curvature, STANDARD_GRAVITY_MPS2))
        return max(-BANK_LIMIT_DEG, min(BANK_LIMIT_DEG, bank))

    def _track_pitch(self) -> float:
        _x0, _y0, alt0 = self._point_at(self.distance_m)
        x1, y1, alt1 = self._point_at(self.distance_m + PITCH_LOOK_M)
        horiz = max(math.hypot(x1 - self.x_m, y1 - self.y_m), PATH_EPS_M)
        return math.degrees(math.atan2(alt1 - alt0, horiz))

    def step(self, dt: float) -> tuple[float, float, float, float]:
        if self.path_length_m >= PATH_EPS_M:
            self.distance_m = (self.distance_m + max(dt, 0.0) * self.plan.speed_mps) % self.path_length_m
        self._place()
        self.yaw = self._track_heading()
        target_roll = self._track_roll()
        if 1e-3 < dt < 0.25:
            self.roll += (target_roll - self.roll) * min(1.0, dt * 2.2)
        else:
            self.roll = target_roll
        self.pitch = self._track_pitch()
        return self.roll, self.pitch, self.yaw, self.alt_m
