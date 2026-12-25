(function (root) {
  function create() {
    return { points: [], frozen: false, lastDistance: 0 };
  }

  function reset(state) {
    state.points.length = 0;
    state.frozen = false;
    state.lastDistance = 0;
  }

  function moved(tip, pose) {
    return (
      !tip ||
      Math.hypot(tip.x - pose.x, tip.y - pose.y) > 0.4 ||
      Math.abs(tip.alt - pose.alt) > 0.2
    );
  }

  function record(state, pose, lapLength, startPoint) {
    if (!state.frozen) {
      const tip = state.points[state.points.length - 1];
      if (moved(tip, pose)) {
        state.points.push({ x: pose.x, y: pose.y, alt: pose.alt, vs: 0 });
      }
      if (state.lastDistance > lapLength * 0.8 && pose.distance < state.lastDistance) {
        state.points.push({
          x: startPoint.x,
          y: startPoint.y,
          alt: startPoint.alt,
          vs: 0,
        });
        state.frozen = true;
      }
    }
    state.lastDistance = pose.distance;
  }

  root.RouteTrail = {
    create,
    reset,
    record,
  };
})(typeof globalThis !== "undefined" ? globalThis : this);
