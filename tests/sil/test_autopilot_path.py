import json
import math
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from plan import PlanFlyer, load_plan  # noqa: E402

PLAN_PATH = ROOT / "plans" / "straight-eight-circle.json"
PATH_JS = ROOT / "ui" / "autopilot_path.js"
VIEW_JS = ROOT / "ui" / "flight_view.js"


def _node(script: str) -> dict:
    result = subprocess.run(
        ["node", "-e", script],
        check=True,
        capture_output=True,
        text=True,
    )
    return json.loads(result.stdout)


def _python_pose(elapsed: float) -> dict:
    plan = load_plan(PLAN_PATH)
    flyer = PlanFlyer(plan)
    roll, pitch, yaw, alt = flyer.step(elapsed)
    return {
        "x": flyer.x_m,
        "y": flyer.y_m,
        "alt": alt,
        "yaw": yaw,
        "roll": roll,
        "pitch": pitch,
        "distance": flyer.distance_m,
        "lap": flyer.path_length_m / plan.speed_mps,
    }


def _js_pose(elapsed: float) -> dict:
    plan = json.loads(PLAN_PATH.read_text(encoding="utf-8"))
    return _node(
        f"""
        require({json.dumps(str(PATH_JS))});
        const plan = {json.dumps(plan)};
        const flyer = AutopilotPath.makeFlyer(plan);
        const pose = AutopilotPath.poseAt(flyer, {elapsed});
        process.stdout.write(JSON.stringify(pose));
        """
    )


def _assert_same_pose(elapsed: float) -> dict:
    expected = _python_pose(elapsed)
    actual = _js_pose(elapsed)
    assert abs(actual["x"] - expected["x"]) < 1e-6
    assert abs(actual["y"] - expected["y"]) < 1e-6
    assert abs(actual["alt"] - expected["alt"]) < 1e-6
    assert abs(actual["distance"] - expected["distance"]) < 1e-4
    yaw_err = ((actual["yaw"] - expected["yaw"] + 540.0) % 360.0) - 180.0
    assert abs(yaw_err) < 1e-4
    assert abs(actual["pitch"] - expected["pitch"]) < 1e-4
    assert abs(actual["roll"] - expected["roll"]) < 1e-4
    return actual


def test_autopilot_pose_matches_executor_on_laps_two_and_three() -> None:
    lap = _python_pose(0.0)["lap"]
    samples = [0.0, 18.0, 42.0, 70.0, 110.0, lap - 0.05]
    for lap_index in (0, 1, 2):
        for offset in samples:
            _assert_same_pose(lap_index * lap + offset)


def test_autopilot_pose_repeats_every_lap() -> None:
    lap = _python_pose(0.0)["lap"]
    first = _js_pose(33.0)
    second = _js_pose(33.0 + lap)
    third = _js_pose(33.0 + 2.0 * lap)
    for other in (second, third):
        assert abs(other["x"] - first["x"]) < 1e-6
        assert abs(other["y"] - first["y"]) < 1e-6
        assert abs(other["alt"] - first["alt"]) < 1e-6
        assert abs(((other["yaw"] - first["yaw"] + 540.0) % 360.0) - 180.0) < 1e-6
        assert abs(other["roll"] - first["roll"]) < 1e-6
        assert abs(other["pitch"] - first["pitch"]) < 1e-6


def test_autopilot_miniature_stays_rear_view_across_three_laps() -> None:
    lap = _python_pose(0.0)["lap"]
    plan = json.loads(PLAN_PATH.read_text(encoding="utf-8"))
    data = _node(
        f"""
        require({json.dumps(str(PATH_JS))});
        require({json.dumps(str(VIEW_JS))});
        const plan = {json.dumps(plan)};
        const flyer = AutopilotPath.makeFlyer(plan);
        let front = 0;
        let rear = 0;
        for (let elapsed = 0; elapsed < {3.0 * lap}; elapsed += 0.25) {{
          const pose = AutopilotPath.poseAt(flyer, elapsed);
          if (FlightView.isRearView(pose)) rear += 1;
          else front += 1;
        }}
        process.stdout.write(JSON.stringify({{ front, rear }}));
        """
    )
    assert data["front"] == 0
    assert data["rear"] > 0
    assert math.isfinite(lap)


def test_planned_route_stays_after_lap_closes() -> None:
    lap = _python_pose(0.0)["lap"]
    plan = json.loads(PLAN_PATH.read_text(encoding="utf-8"))
    data = _node(
        f"""
        require({json.dumps(str(PATH_JS))});
        const plan = {json.dumps(plan)};
        const flyer = AutopilotPath.makeFlyer(plan);
        const before = flyer.samples.map((point) => [point.x, point.y, point.alt]);
        AutopilotPath.poseAt(flyer, {lap} - 0.02);
        AutopilotPath.poseAt(flyer, {lap} + 0.02);
        AutopilotPath.poseAt(flyer, {lap} * 2 + 0.02);
        const after = flyer.samples.map((point) => [point.x, point.y, point.alt]);
        process.stdout.write(JSON.stringify({{
          same: JSON.stringify(before) === JSON.stringify(after),
          length: flyer.pathLength,
          samples: flyer.samples.length,
        }}));
        """
    )
    source = (ROOT / "ui" / "app.js").read_text(encoding="utf-8")
    assert data["same"] is True
    assert data["samples"] > 2
    assert data["length"] > 40
    assert "drawPath3d(trail, cam, view, \"#ff00ff\", 2)" in source
    assert "drawPath3d(planFlyer.samples" not in source
    assert "RouteTrail.record(routeTrail, pose, lapLength(), planFlyer.samples[0])" in source
    assert "planSignature(activePlan) !== planSignature(plan)" in source
