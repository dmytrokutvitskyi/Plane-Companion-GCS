import json
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from plan import PlanFlyer, load_plan  # noqa: E402

PLAN_PATH = ROOT / "plans" / "straight-eight-circle.json"
BASE_SPEED_MPS = 18.0
SPEED_MPS = 23.4


def _heading_delta(current: float, previous: float) -> float:
    return ((current - previous + 540.0) % 360.0) - 180.0


def _track_heading(flyer: PlanFlyer) -> float:
    back_x, back_y, _back_alt = flyer._point_at(flyer.distance_m - 6.0)
    ahead_x, ahead_y, _ahead_alt = flyer._point_at(flyer.distance_m + 10.0)
    return math.degrees(math.atan2(ahead_x - back_x, -(ahead_y - back_y))) % 360.0


def test_straight_eight_circle_speed_is_thirty_percent_faster() -> None:
    plan = json.loads(PLAN_PATH.read_text(encoding="utf-8"))
    assert plan["speed_mps"] == SPEED_MPS
    assert abs(plan["speed_mps"] - BASE_SPEED_MPS * 1.3) < 1e-9


def test_heading_stays_continuous_across_three_laps() -> None:
    plan = load_plan(PLAN_PATH)
    flyer = PlanFlyer(plan)
    dt = 0.02
    previous = flyer.yaw
    max_step = 0.0
    elapsed = 0.0
    limit = 3.0 * flyer.path_length_m / plan.speed_mps
    while elapsed < limit:
        _roll, _pitch, yaw, _alt = flyer.step(dt)
        elapsed += dt
        step = abs(_heading_delta(yaw, previous))
        max_step = max(max_step, step)
        assert abs(_heading_delta(yaw, _track_heading(flyer))) < 1.0
        previous = yaw
    assert max_step < 2.0


def test_lap_seam_keeps_heading() -> None:
    plan = load_plan(PLAN_PATH)
    flyer = PlanFlyer(plan)
    lap_s = flyer.path_length_m / plan.speed_mps
    flyer.step(lap_s - 0.02)
    before = flyer.yaw
    flyer.step(0.04)
    assert abs(_heading_delta(flyer.yaw, before)) < 1.0


def test_route_legs_stay_longer_than_two_acceptance_radii() -> None:
    plan = json.loads(PLAN_PATH.read_text(encoding="utf-8"))
    points = plan["waypoints"]
    legs = []
    for index, point in enumerate(points):
        nxt = points[(index + 1) % len(points)]
        legs.append(math.hypot(nxt["x_m"] - point["x_m"], nxt["y_m"] - point["y_m"]))
    assert min(legs) >= 20.0
    assert plan["speed_mps"] == SPEED_MPS


def test_faster_flight_covers_thirty_percent_more_distance() -> None:
    plan = load_plan(PLAN_PATH)
    flyer = PlanFlyer(plan)
    flyer.step(10.0)
    assert abs(flyer.distance_m - SPEED_MPS * 10.0) < 1e-6
