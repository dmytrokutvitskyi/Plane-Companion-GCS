(function (root) {
  const CHASE_BACK_M = 200;
  const CHASE_UP_M = 128;
  const CHASE_PITCH_DEG = -40;
  const NOSE_M = 26;
  const TAIL_M = -22;

  function wrapAngle(deg) {
    return ((deg % 360) + 360) % 360;
  }

  function lerpAngle(a, b, t) {
    const delta = wrapAngle(b - a + 180) - 180;
    return wrapAngle(a + delta * t);
  }

  function chaseCamera(x, y, alt, yaw) {
    const yawRad = (yaw * Math.PI) / 180;
    return {
      x: x - Math.sin(yawRad) * CHASE_BACK_M,
      y: y + Math.cos(yawRad) * CHASE_BACK_M,
      alt: alt + CHASE_UP_M,
      yaw,
      pitch: CHASE_PITCH_DEG,
    };
  }

  function bodyToWorld(bx, by, bz, pose) {
    const roll = (-pose.roll * Math.PI) / 180;
    const pitch = (pose.pitch * Math.PI) / 180;
    const yaw = (pose.yaw * Math.PI) / 180;
    const x1 = bx * Math.cos(roll) - by * Math.sin(roll);
    const y1 = bx * Math.sin(roll) + by * Math.cos(roll);
    const y2 = y1 * Math.cos(pitch) + bz * Math.sin(pitch);
    const z2 = -y1 * Math.sin(pitch) + bz * Math.cos(pitch);
    const fx = Math.sin(yaw);
    const fy = -Math.cos(yaw);
    const rx = Math.cos(yaw);
    const ry = Math.sin(yaw);
    return {
      x: pose.x + x1 * rx + z2 * fx,
      y: pose.y + x1 * ry + z2 * fy,
      alt: pose.alt + y2,
    };
  }

  function cameraDepth(point, cam) {
    const dx = point.x - cam.x;
    const dy = point.y - cam.y;
    const dz = point.alt - cam.alt;
    const yaw = (cam.yaw * Math.PI) / 180;
    const fz = dx * Math.sin(yaw) - dy * Math.cos(yaw);
    const pitch = (cam.pitch * Math.PI) / 180;
    return dz * Math.sin(pitch) + fz * Math.cos(pitch);
  }

  function noseTailDepths(pose, cam) {
    const nose = bodyToWorld(0, 0, NOSE_M, pose);
    const tail = bodyToWorld(0, 0, TAIL_M, pose);
    return {
      nose: cameraDepth(nose, cam),
      tail: cameraDepth(tail, cam),
    };
  }

  function isRearView(pose, cam) {
    const depths = noseTailDepths(pose, cam || chaseCamera(pose.x, pose.y, pose.alt, pose.yaw));
    return depths.nose > depths.tail;
  }

  root.FlightView = {
    wrapAngle,
    lerpAngle,
    chaseCamera,
    bodyToWorld,
    cameraDepth,
    noseTailDepths,
    isRearView,
  };
})(typeof globalThis !== "undefined" ? globalThis : this);
