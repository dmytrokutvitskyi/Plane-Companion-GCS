(function (root) {
  const SPLINE_ALPHA = 0.5;
  const SPLINE_SAMPLES = 24;
  const PATH_EPS_M = 1e-3;
  const STANDARD_GRAVITY_MPS2 = 9.80665;
  const BANK_LIMIT_DEG = 45;
  const TRACK_BACK_M = 6;
  const TRACK_AHEAD_M = 10;
  const TRACK_CURVATURE_M = 14;
  const PITCH_LOOK_M = 8;

  function clamp(value, min, max) {
    return Math.min(max, Math.max(min, value));
  }

  function splineKnot(previous, start, end) {
    const distance = Math.hypot(end.x - start.x, end.y - start.y);
    return previous + Math.pow(Math.max(distance, PATH_EPS_M), SPLINE_ALPHA);
  }

  function lerpPoint(start, end, startT, endT, t) {
    const span = endT - startT;
    if (Math.abs(span) < 1e-9) {
      return { x: start.x, y: start.y, alt: start.alt };
    }
    const left = (endT - t) / span;
    const right = (t - startT) / span;
    return {
      x: start.x * left + end.x * right,
      y: start.y * left + end.y * right,
      alt: start.alt * left + end.alt * right,
    };
  }

  function splinePoint(p0, p1, p2, p3, u) {
    const t0 = 0;
    const t1 = splineKnot(t0, p0, p1);
    const t2 = splineKnot(t1, p1, p2);
    const t3 = splineKnot(t2, p2, p3);
    const t = t1 + (t2 - t1) * clamp(u, 0, 1);
    const a1 = lerpPoint(p0, p1, t0, t1, t);
    const a2 = lerpPoint(p1, p2, t1, t2, t);
    const a3 = lerpPoint(p2, p3, t2, t3, t);
    const b1 = lerpPoint(a1, a2, t0, t2, t);
    const b2 = lerpPoint(a2, a3, t1, t3, t);
    return lerpPoint(b1, b2, t1, t2, t);
  }

  function controlPoints(plan) {
    const points = [];
    plan.waypoints.forEach((waypoint) => {
      const point = {
        x: Number(waypoint.x_m),
        y: Number(waypoint.y_m),
        alt: Number(waypoint.alt_m),
      };
      if (points.length > 0) {
        const previous = points[points.length - 1];
        if (Math.hypot(point.x - previous.x, point.y - previous.y) < PATH_EPS_M) {
          points[points.length - 1] = point;
          return;
        }
      }
      points.push(point);
    });
    if (points.length >= 2) {
      const first = points[0];
      const last = points[points.length - 1];
      if (Math.hypot(first.x - last.x, first.y - last.y) < PATH_EPS_M) {
        points.pop();
      }
    }
    return points;
  }

  function buildPath(plan) {
    const points = controlPoints(plan);
    const samples = [];
    if (points.length < 2) {
      const first = plan.waypoints[0];
      return {
        samples: [{ distance: 0, x: Number(first.x_m), y: Number(first.y_m), alt: Number(first.alt_m) }],
        length: 0,
      };
    }
    let travelled = 0;
    let previous = null;
    const count = points.length;
    for (let index = 0; index < count; index += 1) {
      const p0 = points[(index - 1 + count) % count];
      const p1 = points[index];
      const p2 = points[(index + 1) % count];
      const p3 = points[(index + 2) % count];
      for (let sample = 0; sample < SPLINE_SAMPLES; sample += 1) {
        const point = splinePoint(p0, p1, p2, p3, sample / SPLINE_SAMPLES);
        if (previous) {
          travelled += Math.hypot(point.x - previous.x, point.y - previous.y);
        }
        samples.push({ distance: travelled, x: point.x, y: point.y, alt: point.alt });
        previous = point;
      }
    }
    if (previous) {
      const first = samples[0];
      travelled += Math.hypot(first.x - previous.x, first.y - previous.y);
      samples.push({ distance: travelled, x: first.x, y: first.y, alt: first.alt });
    }
    return { samples, length: travelled };
  }

  function wrapDistance(distance, length) {
    return ((distance % length) + length) % length;
  }

  function pointAt(flyer, distance) {
    if (!flyer.samples.length || flyer.pathLength < PATH_EPS_M) {
      return { x: flyer.x, y: flyer.y, alt: flyer.alt };
    }
    const target = wrapDistance(distance, flyer.pathLength);
    let low = 0;
    let high = flyer.samples.length - 1;
    while (low < high) {
      const mid = Math.floor((low + high) / 2);
      if (flyer.samples[mid].distance < target) {
        low = mid + 1;
      } else {
        high = mid;
      }
    }
    const index = Math.max(1, low);
    const start = flyer.samples[index - 1];
    const end = flyer.samples[index];
    const span = end.distance - start.distance;
    const ratio = span < PATH_EPS_M ? 0 : (target - start.distance) / span;
    return {
      x: start.x + (end.x - start.x) * ratio,
      y: start.y + (end.y - start.y) * ratio,
      alt: start.alt + (end.alt - start.alt) * ratio,
    };
  }

  function placeFlyer(flyer) {
    const point = pointAt(flyer, flyer.distance);
    flyer.x = point.x;
    flyer.y = point.y;
    flyer.alt = point.alt;
  }

  function headingDelta(current, previous) {
    return ((current - previous + 540) % 360) - 180;
  }

  function trackHeading(flyer) {
    const back = pointAt(flyer, flyer.distance - TRACK_BACK_M);
    const ahead = pointAt(flyer, flyer.distance + TRACK_AHEAD_M);
    const dx = ahead.x - back.x;
    const dy = ahead.y - back.y;
    if (Math.abs(dx) < 1e-6 && Math.abs(dy) < 1e-6) {
      return flyer.yaw || 0;
    }
    return ((Math.atan2(dx, -dy) * 180) / Math.PI + 360) % 360;
  }

  function trackRoll(flyer) {
    if (flyer.pathLength < PATH_EPS_M) {
      return 0;
    }
    const here = trackHeading(flyer);
    const saved = flyer.distance;
    flyer.distance = wrapDistance(flyer.distance + TRACK_CURVATURE_M, flyer.pathLength);
    const ahead = trackHeading(flyer);
    flyer.distance = saved;
    const delta = headingDelta(ahead, here);
    const curvature = ((delta * Math.PI) / 180) / TRACK_CURVATURE_M;
    const speed = Number(flyer.plan.speed_mps) || 0;
    const bank = (Math.atan2(speed * speed * curvature, STANDARD_GRAVITY_MPS2) * 180) / Math.PI;
    return clamp(bank, -BANK_LIMIT_DEG, BANK_LIMIT_DEG);
  }

  function trackPitch(flyer) {
    const here = pointAt(flyer, flyer.distance);
    const ahead = pointAt(flyer, flyer.distance + PITCH_LOOK_M);
    const horiz = Math.max(Math.hypot(ahead.x - flyer.x, ahead.y - flyer.y), PATH_EPS_M);
    return (Math.atan2(ahead.alt - here.alt, horiz) * 180) / Math.PI;
  }

  function makeFlyer(plan) {
    const path = buildPath(plan);
    const flyer = {
      plan,
      distance: 0,
      pathLength: path.length,
      samples: path.samples,
      x: Number(plan.waypoints[0].x_m),
      y: Number(plan.waypoints[0].y_m),
      alt: Number(plan.waypoints[0].alt_m),
      yaw: 0,
      roll: 0,
      pitch: 0,
    };
    placeFlyer(flyer);
    flyer.yaw = trackHeading(flyer);
    flyer.roll = trackRoll(flyer);
    flyer.pitch = trackPitch(flyer);
    return flyer;
  }

  function elapsed(plan, nowSec) {
    const started = Number(plan.started_unix);
    if (!Number.isFinite(started)) {
      return 0;
    }
    return Math.max(0, nowSec - started);
  }

  function poseAt(flyer, elapsedSec) {
    const speed = Math.max(Number(flyer.plan.speed_mps) || 0, 0);
    if (flyer.pathLength >= PATH_EPS_M) {
      flyer.distance = wrapDistance(Math.max(elapsedSec, 0) * speed, flyer.pathLength);
      if (flyer.pathLength - flyer.distance < 1e-6) {
        flyer.distance = 0;
      }
    } else {
      flyer.distance = 0;
    }
    placeFlyer(flyer);
    flyer.yaw = trackHeading(flyer);
    flyer.roll = trackRoll(flyer);
    flyer.pitch = trackPitch(flyer);
    return {
      x: flyer.x,
      y: flyer.y,
      alt: flyer.alt,
      yaw: flyer.yaw,
      roll: flyer.roll,
      pitch: flyer.pitch,
      distance: flyer.distance,
    };
  }

  root.AutopilotPath = {
    PATH_EPS_M,
    buildPath,
    wrapDistance,
    pointAt,
    makeFlyer,
    elapsed,
    poseAt,
  };
})(typeof globalThis !== "undefined" ? globalThis : this);
