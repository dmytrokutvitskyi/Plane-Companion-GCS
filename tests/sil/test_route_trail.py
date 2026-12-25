import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TRAIL_JS = ROOT / "ui" / "route_trail.js"
PATH_JS = ROOT / "ui" / "autopilot_path.js"
PLAN_PATH = ROOT / "plans" / "straight-eight-circle.json"


def _node(script: str) -> dict:
    result = subprocess.run(
        ["node", "-e", script],
        check=True,
        capture_output=True,
        text=True,
    )
    return json.loads(result.stdout)


def test_route_trail_starts_empty_and_grows_behind_aircraft() -> None:
    plan = json.loads(PLAN_PATH.read_text(encoding="utf-8"))
    data = _node(
        f"""
        require({json.dumps(str(TRAIL_JS))});
        require({json.dumps(str(PATH_JS))});
        const plan = {json.dumps(plan)};
        const flyer = AutopilotPath.makeFlyer(plan);
        const trail = RouteTrail.create();
        const startCount = trail.points.length;
        const lapLength = flyer.pathLength;
        for (let elapsed = 0; elapsed <= 8; elapsed += 0.05) {{
          const pose = AutopilotPath.poseAt(flyer, elapsed);
          RouteTrail.record(trail, pose, lapLength, flyer.samples[0]);
        }}
        process.stdout.write(JSON.stringify({{
          startCount,
          grown: trail.points.length,
          frozen: trail.frozen,
          first: trail.points[0],
          last: trail.points[trail.points.length - 1],
        }}));
        """
    )
    assert data["startCount"] == 0
    assert data["grown"] > 2
    assert data["frozen"] is False
    assert data["last"]["x"] != data["first"]["x"] or data["last"]["y"] != data["first"]["y"]


def test_route_trail_stops_after_returning_to_start() -> None:
    plan = json.loads(PLAN_PATH.read_text(encoding="utf-8"))
    data = _node(
        f"""
        require({json.dumps(str(TRAIL_JS))});
        require({json.dumps(str(PATH_JS))});
        const plan = {json.dumps(plan)};
        const flyer = AutopilotPath.makeFlyer(plan);
        const trail = RouteTrail.create();
        const lap = flyer.pathLength / plan.speed_mps;
        const lapLength = flyer.pathLength;
        for (let elapsed = 0; elapsed <= lap + 0.05; elapsed += 0.05) {{
          const pose = AutopilotPath.poseAt(flyer, elapsed);
          RouteTrail.record(trail, pose, lapLength, flyer.samples[0]);
        }}
        const frozenCount = trail.points.length;
        const frozenCopy = JSON.stringify(trail.points);
        for (let elapsed = lap + 0.1; elapsed <= lap + 12; elapsed += 0.05) {{
          const pose = AutopilotPath.poseAt(flyer, elapsed);
          RouteTrail.record(trail, pose, lapLength, flyer.samples[0]);
        }}
        process.stdout.write(JSON.stringify({{
          frozen: trail.frozen,
          frozenCount,
          laterCount: trail.points.length,
          unchanged: frozenCopy === JSON.stringify(trail.points),
        }}));
        """
    )
    assert data["frozen"] is True
    assert data["frozenCount"] > 2
    assert data["laterCount"] == data["frozenCount"]
    assert data["unchanged"] is True
