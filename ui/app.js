const PANEL_SCHEMA = "companion.panel.v1";
const FONT = '"B612"';

const adi = document.getElementById("adi");
const heading = document.getElementById("heading");
const rollScale = document.getElementById("rollScale");
const altScale = document.getElementById("altScale");
const autopilot = document.getElementById("autopilot");
const surfaces = {};
let adiCtx = adi.getContext("2d");
let headingCtx = heading.getContext("2d");
let rollCtx = rollScale.getContext("2d");
let altCtx = altScale.getContext("2d");
let apCtx = autopilot.getContext("2d");

const target = {
  roll: 0,
  pitch: 0,
  yaw: 0,
  altitude: 100,
};
const display = { ...target, x: 0, y: 0 };
const routeTrail = RouteTrail.create();
const trail = routeTrail.points;
let lastFrameMs = 0;
let lastText = {};
let lastSeq = null;
let lastTs = null;
let verticalSpeed = 0;
let vsNeedle = 0;
const altWindow = [];
let activePlan = null;
let planFlyer = null;
let prevState = "INIT";
let recovered = false;
let lastCrc = 0;
let lastDropped = 0;
let prevDropped = null;
let dropHoldUntil = 0;
let lastHz = 0;
let lastLink = "down";
let lastMqtt = false;
let planSyncBusy = false;

function clamp(value, min, max) {
  return Math.min(max, Math.max(min, value));
}

function lerp(a, b, t) {
  return a + (b - a) * t;
}

function lerpAngle(a, b, t) {
  return FlightView.lerpAngle(a, b, t);
}

function setText(id, value) {
  if (lastText[id] === value) {
    return;
  }
  lastText[id] = value;
  document.getElementById(id).textContent = value;
}

function sharpen(canvas) {
  const dpr = Math.max(1, window.devicePixelRatio || 1);
  const attrW = Number(canvas.getAttribute("width"));
  const attrH = Number(canvas.getAttribute("height"));
  const cssW = canvas.clientWidth > 8 ? canvas.clientWidth : attrW;
  const cssH = canvas.clientHeight > 8 ? canvas.clientHeight : attrH;
  const ctx = canvas.getContext("2d");
  canvas.width = Math.round(cssW * dpr);
  canvas.height = Math.round(cssH * dpr);
  canvas.style.width = cssW + "px";
  canvas.style.height = cssH + "px";
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.font = "12px " + FONT;
  surfaces[canvas.id] = { w: cssW, h: cssH };
  return ctx;
}

function sharpenAll() {
  adiCtx = sharpen(adi);
  headingCtx = sharpen(heading);
  rollCtx = sharpen(rollScale);
  altCtx = sharpen(altScale);
  apCtx = sharpen(autopilot);
}

function viewSize(canvas) {
  return surfaces[canvas.id] || { w: canvas.width, h: canvas.height };
}

function setScenario(id, on, alert) {
  const el = document.getElementById(id);
  const cls = "scenario" + (on ? (alert ? " alert" : " on") : "");
  if (el.className !== cls) {
    el.className = cls;
  }
}

function setChain(id, ok) {
  const el = document.getElementById(id);
  const cls = ok ? "ok" : "bad";
  if (el.className !== cls) {
    el.className = cls;
  }
}

function flightMode(roll, vs) {
  let turn = "WINGS LEVEL";
  if (Math.abs(roll) > INSTRUMENTS.turnRollDeg) {
    turn = roll > 0 ? "RIGHT TURN" : "LEFT TURN";
  }
  let vert = "LEVEL";
  if (vs > INSTRUMENTS.verticalSpeedLevelBandMps) {
    vert = "CLIMB";
  } else if (vs < -INSTRUMENTS.verticalSpeedLevelBandMps) {
    vert = "DESCENT";
  }
  return turn + " · " + vert;
}

function setPill(id, text, tone) {
  const el = document.getElementById(id);
  const cls = "pill " + tone;
  if (el.textContent !== text) {
    el.textContent = text;
  }
  if (el.className !== cls) {
    el.className = cls;
  }
}

function drawAirplane(ctx, x, y, scale, bank) {
  ctx.save();
  ctx.translate(x, y);
  ctx.rotate((bank * Math.PI) / 180);
  ctx.scale(scale, scale);
  ctx.fillStyle = "#ffd200";
  ctx.strokeStyle = "#000000";
  ctx.lineWidth = 1.6;
  ctx.beginPath();
  ctx.moveTo(0, -16);
  ctx.lineTo(7, 10);
  ctx.lineTo(0, 5);
  ctx.lineTo(-7, 10);
  ctx.closePath();
  ctx.fill();
  ctx.stroke();
  ctx.beginPath();
  ctx.moveTo(-42, 1);
  ctx.lineTo(42, 1);
  ctx.lineTo(34, 7);
  ctx.lineTo(-34, 7);
  ctx.closePath();
  ctx.fill();
  ctx.stroke();
  ctx.beginPath();
  ctx.moveTo(-11, 11);
  ctx.lineTo(11, 11);
  ctx.lineTo(7, 16);
  ctx.lineTo(-7, 16);
  ctx.closePath();
  ctx.fill();
  ctx.stroke();
  ctx.restore();
}

function drawAdi(roll, pitch) {
  const w = viewSize(adi).w;
  const h = viewSize(adi).h;
  const cx = w / 2;
  const cy = h / 2;
  adiCtx.clearRect(0, 0, w, h);
  adiCtx.save();
  adiCtx.beginPath();
  adiCtx.arc(cx, cy, 186, 0, Math.PI * 2);
  adiCtx.clip();
  adiCtx.translate(cx, cy);
  adiCtx.rotate((roll * Math.PI) / 180);
  adiCtx.translate(0, pitch * 4);
  adiCtx.fillStyle = "#2f78d6";
  adiCtx.fillRect(-420, -420, 840, 420);
  adiCtx.fillStyle = "#8a5a2b";
  adiCtx.fillRect(-420, 0, 840, 420);
  adiCtx.strokeStyle = "#ffffff";
  adiCtx.fillStyle = "#ffffff";
  adiCtx.lineWidth = 2;
  adiCtx.font = "12px " + FONT;
  adiCtx.textAlign = "center";
  adiCtx.beginPath();
  adiCtx.moveTo(-210, 0);
  adiCtx.lineTo(210, 0);
  adiCtx.stroke();
  for (let mark = -30; mark <= 30; mark += 5) {
    if (mark === 0) {
      continue;
    }
    const y = -mark * 4;
    const half = mark % 10 === 0 ? 42 : 22;
    adiCtx.beginPath();
    adiCtx.moveTo(-half, y);
    adiCtx.lineTo(half, y);
    adiCtx.stroke();
    if (mark % 10 === 0) {
      adiCtx.fillText(String(Math.abs(mark)), 0, y - 4);
    }
  }
  adiCtx.restore();

  adiCtx.strokeStyle = "#ffffff";
  adiCtx.lineWidth = 3;
  adiCtx.beginPath();
  adiCtx.arc(cx, cy, 186, 0, Math.PI * 2);
  adiCtx.stroke();

  adiCtx.save();
  adiCtx.translate(cx, cy);
  for (let mark = -60; mark <= 60; mark += 10) {
    const rad = ((mark - 90) * Math.PI) / 180;
    const inner = mark % 30 === 0 ? 168 : 174;
    adiCtx.strokeStyle = "#ffffff";
    adiCtx.beginPath();
    adiCtx.moveTo(Math.cos(rad) * inner, Math.sin(rad) * inner);
    adiCtx.lineTo(Math.cos(rad) * 186, Math.sin(rad) * 186);
    adiCtx.stroke();
  }
  adiCtx.rotate((roll * Math.PI) / 180);
  adiCtx.fillStyle = "#ffd200";
  adiCtx.beginPath();
  adiCtx.moveTo(0, -186);
  adiCtx.lineTo(-7, -172);
  adiCtx.lineTo(7, -172);
  adiCtx.closePath();
  adiCtx.fill();
  adiCtx.restore();

  drawAirplane(adiCtx, cx, cy, 1, 0);
}

function drawHeading(yaw) {
  const w = viewSize(heading).w;
  const h = viewSize(heading).h;
  headingCtx.clearRect(0, 0, w, h);
  headingCtx.fillStyle = "#000000";
  headingCtx.fillRect(0, 0, w, h);
  headingCtx.fillStyle = "#ffffff";
  headingCtx.font = "12px " + FONT;
  headingCtx.textAlign = "center";
  const pxPerDeg = 3.6;
  for (let deg = -50; deg <= 50; deg += 5) {
    const value = (Math.round(yaw) + deg + 360) % 360;
    const x = w / 2 + deg * pxPerDeg;
    headingCtx.fillRect(x, value % 10 === 0 ? 22 : 28, 1, value % 10 === 0 ? 16 : 10);
    if (value % 10 === 0) {
      headingCtx.fillText(String(value).padStart(3, "0"), x, 16);
    }
  }
  headingCtx.fillStyle = "#ffd200";
  headingCtx.beginPath();
  headingCtx.moveTo(w / 2, h - 4);
  headingCtx.lineTo(w / 2 - 7, h - 16);
  headingCtx.lineTo(w / 2 + 7, h - 16);
  headingCtx.closePath();
  headingCtx.fill();
}

function drawRollScale(roll) {
  const w = viewSize(rollScale).w;
  const h = viewSize(rollScale).h;
  rollCtx.clearRect(0, 0, w, h);
  rollCtx.fillStyle = "#000000";
  rollCtx.fillRect(0, 0, w, h);
  rollCtx.strokeStyle = "#ffffff";
  rollCtx.fillStyle = "#ffffff";
  rollCtx.font = "11px " + FONT;
  rollCtx.textAlign = "right";
  const rollLimit = INSTRUMENTS.rollScaleLimitDeg;
  for (let mark = -rollLimit; mark <= rollLimit; mark += 10) {
    const y = h / 2 - mark * 3.2;
    rollCtx.beginPath();
    rollCtx.moveTo(w - 14, y);
    rollCtx.lineTo(w - (mark % 20 === 0 ? 32 : 24), y);
    rollCtx.stroke();
    if (mark % 20 === 0) {
      rollCtx.fillText(String(mark), w - 36, y + 4);
    }
  }
  const y = h / 2 - clamp(roll, -rollLimit, rollLimit) * 3.2;
  rollCtx.fillStyle = "#ffd200";
  rollCtx.beginPath();
  rollCtx.moveTo(w - 6, y);
  rollCtx.lineTo(w - 16, y - 6);
  rollCtx.lineTo(w - 16, y + 6);
  rollCtx.closePath();
  rollCtx.fill();
}

function drawAltScale(altitude) {
  const w = viewSize(altScale).w;
  const h = viewSize(altScale).h;
  altCtx.clearRect(0, 0, w, h);
  altCtx.fillStyle = "#000000";
  altCtx.fillRect(0, 0, w, h);
  altCtx.strokeStyle = "#ffffff";
  altCtx.fillStyle = "#ffffff";
  altCtx.font = "11px " + FONT;
  altCtx.textAlign = "left";
  const center = altitude;
  for (let mark = -40; mark <= 40; mark += 5) {
    const value = Math.round(center + mark);
    const y = h / 2 - mark * 4;
    altCtx.beginPath();
    altCtx.moveTo(12, y);
    altCtx.lineTo(mark % 10 === 0 ? 30 : 22, y);
    altCtx.stroke();
    if (mark % 10 === 0) {
      altCtx.fillText(String(value), 34, y + 4);
    }
  }
  altCtx.fillStyle = "#ffd200";
  altCtx.beginPath();
  altCtx.moveTo(6, h / 2);
  altCtx.lineTo(16, h / 2 - 6);
  altCtx.lineTo(16, h / 2 + 6);
  altCtx.closePath();
  altCtx.fill();
}

function tapeMid(h) {
  return (78 + (h - 28)) / 2;
}

function drawVario(w, h, vs) {
  const top = 78;
  const bot = h - 28;
  const mid = tapeMid(h);
  const scale = INSTRUMENTS.verticalSpeedScaleMps;
  const pxPer = (bot - top) / (scale * 2);
  apCtx.strokeStyle = "#ffffff";
  apCtx.fillStyle = "#ffffff";
  apCtx.font = "10px " + FONT;
  apCtx.textAlign = "left";
  apCtx.beginPath();
  apCtx.moveTo(28, top);
  apCtx.lineTo(28, bot);
  apCtx.stroke();
  for (let mark = -scale; mark <= scale; mark += 1) {
    const y = mid - mark * pxPer;
    apCtx.beginPath();
    apCtx.moveTo(28, y);
    apCtx.lineTo(mark === 0 || Math.abs(mark) === scale ? 18 : 22, y);
    apCtx.stroke();
    if (mark === scale) {
      apCtx.fillText("+" + String(mark), 34, y + 4);
    } else if (mark === -scale) {
      apCtx.fillText(String(mark), 34, y + 4);
    } else if (mark === 0) {
      apCtx.fillText("0", 34, y + 4);
    }
  }
  const y = clamp(mid - (vs / scale) * ((bot - top) / 2), top, bot);
  apCtx.fillStyle = "#ffd200";
  apCtx.beginPath();
  apCtx.moveTo(18, y);
  apCtx.lineTo(28, y - 6);
  apCtx.lineTo(28, y + 6);
  apCtx.closePath();
  apCtx.fill();
}

function drawAltTape(w, h, altitude) {
  const top = 78;
  const bot = h - 28;
  const mid = tapeMid(h);
  const pxPerM = 4;
  apCtx.strokeStyle = "#ffffff";
  apCtx.fillStyle = "#ffffff";
  apCtx.font = "10px " + FONT;
  apCtx.textAlign = "right";
  apCtx.beginPath();
  apCtx.moveTo(w - 28, top);
  apCtx.lineTo(w - 28, bot);
  apCtx.stroke();
  for (let mark = -40; mark <= 40; mark += 5) {
    const value = Math.round(altitude + mark);
    const y = mid - mark * pxPerM;
    if (y < top || y > bot) {
      continue;
    }
    apCtx.beginPath();
    apCtx.moveTo(w - 28, y);
    apCtx.lineTo(w - 28 - (mark % 10 === 0 ? 10 : 6), y);
    apCtx.stroke();
    if (mark % 10 === 0) {
      apCtx.fillText(String(value), w - 34, y + 4);
    }
  }
  apCtx.fillStyle = "#ffd200";
  apCtx.beginPath();
  apCtx.moveTo(w - 18, mid);
  apCtx.lineTo(w - 28, mid - 6);
  apCtx.lineTo(w - 28, mid + 6);
  apCtx.closePath();
  apCtx.fill();
}

function projectWorld(x, y, alt, cam, view) {
  const dx = x - cam.x;
  const dy = y - cam.y;
  const dz = alt - cam.alt;
  const yaw = (cam.yaw * Math.PI) / 180;
  const cy = Math.cos(yaw);
  const sy = Math.sin(yaw);
  const rx = dx * cy + dy * sy;
  const fz = dx * sy - dy * cy;
  const pitch = (cam.pitch * Math.PI) / 180;
  const cp = Math.cos(pitch);
  const sp = Math.sin(pitch);
  const py = dz * cp - fz * sp;
  const pz = dz * sp + fz * cp;
  if (pz < 2) {
    return null;
  }
  const focal = 255;
  return {
    x: view.cx + (rx * focal) / pz,
    y: view.cy - (py * focal) / pz,
  };
}

function bodyToWorld(bx, by, bz, pose) {
  return FlightView.bodyToWorld(bx, by, bz, pose);
}

function drawPoly3d(points, pose, cam, view, fill, stroke) {
  const projected = [];
  for (const point of points) {
    const world = bodyToWorld(point[0], point[1], point[2], pose);
    const screen = projectWorld(world.x, world.y, world.alt, cam, view);
    if (!screen) {
      return;
    }
    projected.push(screen);
  }
  apCtx.beginPath();
  projected.forEach((point, index) => {
    if (index === 0) {
      apCtx.moveTo(point.x, point.y);
    } else {
      apCtx.lineTo(point.x, point.y);
    }
  });
  apCtx.closePath();
  apCtx.fillStyle = fill;
  apCtx.fill();
  apCtx.strokeStyle = stroke;
  apCtx.lineWidth = 1.2;
  apCtx.stroke();
}

function drawPath3d(points, cam, view, color, width, dash) {
  apCtx.strokeStyle = color;
  apCtx.lineWidth = width;
  apCtx.setLineDash(dash || []);
  apCtx.lineJoin = "round";
  apCtx.lineCap = "round";
  apCtx.beginPath();
  let started = false;
  for (const point of points) {
    const screen = projectWorld(point.x, point.y, point.alt, cam, view);
    if (!screen) {
      started = false;
      continue;
    }
    if (!started) {
      apCtx.moveTo(screen.x, screen.y);
      started = true;
    } else {
      apCtx.lineTo(screen.x, screen.y);
    }
  }
  apCtx.stroke();
  apCtx.setLineDash([]);
}

function drawAircraft3d(pose, cam, view) {
  const s = 1.7;
  drawPoly3d(
    [
      [0, 0.8 * s, 14 * s],
      [2.0 * s, 0.3 * s, -10 * s],
      [0, 1.1 * s, -12 * s],
      [-2.0 * s, 0.3 * s, -10 * s],
    ],
    pose,
    cam,
    view,
    "#ffd200",
    "#0b1016"
  );
  drawPoly3d(
    [
      [-20 * s, 0, 2.2 * s],
      [20 * s, 0, 2.2 * s],
      [17 * s, 0, -2.8 * s],
      [-17 * s, 0, -2.8 * s],
    ],
    pose,
    cam,
    view,
    "#ffd200",
    "#0b1016"
  );
  drawPoly3d(
    [
      [-6.2 * s, 0.3 * s, -10.4 * s],
      [6.2 * s, 0.3 * s, -10.4 * s],
      [4.8 * s, 0.3 * s, -12.6 * s],
      [-4.8 * s, 0.3 * s, -12.6 * s],
    ],
    pose,
    cam,
    view,
    "#ffd200",
    "#0b1016"
  );
  drawPoly3d(
    [
      [0, 0.4 * s, -9.2 * s],
      [0, 4.6 * s, -11.4 * s],
      [0, 0.4 * s, -12.4 * s],
    ],
    pose,
    cam,
    view,
    "#ffffff",
    "#0b1016"
  );
}

function drawAutopilot(pose, altitude) {
  const w = viewSize(autopilot).w;
  const h = viewSize(autopilot).h;
  const mid = tapeMid(h);
  const view = { cx: w / 2, cy: mid };
  const here = { x: pose.x, y: pose.y, alt: pose.alt };
  const cam = FlightView.chaseCamera(here.x, here.y, pose.alt, pose.yaw);
  const placed = projectWorld(here.x, here.y, pose.alt, cam, view);
  if (placed) {
    view.cx += w / 2 - placed.x;
    view.cy += mid - placed.y;
  }
  apCtx.clearRect(0, 0, w, h);
  apCtx.fillStyle = "#000000";
  apCtx.fillRect(0, 0, w, h);
  apCtx.save();
  apCtx.beginPath();
  apCtx.rect(48, 70, w - 96, h - 92);
  apCtx.clip();

  apCtx.strokeStyle = "#3a3a3a";
  apCtx.lineWidth = 1;
  const ground = Math.min(pose.alt, 100) - 8;
  for (let gx = here.x - 320; gx <= here.x + 320; gx += 40) {
    drawPath3d(
      [
        { x: gx, y: here.y - 320, alt: ground },
        { x: gx, y: here.y + 320, alt: ground },
      ],
      cam,
      view,
      "#3a3a3a",
      1
    );
  }
  for (let gy = here.y - 320; gy <= here.y + 320; gy += 40) {
    drawPath3d(
      [
        { x: here.x - 320, y: gy, alt: ground },
        { x: here.x + 320, y: gy, alt: ground },
      ],
      cam,
      view,
      "#3a3a3a",
      1
    );
  }

  if (trail.length > 1) {
    drawPath3d(trail, cam, view, "#ff00ff", 2);
  }

  drawPath3d(
    [
      { x: here.x, y: here.y, alt: ground },
      { x: here.x, y: here.y, alt: pose.alt },
    ],
    cam,
    view,
    "#6e6e6e",
    1
  );

  drawAircraft3d({ x: here.x, y: here.y, alt: pose.alt, roll: pose.roll, pitch: pose.pitch, yaw: pose.yaw }, cam, view);
  apCtx.restore();

  drawAltTape(w, h, altitude);
  drawVario(w, h, vsNeedle);

  apCtx.fillStyle = "#ffffff";
  apCtx.font = "12px " + FONT;
  apCtx.textAlign = "left";
  apCtx.fillText("HDG " + pose.yaw.toFixed(INSTRUMENTS.headingDecimals).padStart(3, "0"), 56, 24);
  apCtx.fillText("ALT " + altitude.toFixed(INSTRUMENTS.altitudeDecimals) + " m", 56, 42);
  apCtx.fillText("VS " + vsNeedle.toFixed(INSTRUMENTS.verticalSpeedDecimals) + " m/s", 56, 60);
}

const PATH_EPS_M = AutopilotPath.PATH_EPS_M;

function buildPath(plan) {
  return AutopilotPath.buildPath(plan);
}

function pointAt(flyer, distance) {
  return AutopilotPath.pointAt(flyer, distance);
}

function makeFlyer(plan) {
  return AutopilotPath.makeFlyer(plan);
}

function poseAtElapsed(elapsedSec) {
  return AutopilotPath.poseAt(planFlyer, elapsedSec);
}

function lapLength() {
  if (planFlyer && planFlyer.pathLength >= PATH_EPS_M) {
    return Math.max(planFlyer.pathLength, 40);
  }
  if (!activePlan || !activePlan.waypoints || activePlan.waypoints.length < 2) {
    return 900;
  }
  return Math.max(buildPath(activePlan).length, 40);
}

function trimTrail() {
  if (routeTrail.frozen) {
    return;
  }
  const limit = lapLength();
  let distance = 0;
  let cut = 0;
  for (let i = trail.length - 1; i > 0; i -= 1) {
    distance += Math.hypot(trail[i].x - trail[i - 1].x, trail[i].y - trail[i - 1].y);
    if (distance > limit) {
      cut = i;
      break;
    }
  }
  if (cut > 0) {
    trail.splice(0, cut);
  }
}

function rebuildTrail(elapsed) {
  const ghost = makeFlyer(activePlan);
  const speed = Math.max(Number(activePlan.speed_mps) || 20, 0.5);
  const lapTime = lapLength() / speed;
  const flown = Math.max(elapsed, 0);
  const kept = flown >= lapTime ? lapTime : flown;
  const dt = 0.05;
  RouteTrail.reset(routeTrail);
  for (let t = 0; t <= kept + 1e-9; t += dt) {
    const pose = AutopilotPath.poseAt(ghost, Math.min(t, kept));
    RouteTrail.record(routeTrail, pose, lapLength(), ghost.samples[0]);
  }
}

function syncAutopilot(nowSec) {
  if (!planFlyer || !activePlan) {
    return null;
  }
  const pose = poseAtElapsed(AutopilotPath.elapsed(activePlan, nowSec));
  display.x = pose.x;
  display.y = pose.y;
  RouteTrail.record(routeTrail, pose, lapLength(), planFlyer.samples[0]);
  return pose;
}

function recordSample(sample) {
  const seq = Number(sample.seq || 0);
  if (seq === lastSeq) {
    return;
  }
  const yaw = Number(sample.yaw || 0);
  const alt = Number(sample.altitude || 0);
  const ts = Number(sample.ts_ms || 0);
  let dt = 0.02;
  if (lastTs !== null && ts > lastTs) {
    dt = (ts - lastTs) / 1000;
  }
  altWindow.push({ ts, alt });
  while (altWindow.length > 2 && ts - altWindow[0].ts > INSTRUMENTS.verticalSpeedWindowMs) {
    altWindow.shift();
  }
  if (altWindow.length > 2) {
    const latestStep = altWindow[altWindow.length - 1].alt - altWindow[altWindow.length - 2].alt;
    if (Math.abs(latestStep) > INSTRUMENTS.altitudeStepM) {
      for (let i = altWindow.length - 2; i > 0; i--) {
        const step = altWindow[i].alt - altWindow[i - 1].alt;
        if (Math.abs(step) > INSTRUMENTS.altitudeStepM && step * latestStep < 0) {
          altWindow.splice(0, i);
          break;
        }
      }
    }
  }
  if (altWindow.length > 1) {
    const first = altWindow[0];
    const span = (ts - first.ts) / 1000;
    if (span >= INSTRUMENTS.verticalSpeedMinSpanS) {
      verticalSpeed = (alt - first.alt) / span;
    }
  }
  if (!(activePlan && planFlyer)) {
    const last = trail[trail.length - 1] || { x: 0, y: 0 };
    const rad = ((yaw - 90) * Math.PI) / 180;
    const step = clamp(dt, 0.01, 0.2) * 40;
    trail.push({
      x: last.x + Math.cos(rad) * step,
      y: last.y + Math.sin(rad) * step,
      alt,
      vs: verticalSpeed,
    });
  }
  trimTrail();
  lastSeq = seq;
  lastTs = ts;
}

function isPanel(msg) {
  return msg && msg.schema === PANEL_SCHEMA && msg.telemetry && msg.status;
}

function apply(msg) {
  if (!isPanel(msg)) {
    return;
  }
  const t = msg.telemetry;
  const s = msg.status;
  const state = t.state || s.state || "INIT";
  setPill("state", state, state === "FAILSAFE" ? "bad" : state === "ARMED" ? "ok" : "warn");
  setPill("link", msg.link === "up" ? "LINK UP" : "LINK DOWN", msg.link === "up" ? "ok" : "bad");
  setPill("mqtt", s.mqtt_connected ? "MQTT UP" : "MQTT DOWN", s.mqtt_connected ? "ok" : "bad");
  setText("slot", t.active_slot || s.active_slot || "A");
  setText("roll", Number(t.roll || 0).toFixed(INSTRUMENTS.angleDecimals) + "°");
  setText("pitch", Number(t.pitch || 0).toFixed(INSTRUMENTS.angleDecimals) + "°");
  setText("yaw", Number(t.yaw || 0).toFixed(INSTRUMENTS.angleDecimals) + "°");
  setText("alt", Number(t.altitude || 0).toFixed(INSTRUMENTS.altitudeDecimals) + " m");
  setText("hz", Number(t.hz || 0).toFixed(INSTRUMENTS.rateDecimals) + " Hz");
  setText("seq", String(t.seq || 0));
  setText("crc", String(t.crc_errors || 0));
  setText("dropped", String(t.dropped_frames || 0));
  setText("uptime", String(t.uptime_s || s.uptime_s || 0) + " s");
  setText("baro", t.baro_ok ? Number(t.pressure_pa || 0).toFixed(0) + " Pa" : "NACK");
  setText("spi", t.spi_ok ? "0x" + Number(t.spi_whoami || 0).toString(16).toUpperCase() : "DOWN");
  recordSample(t);
  setText("vs", "VS " + verticalSpeed.toFixed(INSTRUMENTS.verticalSpeedDecimals) + " m/s RO");
  lastCrc = Number(t.crc_errors || s.crc_errors || 0);
  lastDropped = Number(t.dropped_frames || s.dropped_frames || 0);
  if (prevDropped !== null && lastDropped > prevDropped) {
    dropHoldUntil = performance.now() + 2000;
  }
  prevDropped = lastDropped;
  lastHz = Number(t.hz || s.hz || 0);
  lastLink = msg.link === "up" ? "up" : "down";
  lastMqtt = Boolean(s.mqtt_connected);
  if (prevState === "FAILSAFE" && state === "ARMED") {
    recovered = true;
  }
  if (state === "FAILSAFE") {
    recovered = false;
  }
  prevState = state;
  setText("chainImu", "IMU " + lastHz.toFixed(0) + " Hz");
  setText("chainCrc", lastCrc === 0 ? "OK" : "ERR " + lastCrc);
  setText("chainState", state);
  setChain("chainImu", lastHz >= INSTRUMENTS.imuLinkOkHz);
  setChain("chainCrc", lastCrc === 0);
  setChain("chainState", state === "ARMED");
  setChain("chainMqtt", lastMqtt);
  setChain("chainGcs", lastLink === "up");
  const dropout =
    performance.now() < dropHoldUntil ||
    (lastLink === "up" && lastHz > 0 && lastHz < INSTRUMENTS.imuDropoutHz);
  const healthy =
    state === "ARMED" &&
    lastCrc === 0 &&
    !dropout &&
    lastHz >= INSTRUMENTS.imuLinkOkHz &&
    lastLink === "up";
  setScenario("scNormal", healthy, false);
  setScenario("scCrc", lastCrc > 0, true);
  setScenario("scDrop", dropout, true);
  setScenario("scFail", state === "FAILSAFE", true);
  setScenario("scBack", recovered && state === "ARMED", false);
  target.roll = Number(t.roll || 0);
  target.pitch = Number(t.pitch || 0);
  target.yaw = Number(t.yaw || 0);
  target.altitude = Number(t.altitude || 0);
}

function frame(now) {
  if (!surfaces.adi || adi.clientWidth !== surfaces.adi.w) {
    sharpenAll();
  }
  const dt = lastFrameMs ? Math.min(0.05, (now - lastFrameMs) / 1000) : 0.016;
  lastFrameMs = now || 0;
  const follow = 1 - Math.exp(-dt / 0.12);
  display.roll = lerp(display.roll, target.roll, follow);
  display.pitch = lerp(display.pitch, target.pitch, follow);
  display.yaw = lerpAngle(display.yaw, target.yaw, follow);
  display.altitude = lerp(display.altitude, target.altitude, follow);
  const autoPose = syncAutopilot(Date.now() / 1000);
  if (vsNeedle * verticalSpeed < 0) {
    vsNeedle = verticalSpeed;
  } else {
    const needleFollow = 1 - Math.exp(-dt / INSTRUMENTS.verticalSpeedNeedleTauS);
    vsNeedle = lerp(vsNeedle, verticalSpeed, needleFollow);
  }
  setText("vs", "VS " + vsNeedle.toFixed(INSTRUMENTS.verticalSpeedDecimals) + " m/s RO");
  setText("mode", flightMode(display.roll, vsNeedle));
  drawAdi(display.roll, display.pitch);
  drawHeading(display.yaw);
  drawRollScale(display.roll);
  drawAltScale(display.altitude);
  drawAutopilot(
    autoPose || {
      x: display.x,
      y: display.y,
      alt: display.altitude,
      roll: display.roll,
      pitch: display.pitch,
      yaw: display.yaw,
    },
    display.altitude
  );
  requestAnimationFrame(frame);
}

function planSignature(plan) {
  return JSON.stringify({
    name: plan.name,
    speed_mps: plan.speed_mps,
    waypoints: plan.waypoints,
    started_unix: plan.started_unix,
  });
}

function applyPlan(plan) {
  if (!plan || !Array.isArray(plan.waypoints) || plan.waypoints.length < 2) {
    return;
  }
  if (activePlan && planSignature(activePlan) === planSignature(plan)) {
    return;
  }
  activePlan = plan;
  planFlyer = makeFlyer(plan);
  altWindow.length = 0;
  verticalSpeed = 0;
  vsNeedle = 0;
  lastTs = null;
  display.roll = 0;
  display.pitch = 0;
  target.roll = 0;
  target.pitch = 0;
  display.altitude = Number(plan.waypoints[0].alt_m) || display.altitude;
  target.altitude = display.altitude;
  const nowSec = Date.now() / 1000;
  const elapsed = AutopilotPath.elapsed(plan, nowSec);
  const pose = syncAutopilot(nowSec);
  rebuildTrail(elapsed);
  if (pose) {
    display.x = pose.x;
    display.y = pose.y;
  }
  setText("planName", plan.name || "plan");
}

async function syncPlan() {
  if (planSyncBusy) {
    return;
  }
  planSyncBusy = true;
  try {
    const response = await fetch("/plan");
    if (!response.ok) {
      return;
    }
    const plan = await response.json();
    if (!activePlan || planSignature(activePlan) !== planSignature(plan)) {
      applyPlan(plan);
    }
  } catch (err) {
    return;
  } finally {
    planSyncBusy = false;
  }
}

async function restartPlan() {
  planSyncBusy = true;
  try {
    const current = await fetch("/plan");
    if (!current.ok) {
      setText("planName", "Plan unavailable");
      return;
    }
    const plan = await current.json();
    const response = await fetch("/plan", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        name: plan.name,
        speed_mps: plan.speed_mps,
        waypoints: plan.waypoints,
      }),
    });
    if (!response.ok) {
      setText("planName", "Plan rejected");
      return;
    }
    applyPlan(await response.json());
  } catch (err) {
    setText("planName", "Plan unavailable");
  } finally {
    planSyncBusy = false;
  }
}

async function uploadPlan(file) {
  planSyncBusy = true;
  try {
    const body = await file.arrayBuffer();
    const response = await fetch("/plan", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body,
    });
    if (!response.ok) {
      setText("planName", "Plan rejected");
      return;
    }
    applyPlan(await response.json());
  } catch (err) {
    setText("planName", "Plan unavailable");
  } finally {
    planSyncBusy = false;
  }
}

function connect() {
  const url = (location.protocol === "https:" ? "wss://" : "ws://") + location.host + "/ws";
  const ws = new WebSocket(url);
  ws.onmessage = (ev) => {
    try {
      apply(JSON.parse(ev.data));
    } catch (err) {
      setPill("link", "LINK DOWN", "bad");
    }
  };
  ws.onclose = () => {
    setPill("link", "LINK DOWN", "bad");
    setTimeout(connect, 1000);
  };
}

Promise.all([
  document.fonts.load('10px "B612"'),
  document.fonts.load('11px "B612"'),
  document.fonts.load('12px "B612"'),
  document.fonts.load('14px "B612"'),
  document.fonts.load('20px "B612"'),
  document.fonts.load('700 12px "B612"'),
  document.fonts.load('700 18px "B612"'),
  document.fonts.load('700 20px "B612"'),
]).finally(() => {
  sharpenAll();
  requestAnimationFrame(frame);
  connect();
  restartPlan();
  setInterval(syncPlan, 500);
  document.getElementById("planRestart").addEventListener("click", () => {
    restartPlan();
  });
  document.getElementById("planFile").addEventListener("change", (ev) => {
    const file = ev.target.files && ev.target.files[0];
    if (file) {
      uploadPlan(file);
      ev.target.value = "";
    }
  });
});

window.addEventListener("resize", sharpenAll);
