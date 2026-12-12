// Real-time 3D hero: an articulated bullet train running along a free-form,
// elevated figure-eight viaduct (with hills, banked curves and an overpass).
// Scroll drives the journey + camera flight; the cursor orbits the camera.
// Includes both a hardware Three.js WebGL renderer and a matching shaded 3D
// polygon software renderer when browser WebGL / hardware acceleration is off.
import * as THREE from './three.module.min.js';

let canvas = document.getElementById('train3dCanvas');
const hero = document.getElementById('top');
const heroText = document.getElementById('heroText');
const reducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
const forceSoftware = new URLSearchParams(window.location.search).get('software') === '1';

const BURGUNDY = '#5b1a2c';
const RAIL_TOP = 0.44;
const CAR_W = 1.62;
const CAR_BOT = 0.95;
const CAR_TOP = 4.55;

let cleanupCurrent = null;
let recoveryTimer = null;

function replaceWithFreshCanvas() {
  if (!canvas || !canvas.parentNode) return canvas;
  const fresh = canvas.cloneNode(false);
  canvas.parentNode.replaceChild(fresh, canvas);
  canvas = fresh;
  return fresh;
}

function probeWebGL() {
  if (forceSoftware || !window.WebGLRenderingContext) return false;
  try {
    const probe = document.createElement('canvas');
    const gl = probe.getContext('webgl2') || probe.getContext('webgl') || probe.getContext('experimental-webgl');
    if (!gl || (typeof gl.isContextLost === 'function' && gl.isContextLost())) return false;
    const lose = gl.getExtension('WEBGL_lose_context');
    if (lose) lose.loseContext();
    return true;
  } catch {
    return false;
  }
}

function activateSoftware3D() {
  const activeCanvas = replaceWithFreshCanvas();
  cleanupCurrent = startSoftware3DScene(activeCanvas);
  document.documentElement.classList.remove('no-webgl');
  document.documentElement.classList.add('has-webgl');
}

function bootHero3D(attempt = 0) {
  if (!canvas || !hero) return;
  if (recoveryTimer) {
    clearTimeout(recoveryTimer);
    recoveryTimer = null;
  }
  if (cleanupCurrent) {
    cleanupCurrent();
    cleanupCurrent = null;
  }

  if (attempt === 0 && !probeWebGL()) {
    activateSoftware3D();
    return;
  }

  if (attempt > 0) {
    replaceWithFreshCanvas();
  }

  let renderer = null;
  try {
    renderer = new THREE.WebGLRenderer({ canvas, antialias: true, alpha: true });
  } catch {
    try {
      replaceWithFreshCanvas();
      renderer = new THREE.WebGLRenderer({ canvas, antialias: false, alpha: true });
    } catch {
      renderer = null;
    }
  }

  try {
    const gl = renderer && renderer.getContext();
    if (!renderer || !gl || gl.isContextLost()) {
      if (renderer) renderer.dispose();
      throw new Error('WebGL context unavailable');
    }

    const activeCanvas = canvas;
    cleanupCurrent = start(renderer, activeCanvas);
    document.documentElement.classList.remove('no-webgl');
    document.documentElement.classList.add('has-webgl');

    const scheduleRebuild = (delay) => {
      if (recoveryTimer) clearTimeout(recoveryTimer);
      recoveryTimer = setTimeout(() => {
        recoveryTimer = null;
        bootHero3D(1);
      }, delay);
    };

    activeCanvas.addEventListener('webglcontextlost', (e) => {
      e.preventDefault();
      if (cleanupCurrent) {
        cleanupCurrent();
        cleanupCurrent = null;
      }
      scheduleRebuild(220);
    }, { once: true });

    activeCanvas.addEventListener('webglcontextrestored', () => {
      scheduleRebuild(40);
    }, { once: true });
  } catch (err) {
    const delays = [100, 260];
    if (attempt < delays.length) {
      recoveryTimer = setTimeout(() => {
        recoveryTimer = null;
        bootHero3D(attempt + 1);
      }, delays[attempt]);
    } else {
      try {
        activateSoftware3D();
      } catch (fallbackErr) {
        console.error(err, fallbackErr);
        document.documentElement.classList.add('no-webgl');
      }
    }
  }
}

const disposeOnUnload = () => {
  if (recoveryTimer) {
    clearTimeout(recoveryTimer);
    recoveryTimer = null;
  }
  if (cleanupCurrent) {
    cleanupCurrent();
    cleanupCurrent = null;
  }
};
window.addEventListener('pagehide', disposeOnUnload);
window.addEventListener('beforeunload', disposeOnUnload);

bootHero3D(0);

// ---------------------------------------------------------------------------
// Shared Track Geometry Data & Train Kinematics (used by WebGL and Software 3D)
function pathPoint(t) {
  const A = 240;
  const B = 270;
  return new THREE.Vector3(
    A * Math.cos(t),
    13 + 8.5 * Math.sin(t) + 2.5 * Math.sin(3 * t),
    B * Math.sin(t) * Math.cos(t)
  );
}

function createTrackData() {
  const pts = [];
  const SAMPLES = 640;
  for (let i = 0; i < SAMPLES; i++) pts.push(pathPoint((i / SAMPLES) * Math.PI * 2));
  const curve = new THREE.CatmullRomCurve3(pts, true, 'centripetal');
  curve.arcLengthDivisions = 5000;
  const length = curve.getLength();

  const N = Math.ceil(length);
  const ds = length / N;
  const P = [], T = [], U = [], S = [];
  const worldUp = new THREE.Vector3(0, 1, 0);
  const du = 1 / N;
  for (let i = 0; i < N; i++) {
    const u = i / N;
    const p = curve.getPointAt(u);
    const t = curve.getTangentAt(u);
    const ta = curve.getTangentAt((u - du + 1) % 1);
    const tb = curve.getTangentAt((u + du) % 1);
    const kappa = tb.clone().sub(ta).divideScalar(2 * ds);
    const up = worldUp.clone().addScaledVector(kappa, 38).normalize();
    const side = new THREE.Vector3().crossVectors(t, up).normalize();
    up.crossVectors(side, t).normalize();
    P.push(p); T.push(t); U.push(up); S.push(side);
  }

  const sample = (s, out) => {
    let x = (s / ds) % N;
    if (x < 0) x += N;
    const i0 = Math.floor(x);
    const i1 = (i0 + 1) % N;
    const f = x - i0;
    out.p.copy(P[i0]).lerp(P[i1], f);
    out.t.copy(T[i0]).lerp(T[i1], f).normalize();
    out.up.copy(U[i0]).lerp(U[i1], f).normalize();
    return out;
  };

  const portalStep = 105;
  const portalCount = Math.floor(length / portalStep);
  const portals = [];
  const fr = { p: new THREE.Vector3(), t: new THREE.Vector3(), up: new THREE.Vector3() };
  for (let i = 0; i < portalCount; i++) {
    sample(i * portalStep + 18, fr);
    const side = new THREE.Vector3().crossVectors(fr.t, fr.up).normalize();
    portals.push({
      p: fr.p.clone(),
      t: fr.t.clone(),
      up: fr.up.clone(),
      side
    });
  }

  const pierSpots = [];
  for (let i = 0; i < N; i += 18) {
    const p = P[i];
    const soffit = p.clone().addScaledVector(U[i], -1.72);
    if (soffit.y < 2.2) continue;
    let blocked = false;
    for (let j = 0; j < N; j += 2) {
      const q = P[j];
      if (q.y < p.y - 4 && Math.hypot(q.x - soffit.x, q.z - soffit.z) < 8.5) { blocked = true; break; }
    }
    if (!blocked) pierSpots.push({ soffit, t: T[i] });
  }

  return { curve, length, N, ds, P, T, U, S, sample, portals, pierSpots };
}

function attachHeroInteractions() {
  const motion = {
    scroll: 0, scrollCur: 0,
    cx: 0, cxCur: 0,
    cy: 0, cyCur: 0,
    side: 0, sideCur: 0
  };

  const readScroll = () => {
    const rect = hero.getBoundingClientRect();
    const span = Math.max(1, hero.offsetHeight - window.innerHeight * 0.55);
    motion.scroll = Math.min(1, Math.max(0, -rect.top / span));
  };
  window.addEventListener('scroll', readScroll, { passive: true });
  readScroll();

  const onPointerMove = (e) => {
    motion.cx = (e.clientX / Math.max(1, window.innerWidth)) * 2 - 1;
    motion.cy = (e.clientY / Math.max(1, window.innerHeight)) * 2 - 1;
  };
  window.addEventListener('pointermove', onPointerMove, { passive: true });

  const onHeroWheel = (e) => {
    if (Math.abs(e.deltaX) > Math.abs(e.deltaY) && Math.abs(e.deltaX) > 1.5) {
      e.preventDefault();
      motion.side = Math.max(-1, Math.min(1, motion.side + e.deltaX * 0.0025));
    }
  };
  hero.addEventListener('wheel', onHeroWheel, { passive: false });

  const detach = () => {
    window.removeEventListener('scroll', readScroll);
    window.removeEventListener('pointermove', onPointerMove);
    hero.removeEventListener('wheel', onHeroWheel);
  };

  return { motion, detach };
}

// ---------------------------------------------------------------------------
// Hardware WebGL Three.js Renderer
function start(renderer, activeCanvas) {
  renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
  renderer.outputColorSpace = THREE.SRGBColorSpace;
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.toneMappingExposure = 1.0;
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  renderer.setClearColor(0x000000, 0);

  const scene = new THREE.Scene();
  scene.fog = new THREE.Fog(new THREE.Color('#f4f3f5'), 160, 680);
  try {
    scene.environment = makeStudioEnvironment(renderer);
  } catch {
    scene.environment = null;
  }

  const camera = new THREE.PerspectiveCamera(30, 2, 1, 3000);

  scene.add(new THREE.HemisphereLight(0xffffff, 0xe6e1e3, 0.55));
  const sun = new THREE.DirectionalLight(0xffffff, 2.3);
  sun.castShadow = true;
  sun.shadow.mapSize.set(2048, 2048);
  const sc = sun.shadow.camera;
  sc.left = -95; sc.right = 95; sc.top = 95; sc.bottom = -95; sc.near = 1; sc.far = 520;
  sc.updateProjectionMatrix();
  sun.shadow.bias = -0.0003;
  sun.shadow.normalBias = 0.03;
  scene.add(sun, sun.target);

  const track = buildTrack();
  scene.add(track.group);

  const train = buildTrain(renderer);
  scene.add(train.group);

  const { motion, detach } = attachHeroInteractions();

  const resize = () => {
    const w = Math.max(320, activeCanvas.clientWidth || window.innerWidth);
    const h = Math.max(240, activeCanvas.clientHeight || window.innerHeight * 0.7);
    renderer.setSize(w, h, false);
    camera.aspect = w / h;
    camera.fov = w / h < 1 ? 44 : 30;
    camera.setViewOffset(w, h, 0, -h * 0.13, w, h);
    camera.updateProjectionMatrix();
  };
  resize();
  window.addEventListener('resize', resize, { passive: true });
  const ro = 'ResizeObserver' in window ? new ResizeObserver(resize) : null;
  if (ro) ro.observe(activeCanvas);

  const cam = { pos: new THREE.Vector3(), look: new THREE.Vector3(), heading: 0, ready: false };
  const target = new THREE.Vector3();
  const desired = new THREE.Vector3();
  const tmp = new THREE.Vector3();
  const clock = new THREE.Clock();
  let autoS = track.length * 0.62;
  let headS = autoS;
  let stopped = false;
  let rafId = 0;

  const lerpAngle = (a, b, k) => {
    let d = b - a;
    while (d > Math.PI) d -= Math.PI * 2;
    while (d < -Math.PI) d += Math.PI * 2;
    return a + d * k;
  };

  const frame = () => {
    if (stopped) return;
    const dt = Math.min(0.05, clock.getDelta());
    const rect = hero.getBoundingClientRect();
    const span = Math.max(1, hero.offsetHeight - window.innerHeight * 0.55);
    motion.scroll = Math.min(1, Math.max(0, -rect.top / span));
    const isHeroVisible = rect.bottom > -120 && rect.top < window.innerHeight + 120;
    const stillSettling = Math.abs(motion.scroll - motion.scrollCur) > 0.001;
    if (!isHeroVisible && !stillSettling && cam.ready) {
      rafId = requestAnimationFrame(frame);
      return;
    }
    const k = (base) => 1 - Math.pow(1 - base, dt * 60);

    motion.scrollCur += (motion.scroll - motion.scrollCur) * k(0.075);
    motion.cxCur += (motion.cx - motion.cxCur) * k(0.06);
    motion.cyCur += (motion.cy - motion.cyCur) * k(0.06);
    motion.sideCur += (motion.side - motion.sideCur) * k(0.06);
    const sp = reducedMotion ? 0 : motion.scrollCur;
    const cx = reducedMotion ? 0 : motion.cxCur;
    const cy = reducedMotion ? 0 : motion.cyCur;

    if (!reducedMotion) autoS += dt * 22;
    const headTarget = autoS + sp * 440 + cx * 26 + motion.sideCur * 85;
    headS += (headTarget - headS) * (cam.ready ? k(0.09) : 1);

    train.place(track, headS);

    const focus = train.cars[1].group;
    target.copy(focus.position).add(tmp.set(0, 2.4, 0));
    const fwd = tmp.set(1, 0, 0).applyQuaternion(focus.quaternion);
    const heading = Math.atan2(fwd.z, fwd.x);
    cam.heading = cam.ready ? lerpAngle(cam.heading, heading, k(0.035)) : heading;

    const yaw = cam.heading + 0.88 + cx * 0.72 + motion.sideCur * 0.75 + sp * 1.35;
    const pitch = Math.min(1.18, Math.max(0.10, 0.27 + sp * 0.50 - cy * 0.16));
    const dist = 76 + sp * 145;
    desired.set(
      target.x + Math.cos(yaw) * Math.cos(pitch) * dist,
      target.y + Math.sin(pitch) * dist,
      target.z + Math.sin(yaw) * Math.cos(pitch) * dist
    );
    desired.y = Math.max(desired.y, 4);

    if (!cam.ready) {
      cam.pos.copy(desired);
      cam.look.copy(target);
      cam.ready = true;
    } else {
      cam.pos.lerp(desired, k(0.08));
      cam.look.lerp(target, k(0.14));
    }
    camera.position.copy(cam.pos);
    camera.lookAt(cam.look);

    sun.target.position.copy(target);
    sun.position.copy(target).add(tmp.set(70, 120, 45));

    if (heroText) {
      heroText.style.transform = `translate3d(${(cx * -10).toFixed(1)}px, ${(sp * -40).toFixed(1)}px, 0)`;
      heroText.style.opacity = Math.max(0, 1 - sp * 1.35).toFixed(3);
    }

    renderer.render(scene, camera);
    rafId = requestAnimationFrame(frame);
  };
  rafId = requestAnimationFrame(frame);

  return () => {
    if (stopped) return;
    stopped = true;
    if (rafId) cancelAnimationFrame(rafId);
    detach();
    window.removeEventListener('resize', resize);
    if (ro) ro.disconnect();
    scene.traverse((obj) => {
      if (obj.geometry) obj.geometry.dispose();
      if (obj.material) {
        const mats = Array.isArray(obj.material) ? obj.material : [obj.material];
        mats.forEach((mat) => {
          if (mat.map) mat.map.dispose();
          mat.dispose();
        });
      }
    });
    if (scene.environment) scene.environment.dispose();
    renderer.dispose();
  };
}

// ---------------------------------------------------------------------------
function makeStudioEnvironment(renderer) {
  const env = new THREE.Scene();
  env.add(new THREE.Mesh(
    new THREE.BoxGeometry(100, 100, 100),
    new THREE.MeshBasicMaterial({ color: 0xb9b8bd, side: THREE.BackSide })
  ));
  const panel = (w, h, x, y, z, intensity, color = 0xffffff) => {
    const mat = new THREE.MeshBasicMaterial({ color: new THREE.Color(color).multiplyScalar(intensity), side: THREE.DoubleSide });
    const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), mat);
    m.position.set(x, y, z);
    m.lookAt(0, 0, 0);
    env.add(m);
  };
  panel(70, 26, 0, 46, 0, 5.5);
  panel(34, 44, -48, 8, 0, 2.6);
  panel(34, 44, 48, 12, 8, 2.2);
  panel(44, 12, 0, 6, -48, 1.6, 0xffe4ea);
  panel(44, 12, 0, 6, 48, 1.2);
  const pm = new THREE.PMREMGenerator(renderer);
  const tex = pm.fromScene(env, 0.04).texture;
  pm.dispose();
  return tex;
}

function buildTrack() {
  const data = createTrackData();
  const { curve, length, N, P, U, S, sample, portals, pierSpots } = data;
  const group = new THREE.Group();
  const worldUp = new THREE.Vector3(0, 1, 0);

  const sweep = (polylines, step) => {
    const positions = [];
    const indices = [];
    const rings = Math.ceil(N / step);
    let base = 0;
    const v = new THREE.Vector3();
    polylines.forEach((poly) => {
      for (let k = 0; k < poly.length - 1; k++) {
        const a = poly[k], b = poly[k + 1];
        for (let r = 0; r <= rings; r++) {
          const i = (r * step) % N;
          v.copy(P[i]).addScaledVector(S[i], a[0]).addScaledVector(U[i], a[1]);
          positions.push(v.x, v.y, v.z);
          v.copy(P[i]).addScaledVector(S[i], b[0]).addScaledVector(U[i], b[1]);
          positions.push(v.x, v.y, v.z);
        }
        for (let r = 0; r < rings; r++) {
          const i0 = base + r * 2;
          indices.push(i0, i0 + 2, i0 + 1, i0 + 1, i0 + 2, i0 + 3);
        }
        base += (rings + 1) * 2;
      }
    });
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(positions, 3));
    g.setIndex(indices);
    g.computeVertexNormals();
    return g;
  };

  const concrete = new THREE.MeshStandardMaterial({ color: 0xf1eff2, roughness: 0.82, metalness: 0.0, side: THREE.DoubleSide });
  const ballast = new THREE.MeshStandardMaterial({ color: 0xd6d1d5, roughness: 0.95, side: THREE.DoubleSide });
  const steel = new THREE.MeshStandardMaterial({ color: 0x9b9ba3, roughness: 0.28, metalness: 0.9, side: THREE.DoubleSide });
  const sleeperMat = new THREE.MeshStandardMaterial({ color: 0x77757c, roughness: 0.8 });
  const accentMat = new THREE.MeshStandardMaterial({ color: new THREE.Color(BURGUNDY), roughness: 0.45, metalness: 0.2, side: THREE.DoubleSide });

  const deck = new THREE.Mesh(sweep([[
    [-3.3, 0.55], [-3.05, 0.55], [-3.05, 0.05], [3.05, 0.05], [3.05, 0.55], [3.3, 0.55],
    [3.3, -0.7], [1.7, -1.75], [-1.7, -1.75], [-3.3, -0.7], [-3.3, 0.55]
  ]], 2), concrete);
  deck.castShadow = true;
  deck.receiveShadow = true;
  group.add(deck);

  const reveal = new THREE.Mesh(sweep([
    [[3.31, 0.2], [3.31, 0.32]],
    [[-3.31, 0.2], [-3.31, 0.32]]
  ], 2), accentMat);
  group.add(reveal);

  const bed = new THREE.Mesh(sweep([[[-1.6, 0.11], [1.6, 0.11]]], 2), ballast);
  bed.receiveShadow = true;
  group.add(bed);

  const railProfile = (o) => [[o - 0.08, 0.26], [o + 0.08, 0.26], [o + 0.08, RAIL_TOP], [o - 0.08, RAIL_TOP], [o - 0.08, 0.26]];
  const rails = new THREE.Mesh(sweep([railProfile(-0.72), railProfile(0.72)], 1), steel);
  rails.castShadow = true;
  group.add(rails);

  const sleeperStep = 1.3;
  const sleeperCount = Math.floor(length / sleeperStep);
  const sleepers = new THREE.InstancedMesh(new THREE.BoxGeometry(0.5, 0.14, 2.45), sleeperMat, sleeperCount);
  const m = new THREE.Matrix4();
  const fr = { p: new THREE.Vector3(), t: new THREE.Vector3(), up: new THREE.Vector3() };
  const side = new THREE.Vector3();
  for (let i = 0; i < sleeperCount; i++) {
    sample(i * sleeperStep, fr);
    side.crossVectors(fr.t, fr.up).normalize();
    m.makeBasis(fr.t, fr.up, side);
    m.setPosition(fr.p.x + fr.up.x * 0.19, fr.p.y + fr.up.y * 0.19, fr.p.z + fr.up.z * 0.19);
    sleepers.setMatrixAt(i, m);
  }
  sleepers.receiveShadow = true;
  group.add(sleepers);

  const mastMat = new THREE.MeshStandardMaterial({ color: 0x3a383e, roughness: 0.38, metalness: 0.72 });
  const portalL = new THREE.InstancedMesh(new THREE.BoxGeometry(0.45, 6.8, 0.42), mastMat, portals.length);
  const portalR = new THREE.InstancedMesh(new THREE.BoxGeometry(0.45, 6.8, 0.42), mastMat, portals.length);
  const portalTop = new THREE.InstancedMesh(new THREE.BoxGeometry(0.5, 0.36, 7.1), accentMat, portals.length);
  const pPos = new THREE.Vector3();
  portals.forEach((pt, i) => {
    m.makeBasis(pt.t, pt.up, pt.side);
    pPos.copy(pt.p).addScaledVector(pt.side, -3.34).addScaledVector(pt.up, 3.6);
    m.setPosition(pPos);
    portalL.setMatrixAt(i, m);
    pPos.copy(pt.p).addScaledVector(pt.side, 3.34).addScaledVector(pt.up, 3.6);
    m.setPosition(pPos);
    portalR.setMatrixAt(i, m);
    pPos.copy(pt.p).addScaledVector(pt.up, 6.95);
    m.setPosition(pPos);
    portalTop.setMatrixAt(i, m);
  });
  portalL.castShadow = true;
  portalR.castShadow = true;
  group.add(portalL, portalR, portalTop);

  const pierGeo = new THREE.CylinderGeometry(0.92, 1.22, 1, 32);
  pierGeo.translate(0, 0.5, 0);
  const piers = new THREE.InstancedMesh(pierGeo, concrete, pierSpots.length);
  const capGeo = new THREE.BoxGeometry(2.4, 0.85, 3.4);
  const caps = new THREE.InstancedMesh(capGeo, concrete, pierSpots.length);
  const q = new THREE.Quaternion();
  const scl = new THREE.Vector3();
  const pos = new THREE.Vector3();
  const fwdFlat = new THREE.Vector3();
  const sideFlat = new THREE.Vector3();
  pierSpots.forEach((spot, i) => {
    pos.set(spot.soffit.x, 0, spot.soffit.z);
    q.identity();
    scl.set(1, spot.soffit.y - 0.35, 1);
    m.compose(pos, q, scl);
    piers.setMatrixAt(i, m);

    fwdFlat.set(spot.t.x, 0, spot.t.z).normalize();
    sideFlat.crossVectors(fwdFlat, worldUp).normalize();
    m.makeBasis(fwdFlat, worldUp, sideFlat);
    m.setPosition(spot.soffit.x, spot.soffit.y - 0.35, spot.soffit.z);
    caps.setMatrixAt(i, m);
  });
  piers.castShadow = true;
  piers.receiveShadow = true;
  caps.castShadow = true;
  group.add(piers, caps);

  const floorTex = makeRadialTexture();
  const floor = new THREE.Mesh(
    new THREE.PlaneGeometry(1500, 1100),
    new THREE.MeshBasicMaterial({ map: floorTex, transparent: true, depthWrite: false })
  );
  floor.rotation.x = -Math.PI / 2;
  floor.position.y = -0.05;
  floor.renderOrder = 0;
  group.add(floor);

  const shadowCatcher = new THREE.Mesh(new THREE.PlaneGeometry(6000, 6000), new THREE.ShadowMaterial({ opacity: 0.13 }));
  shadowCatcher.rotation.x = -Math.PI / 2;
  shadowCatcher.receiveShadow = true;
  shadowCatcher.renderOrder = 1;
  group.add(shadowCatcher);

  return { group, curve, length, sample };
}

function makeRadialTexture() {
  const c = document.createElement('canvas');
  c.width = c.height = 512;
  const g = c.getContext('2d');
  const grad = g.createRadialGradient(256, 256, 10, 256, 256, 256);
  grad.addColorStop(0, 'rgba(226,222,226,0.85)');
  grad.addColorStop(0.55, 'rgba(234,231,234,0.55)');
  grad.addColorStop(1, 'rgba(244,243,245,0)');
  g.fillStyle = grad;
  g.fillRect(0, 0, 512, 512);
  const tex = new THREE.CanvasTexture(c);
  tex.colorSpace = THREE.SRGBColorSpace;
  return tex;
}

// ---------------------------------------------------------------------------
// Train geometry & placement
function carSection(u, th, scale, len, isLead) {
  let w = CAR_W;
  let top = CAR_TOP;
  let bot = CAR_BOT;
  if (isLead && u > 0.5) {
    const t = (u - 0.5) / 0.5;
    w = CAR_W * Math.sqrt(Math.max(0, 1 - Math.pow(t, 2.3)));
    top = CAR_TOP - (CAR_TOP - 1.75) * Math.pow(t, 1.45);
    bot = CAR_BOT + 0.55 * Math.pow(t, 2.0);
  }
  const cy = (top + bot) / 2;
  const hh = (top - bot) / 2;
  const c = Math.cos(th);
  const s = Math.sin(th);
  const ey = s >= 0 ? 0.62 : 0.3;
  const z = w * Math.sign(c) * Math.pow(Math.abs(c), 0.42) * scale;
  const y = cy + hh * Math.sign(s) * Math.pow(Math.abs(s), ey) * scale;
  return [(u - 0.5) * len, y, z];
}

function carGeometry(len, isLead) {
  const SEG = 56;
  const rings = [[0, 0], [0, 0.84], [0.005, 0.95], [0.014, 1]];
  const body = isLead ? 96 : 36;
  const end = isLead ? 1.0 : 0.986;
  for (let i = 1; i <= body; i++) rings.push([0.014 + (end - 0.014) * (i / body), 1]);
  if (!isLead) rings.push([0.995, 0.95], [1, 0.84], [1, 0]);

  const pos = [];
  const uv = [];
  const idx = [];
  rings.forEach(([u, scale]) => {
    for (let j = 0; j <= SEG; j++) {
      const th = -Math.PI / 2 + (j / SEG) * Math.PI * 2;
      const p = carSection(u, th, scale, len, isLead);
      pos.push(p[0], p[1], p[2]);
      uv.push(u, j / SEG);
    }
  });
  for (let i = 0; i < rings.length - 1; i++) {
    for (let j = 0; j < SEG; j++) {
      const a = i * (SEG + 1) + j;
      const b = a + 1;
      const c = a + SEG + 1;
      const d = c + 1;
      idx.push(a, c, b, b, c, d);
    }
  }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2));
  g.setIndex(idx);
  g.computeVertexNormals();
  return g;
}

function liveryTexture(renderer, isLead) {
  const W = 2048, H = 1024;
  const c = document.createElement('canvas');
  c.width = W; c.height = H;
  const g = c.getContext('2d');
  const X = (u) => u * W;
  const Y = (v) => (1 - v) * H;
  const band = (v0, v1, u0, u1, color) => {
    g.fillStyle = color;
    g.fillRect(X(u0), Y(v1), X(u1) - X(u0), Y(v0) - Y(v1));
  };
  const both = (v0, v1, u0, u1, color) => {
    band(v0, v1, u0, u1, color);
    band(1 - v1, 1 - v0, u0, u1, color);
  };
  const rrect = (x, y, w, h, r) => {
    g.beginPath();
    g.moveTo(x + r, y);
    g.arcTo(x + w, y, x + w, y + h, r);
    g.arcTo(x + w, y + h, x, y + h, r);
    g.arcTo(x, y + h, x, y, r);
    g.arcTo(x, y, x + w, y, r);
    g.closePath();
  };

  g.fillStyle = '#f6f6f8';
  g.fillRect(0, 0, W, H);
  band(0.415, 0.585, 0, 1, '#eaeaed');
  band(0, 0.12, 0, 1, '#2a2a2f');
  band(0.88, 1, 0, 1, '#2a2a2f');

  const bandEnd = isLead ? 0.93 : 1;
  both(0.196, 0.236, 0, bandEnd, BURGUNDY);
  both(0.243, 0.249, 0, bandEnd, '#8a3a50');

  const win0 = 0.07, win1 = isLead ? 0.46 : 0.93;
  const ww = 0.034, gap = 0.013;
  for (let u = win0; u + ww <= win1; u += ww + gap) {
    [[0.276, 0.352], [0.648, 0.724]].forEach(([v0, v1]) => {
      const grad = g.createLinearGradient(0, Y(v1), 0, Y(v0));
      grad.addColorStop(0, '#2c3038');
      grad.addColorStop(1, '#0f1116');
      g.fillStyle = grad;
      rrect(X(u), Y(v1), X(ww), Y(v0) - Y(v1), 14);
      g.fill();
    });
  }

  g.strokeStyle = '#c4c3c9';
  g.lineWidth = 3;
  const doors = isLead ? [0.02] : [0.022, 0.948];
  doors.forEach((u) => {
    rrect(X(u), Y(0.37), X(0.03), Y(0.13) - Y(0.37), 10);
    g.stroke();
    rrect(X(u), Y(0.87), X(0.03), Y(0.63) - Y(0.87), 10);
    g.stroke();
  });

  if (isLead) {
    const grad = g.createLinearGradient(X(0.66), 0, X(0.85), 0);
    grad.addColorStop(0, '#15171c');
    grad.addColorStop(1, '#262a33');
    g.fillStyle = grad;
    rrect(X(0.66), Y(0.665), X(0.19), Y(0.335) - Y(0.665), 60);
    g.fill();
    both(0.205, 0.232, 0.885, 0.93, '#ffffff');
    band(0, 1, 0.968, 1, BURGUNDY);
  } else {
    g.fillStyle = BURGUNDY;
    g.font = '600 30px "Segoe UI", Helvetica, Arial, sans-serif';
    g.textBaseline = 'middle';
    g.fillText('SAFAR', X(0.1), Y(0.168));
    g.save();
    g.translate(X(0.9), Y(0.832));
    g.rotate(Math.PI);
    g.fillText('SAFAR', 0, 0);
    g.restore();
  }

  const tex = new THREE.CanvasTexture(c);
  tex.colorSpace = THREE.SRGBColorSpace;
  tex.anisotropy = renderer.capabilities.getMaxAnisotropy ? Math.min(8, renderer.capabilities.getMaxAnisotropy()) : 1;
  return tex;
}

function createTrainPlacementRig(carSpecs) {
  const GAP = 1.0;
  const fA = { p: new THREE.Vector3(), t: new THREE.Vector3(), up: new THREE.Vector3() };
  const fB = { p: new THREE.Vector3(), t: new THREE.Vector3(), up: new THREE.Vector3() };
  const fM = { p: new THREE.Vector3(), t: new THREE.Vector3(), up: new THREE.Vector3() };
  const fwd = new THREE.Vector3();
  const side = new THREE.Vector3();
  const up = new THREE.Vector3();
  const basis = new THREE.Matrix4();

  return (track, headS, cars) => {
    let acc = 0;
    cars.forEach((car) => {
      const sFront = headS - acc;
      const sRear = sFront - car.len;
      acc += car.len + GAP;
      track.sample(sFront - car.len * 0.2, fA);
      track.sample(sRear + car.len * 0.2, fB);
      track.sample((sFront + sRear) / 2, fM);
      fwd.copy(fA.p).sub(fB.p).normalize();
      side.crossVectors(fwd, fM.up).normalize();
      up.crossVectors(side, fwd).normalize();
      basis.makeBasis(fwd, up, side);
      car.group.quaternion.setFromRotationMatrix(basis);
      car.group.position.copy(fA.p).add(fB.p).multiplyScalar(0.5).addScaledVector(up, RAIL_TOP);
      car.group.updateMatrix();
    });
  };
}

function buildTrain(renderer) {
  const group = new THREE.Group();
  const leadTex = liveryTexture(renderer, true);
  const midTex = liveryTexture(renderer, false);
  const bodyMat = (map) => new THREE.MeshPhysicalMaterial({
    map, roughness: 0.32, metalness: 0.06, clearcoat: 1.0, clearcoatRoughness: 0.09
  });
  const leadMat = bodyMat(leadTex);
  const midMat = bodyMat(midTex);
  const darkMat = new THREE.MeshStandardMaterial({ color: 0x2a2a2f, roughness: 0.55, metalness: 0.45 });

  const specs = [
    { len: 27, kind: 'lead' },
    { len: 24, kind: 'mid' },
    { len: 24, kind: 'mid', pantograph: true },
    { len: 27, kind: 'tail' }
  ];
  const leadGeo = carGeometry(27, true);
  const midGeo = carGeometry(24, false);
  const bogieGeo = new THREE.BoxGeometry(3.4, 0.75, 2.4);
  const wheelGeo = new THREE.CylinderGeometry(0.42, 0.42, 0.22, 20);
  wheelGeo.rotateX(Math.PI / 2);
  const gangGeo = new THREE.BoxGeometry(1.6, 3.0, 2.7);

  const cars = specs.map((spec) => {
    const car = new THREE.Group();
    const body = new THREE.Mesh(spec.kind === 'mid' ? midGeo : leadGeo, spec.kind === 'mid' ? midMat : leadMat);
    if (spec.kind === 'tail') body.rotation.y = Math.PI;
    body.castShadow = true;
    body.receiveShadow = true;
    car.add(body);

    const half = spec.len / 2;
    [-half + 4, half - (spec.kind === 'mid' ? 4 : 9)].forEach((bx) => {
      const x = spec.kind === 'tail' ? -bx : bx;
      const bogie = new THREE.Mesh(bogieGeo, darkMat);
      bogie.position.set(x, 0.55, 0);
      bogie.castShadow = true;
      car.add(bogie);
      [-0.95, 0.95].forEach((ox) => [-0.72, 0.72].forEach((oz) => {
        const w = new THREE.Mesh(wheelGeo, darkMat);
        w.position.set(x + ox, 0.42, oz);
        car.add(w);
      }));
    });

    if (spec.kind !== 'tail') {
      const gang = new THREE.Mesh(gangGeo, darkMat);
      gang.position.set(-half - 0.5, 2.5, 0);
      car.add(gang);
    }

    if (spec.pantograph) {
      const pant = new THREE.Group();
      const base = new THREE.Mesh(new THREE.BoxGeometry(1.8, 0.25, 1.3), darkMat);
      base.position.y = CAR_TOP + 0.1;
      const arm = new THREE.Mesh(new THREE.BoxGeometry(2.4, 0.09, 0.09), darkMat);
      arm.position.set(0.6, CAR_TOP + 0.8, 0);
      arm.rotation.z = 0.55;
      const head = new THREE.Mesh(new THREE.BoxGeometry(0.22, 0.1, 2.3), darkMat);
      head.position.set(1.6, CAR_TOP + 1.45, 0);
      pant.add(base, arm, head);
      pant.position.x = -spec.len * 0.22;
      car.add(pant);
    }

    group.add(car);
    return { group: car, len: spec.len, spec };
  });

  const placeRig = createTrainPlacementRig(specs);
  const place = (track, headS) => placeRig(track, headS, cars);

  return { group, cars, place };
}

// ---------------------------------------------------------------------------
// Shaded 3D Mesh Software Renderer (used automatically when WebGL is disabled)
// Renders the exact same 3D figure-eight viaduct, piers, hammerhead caps,
// portals, soft ground shadows, and 4-car sculpted bullet train at 60 FPS.
function buildSoftwareCarMesh(len, kind, hasPantograph) {
  const isNose = kind !== 'mid';
  const flipX = kind === 'tail' ? -1 : 1;
  const quads = [];

  // Exact radial v-stops matching livery bands for crisp vector stripes
  const vStops = [
    0.000, 0.060, 0.120,
    0.160, 0.196, 0.236, 0.243, 0.251,
    0.276, 0.352, 0.384, 0.415,
    0.458, 0.500, 0.542, 0.585,
    0.616, 0.648, 0.724,
    0.749, 0.757, 0.764, 0.804, 0.840,
    0.880, 0.940, 1.000
  ];

  const uRings = isNose
    ? [
        [0.000, 0.0], [0.002, 0.86], [0.014, 1.0],
        [0.14, 1.0], [0.28, 1.0], [0.42, 1.0], [0.50, 1.0],
        [0.57, 1.0], [0.64, 1.0], [0.70, 1.0], [0.76, 1.0],
        [0.82, 1.0], [0.87, 1.0], [0.915, 1.0], [0.952, 1.0],
        [0.978, 1.0], [0.993, 1.0], [1.000, 1.0]
      ]
    : [
        [0.000, 0.0], [0.003, 0.86], [0.014, 1.0],
        [0.10, 1.0], [0.19, 1.0], [0.28, 1.0], [0.37, 1.0], [0.46, 1.0],
        [0.54, 1.0], [0.63, 1.0], [0.72, 1.0], [0.81, 1.0], [0.90, 1.0],
        [0.986, 1.0], [0.997, 0.86], [1.000, 0.0]
      ];

  const ptAt = (u, v, scale = 1, inflate = 0) => {
    const th = -Math.PI / 2 + v * Math.PI * 2;
    const p = carSection(u, th, scale, len, isNose);
    let x = p[0];
    let y = p[1];
    let z = p[2];
    if (inflate !== 0) {
      const cy = 2.65;
      const dy = y - cy;
      const dl = Math.hypot(dy, z) || 1;
      y += (dy / dl) * inflate;
      z += (z / dl) * inflate;
    }
    return [x * flipX, y, z * flipX];
  };

  const bandColor = (uMid, vMid) => {
    if (isNose && uMid > 0.955) return [91, 26, 44, 0.22]; // burgundy nose cone tip
    const vm = vMid <= 0.5 ? vMid : 1 - vMid;
    if (vm < 0.120) return [42, 42, 47, 0.08]; // dark graphite skirt
    if (uMid <= (isNose ? 0.935 : 1.0)) {
      if (vm >= 0.196 && vm < 0.236) return [91, 26, 44, 0.22]; // main burgundy waistline
      if (vm >= 0.243 && vm < 0.251) return [138, 58, 80, 0.16]; // upper burgundy hairline
    }
    if (vMid >= 0.415 && vMid <= 0.585) return [235, 235, 239, 0.25]; // satin roof
    return [247, 247, 250, 0.38]; // clearcoat pearl white body
  };

  const grid = uRings.map(([u, sc]) => vStops.map((v) => ptAt(u, v, sc, 0)));
  for (let i = 0; i < uRings.length - 1; i++) {
    const uMid = (uRings[i][0] + uRings[i + 1][0]) * 0.5;
    for (let j = 0; j < vStops.length - 1; j++) {
      const vMid = (vStops[j] + vStops[j + 1]) * 0.5;
      const [r, g, b, spec] = bandColor(uMid, vMid);
      const a = grid[i][j];
      const bPt = grid[i + 1][j];
      const c = grid[i + 1][j + 1];
      const d = grid[i][j + 1];
      quads.push({ p0: a, p1: bPt, p2: c, p3: d, r, g, b, spec, bias: 0, cull: true });
    }
  }

  // Passenger windows flush on both curved 3D flanks
  const win0 = 0.075;
  const win1 = isNose ? 0.46 : 0.925;
  const ww = 0.034;
  const gap = 0.014;
  for (let u = win0; u + ww <= win1; u += ww + gap) {
    [[0.280, 0.350], [0.650, 0.720]].forEach(([v0, v1]) => {
      const a = ptAt(u, v0, 1, 0.018);
      const bPt = ptAt(u + ww, v0, 1, 0.018);
      const c = ptAt(u + ww, v1, 1, 0.018);
      const d = ptAt(u, v1, 1, 0.018);
      quads.push({ p0: a, p1: bPt, p2: c, p3: d, r: 26, g: 30, b: 38, spec: 0.55, bias: -0.95, cull: true });
    });
  }

  // Wrap-around dark cockpit windshield canopy & LED headlights on lead/tail cars
  if (isNose) {
    const cuSteps = [0.65, 0.71, 0.77, 0.84];
    const cvSteps = [0.34, 0.42, 0.50, 0.58, 0.66];
    for (let i = 0; i < cuSteps.length - 1; i++) {
      for (let j = 0; j < cvSteps.length - 1; j++) {
        const a = ptAt(cuSteps[i], cvSteps[j], 1, 0.022);
        const bPt = ptAt(cuSteps[i + 1], cvSteps[j], 1, 0.022);
        const c = ptAt(cuSteps[i + 1], cvSteps[j + 1], 1, 0.022);
        const d = ptAt(cuSteps[i], cvSteps[j + 1], 1, 0.022);
        quads.push({ p0: a, p1: bPt, p2: c, p3: d, r: 22, g: 25, b: 32, spec: 0.65, bias: -0.95, cull: true });
      }
    }
    [[0.205, 0.235], [0.765, 0.795]].forEach(([v0, v1]) => {
      const a = ptAt(0.88, v0, 1, 0.024);
      const bPt = ptAt(0.93, v0, 1, 0.024);
      const c = ptAt(0.93, v1, 1, 0.024);
      const d = ptAt(0.88, v1, 1, 0.024);
      quads.push({ p0: a, p1: bPt, p2: c, p3: d, r: 255, g: 252, b: 245, spec: 0.0, bias: -0.95, cull: true, unlit: true });
    });
  }

  // Helper to append 3D axis-aligned box faces in car local space
  const addLocalBox = (cx, cy, cz, sx, sy, sz, r, g, b, bias = 0) => {
    const hx = sx * 0.5, hy = sy * 0.5, hz = sz * 0.5;
    const V = [
      [cx - hx, cy - hy, cz - hz],
      [cx + hx, cy - hy, cz - hz],
      [cx + hx, cy + hy, cz - hz],
      [cx - hx, cy + hy, cz - hz],
      [cx - hx, cy - hy, cz + hz],
      [cx + hx, cy - hy, cz + hz],
      [cx + hx, cy + hy, cz + hz],
      [cx - hx, cy + hy, cz + hz]
    ];
    const faces = [
      [4, 5, 6, 7], // +Z
      [1, 0, 3, 2], // -Z
      [5, 1, 2, 6], // +X
      [0, 4, 7, 3], // -X
      [7, 6, 2, 3], // +Y
      [0, 1, 5, 4]  // -Y
    ];
    faces.forEach(([i0, i1, i2, i3]) => {
      quads.push({ p0: V[i0], p1: V[i1], p2: V[i2], p3: V[i3], r, g, b, spec: 0.06, bias, cull: true });
    });
  };

  // Bogies & wheels
  const half = len * 0.5;
  [-half + 4, half - (kind === 'mid' ? 4 : 9)].forEach((bx) => {
    const x = kind === 'tail' ? -bx : bx;
    addLocalBox(x, 0.52, 0, 3.6, 0.74, 2.38, 38, 38, 44, 0.1);
  });

  // Inter-car bellows (gangways)
  if (kind !== 'tail') {
    addLocalBox(-half - 0.5, 2.52, 0, 1.65, 2.95, 2.68, 40, 40, 46, 0.05);
  }

  // Roof pantograph on Car 3
  if (hasPantograph) {
    const px = -len * 0.22;
    addLocalBox(px, CAR_TOP + 0.12, 0, 1.8, 0.24, 1.3, 44, 44, 50, -0.15);
    quads.push({
      p0: [px - 0.1, CAR_TOP + 0.2, -0.08],
      p1: [px + 1.55, CAR_TOP + 1.44, -0.08],
      p2: [px + 1.55, CAR_TOP + 1.44, 0.08],
      p3: [px - 0.1, CAR_TOP + 0.2, 0.08],
      r: 44, g: 44, b: 50, spec: 0.1, bias: -0.2, cull: false
    });
    addLocalBox(px + 1.58, CAR_TOP + 1.46, 0, 0.24, 0.12, 2.35, 44, 44, 50, -0.22);
  }

  // Under-car ambient occlusion shadow patch on the ballast bed
  const shEnd = isNose ? half - 3.5 : half - 0.4;
  const shStart = -half + 0.4;
  quads.push({
    p0: [shStart * flipX, -0.28, -1.35 * flipX],
    p1: [shEnd * flipX, -0.28, -1.35 * flipX],
    p2: [shEnd * flipX, -0.28, 1.35 * flipX],
    p3: [shStart * flipX, -0.28, 1.35 * flipX],
    r: 122, g: 118, b: 124, spec: 0, bias: 0.45, cull: false, unlit: true
  });

  return quads;
}

function startSoftware3DScene(activeCanvas) {
  const ctx = activeCanvas.getContext('2d');
  if (!ctx) {
    document.documentElement.classList.add('no-webgl');
    return () => {};
  }

  const track = createTrackData();
  const camera = new THREE.PerspectiveCamera(30, 2, 1, 3000);
  const { motion, detach } = attachHeroInteractions();

  const specs = [
    { len: 27, kind: 'lead', pantograph: false },
    { len: 24, kind: 'mid', pantograph: false },
    { len: 24, kind: 'mid', pantograph: true },
    { len: 27, kind: 'tail', pantograph: false }
  ];
  const meshBySpec = specs.map((s) => buildSoftwareCarMesh(s.len, s.kind, s.pantograph));
  const cars = specs.map((s, idx) => ({
    group: new THREE.Object3D(),
    len: s.len,
    quads: meshBySpec[idx]
  }));
  const placeRig = createTrainPlacementRig(specs);

  let w = 1280;
  let h = 740;
  let dpr = 1;
  const resize = () => {
    w = Math.max(320, activeCanvas.clientWidth || window.innerWidth);
    h = Math.max(240, activeCanvas.clientHeight || window.innerHeight * 0.7);
    dpr = Math.min(window.devicePixelRatio || 1, 2);
    activeCanvas.width = Math.round(w * dpr);
    activeCanvas.height = Math.round(h * dpr);
    camera.aspect = w / h;
    camera.fov = w / h < 1 ? 44 : 30;
    camera.setViewOffset(w, h, 0, -h * 0.13, w, h);
    camera.updateProjectionMatrix();
  };
  resize();
  window.addEventListener('resize', resize, { passive: true });
  const ro = 'ResizeObserver' in window ? new ResizeObserver(resize) : null;
  if (ro) ro.observe(activeCanvas);

  // Precompute static 3D pier cylinder + hammerhead cap + portal box quads in world space
  const staticQuads = [];
  const worldUp = new THREE.Vector3(0, 1, 0);

  const pushWorldBox = (basisMat, cx, cy, cz, sx, sy, sz, r, g, b, bias = 0) => {
    const e = basisMat.elements;
    const hx = sx * 0.5, hy = sy * 0.5, hz = sz * 0.5;
    const local = [
      [-hx, -hy, -hz], [hx, -hy, -hz], [hx, hy, -hz], [-hx, hy, -hz],
      [-hx, -hy, hz], [hx, -hy, hz], [hx, hy, hz], [-hx, hy, hz]
    ];
    const V = local.map(([lx, ly, lz]) => [
      cx + e[0] * lx + e[4] * ly + e[8] * lz,
      cy + e[1] * lx + e[5] * ly + e[9] * lz,
      cz + e[2] * lx + e[6] * ly + e[10] * lz
    ]);
    const faces = [
      [4, 5, 6, 7], [1, 0, 3, 2], [5, 1, 2, 6],
      [0, 4, 7, 3], [7, 6, 2, 3], [0, 1, 5, 4]
    ];
    faces.forEach(([i0, i1, i2, i3]) => {
      staticQuads.push({ p0: V[i0], p1: V[i1], p2: V[i2], p3: V[i3], r, g, b, spec: 0.05, bias, cull: true });
    });
  };

  const mBasis = new THREE.Matrix4();
  const fwdFlat = new THREE.Vector3();
  const sideFlat = new THREE.Vector3();
  const PIER_SIDES = 10;

  track.pierSpots.forEach((spot) => {
    const topY = spot.soffit.y - 0.45;
    const cx = spot.soffit.x;
    const cz = spot.soffit.z;
    for (let k = 0; k < PIER_SIDES; k++) {
      const a0 = (k / PIER_SIDES) * Math.PI * 2;
      const a1 = ((k + 1) / PIER_SIDES) * Math.PI * 2;
      const c0 = Math.cos(a0), s0 = Math.sin(a0);
      const c1 = Math.cos(a1), s1 = Math.sin(a1);
      const p0 = [cx + c0 * 1.22, 0, cz + s0 * 1.22];
      const p1 = [cx + c1 * 1.22, 0, cz + s1 * 1.22];
      const p2 = [cx + c1 * 0.92, topY, cz + s1 * 0.92];
      const p3 = [cx + c0 * 0.92, topY, cz + s0 * 0.92];
      staticQuads.push({ p0, p1: p3, p2, p3: p1, r: 242, g: 240, b: 244, spec: 0.03, bias: 1.9, cull: true });
    }
    fwdFlat.set(spot.t.x, 0, spot.t.z).normalize();
    sideFlat.crossVectors(fwdFlat, worldUp).normalize();
    mBasis.makeBasis(fwdFlat, worldUp, sideFlat);
    pushWorldBox(mBasis, cx, topY, cz, 2.35, 0.82, 3.25, 240, 238, 242, 1.45);
  });

  track.portals.forEach((pt) => {
    mBasis.makeBasis(pt.t, pt.up, pt.side);
    const pL = pt.p.clone().addScaledVector(pt.side, -3.34).addScaledVector(pt.up, 3.6);
    const pR = pt.p.clone().addScaledVector(pt.side, 3.34).addScaledVector(pt.up, 3.6);
    const pT = pt.p.clone().addScaledVector(pt.up, 6.95);
    pushWorldBox(mBasis, pL.x, pL.y, pL.z, 0.45, 6.8, 0.42, 58, 56, 62, -0.05);
    pushWorldBox(mBasis, pR.x, pR.y, pR.z, 0.45, 6.8, 0.42, 58, 56, 62, -0.05);
    pushWorldBox(mBasis, pT.x, pT.y, pT.z, 0.50, 0.36, 7.10, 91, 26, 44, -0.08);
  });

  // Viaduct cross-section profile segments: [aSide, aUp, bSide, bUp, r, g, b, bias]
  const deckProfile = [
    [-3.30, 0.55, -3.05, 0.55, 244, 242, 245, 0.0],
    [-3.05, 0.55, -3.05, 0.05, 226, 223, 228, 0.05],
    [-3.05, 0.05, 3.05, 0.05, 214, 209, 213, 0.12],
    [3.05, 0.05, 3.05, 0.55, 226, 223, 228, 0.05],
    [3.05, 0.55, 3.30, 0.55, 244, 242, 245, 0.0],
    [3.30, 0.55, 3.30, -0.70, 241, 239, 242, 0.0],
    [3.30, -0.70, 1.70, -1.75, 228, 225, 230, 0.08],
    [1.70, -1.75, -1.70, -1.75, 216, 213, 218, 0.14],
    [-1.70, -1.75, -3.30, -0.70, 228, 225, 230, 0.08],
    [-3.30, -0.70, -3.30, 0.55, 241, 239, 242, 0.0],
    // Burgundy parapet reveal lines
    [3.32, 0.33, 3.32, 0.19, 91, 26, 44, -0.16],
    [-3.32, 0.19, -3.32, 0.33, 91, 26, 44, -0.16],
    // Twin steel rails (top + outer flanks)
    [-0.80, RAIL_TOP, -0.64, RAIL_TOP, 162, 162, 170, -0.22],
    [0.64, RAIL_TOP, 0.80, RAIL_TOP, 162, 162, 170, -0.22]
  ];

  // Reusable draw buffer to avoid per-frame allocations
  const pool = [];
  let poolLen = 0;
  const emitQuad = (depth, color, x0, y0, x1, y1, x2, y2, x3, y3) => {
    let item = pool[poolLen];
    if (!item) {
      item = { depth: 0, color: '', x0: 0, y0: 0, x1: 0, y1: 0, x2: 0, y2: 0, x3: 0, y3: 0 };
      pool[poolLen] = item;
    }
    item.depth = depth;
    item.color = color;
    item.x0 = x0; item.y0 = y0;
    item.x1 = x1; item.y1 = y1;
    item.x2 = x2; item.y2 = y2;
    item.x3 = x3; item.y3 = y3;
    poolLen++;
  };

  // normalized key sun vector (70, 120, 45)
  const SUN_L = Math.hypot(70, 120, 45);
  const SUN_X = 70 / SUN_L;
  const SUN_Y = 120 / SUN_L;
  const SUN_Z = 45 / SUN_L;
  const FOG_R = 244, FOG_G = 243, FOG_B = 245;

  const cam = { pos: new THREE.Vector3(), look: new THREE.Vector3(), heading: 0, ready: false };
  const target = new THREE.Vector3();
  const desired = new THREE.Vector3();
  const tmp = new THREE.Vector3();
  const clock = new THREE.Clock();
  let autoS = track.length * 0.62;
  let headS = autoS;
  let stopped = false;
  let rafId = 0;

  const lerpAngle = (a, b, k) => {
    let d = b - a;
    while (d > Math.PI) d -= Math.PI * 2;
    while (d < -Math.PI) d += Math.PI * 2;
    return a + d * k;
  };

  const frame = () => {
    if (stopped) return;
    const dt = Math.min(0.05, clock.getDelta());
    const rect = hero.getBoundingClientRect();
    const span = Math.max(1, hero.offsetHeight - window.innerHeight * 0.55);
    motion.scroll = Math.min(1, Math.max(0, -rect.top / span));
    const isHeroVisible = rect.bottom > -120 && rect.top < window.innerHeight + 120;
    const stillSettling = Math.abs(motion.scroll - motion.scrollCur) > 0.001;
    if (!isHeroVisible && !stillSettling && cam.ready) {
      rafId = requestAnimationFrame(frame);
      return;
    }
    const k = (base) => 1 - Math.pow(1 - base, dt * 60);

    motion.scrollCur += (motion.scroll - motion.scrollCur) * k(0.075);
    motion.cxCur += (motion.cx - motion.cxCur) * k(0.06);
    motion.cyCur += (motion.cy - motion.cyCur) * k(0.06);
    motion.sideCur += (motion.side - motion.sideCur) * k(0.06);
    const sp = reducedMotion ? 0 : motion.scrollCur;
    const cx = reducedMotion ? 0 : motion.cxCur;
    const cy = reducedMotion ? 0 : motion.cyCur;

    if (!reducedMotion) autoS += dt * 22;
    const headTarget = autoS + sp * 440 + cx * 26 + motion.sideCur * 85;
    headS += (headTarget - headS) * (cam.ready ? k(0.09) : 1);

    placeRig(track, headS, cars);

    const focus = cars[1].group;
    target.copy(focus.position).add(tmp.set(0, 2.4, 0));
    const fwd = tmp.set(1, 0, 0).applyQuaternion(focus.quaternion);
    const heading = Math.atan2(fwd.z, fwd.x);
    cam.heading = cam.ready ? lerpAngle(cam.heading, heading, k(0.035)) : heading;

    const yaw = cam.heading + 0.88 + cx * 0.72 + motion.sideCur * 0.75 + sp * 1.35;
    const pitch = Math.min(1.18, Math.max(0.10, 0.27 + sp * 0.50 - cy * 0.16));
    const dist = 76 + sp * 145;
    desired.set(
      target.x + Math.cos(yaw) * Math.cos(pitch) * dist,
      target.y + Math.sin(pitch) * dist,
      target.z + Math.sin(yaw) * Math.cos(pitch) * dist
    );
    desired.y = Math.max(desired.y, 4);

    if (!cam.ready) {
      cam.pos.copy(desired);
      cam.look.copy(target);
      cam.ready = true;
    } else {
      cam.pos.lerp(desired, k(0.08));
      cam.look.lerp(target, k(0.14));
    }

    camera.position.copy(cam.pos);
    camera.lookAt(cam.look);
    camera.updateMatrixWorld(true);

    if (heroText) {
      heroText.style.transform = `translate3d(${(cx * -10).toFixed(1)}px, ${(sp * -40).toFixed(1)}px, 0)`;
      heroText.style.opacity = Math.max(0, 1 - sp * 1.35).toFixed(3);
    }

    const vm = camera.matrixWorldInverse.elements;
    const pm = camera.projectionMatrix.elements;
    const camX = cam.pos.x, camY = cam.pos.y, camZ = cam.pos.z;

    const projPt = (wx, wy, wz, out) => {
      const vx = vm[0] * wx + vm[4] * wy + vm[8] * wz + vm[12];
      const vy = vm[1] * wx + vm[5] * wy + vm[9] * wz + vm[13];
      const vz = vm[2] * wx + vm[6] * wy + vm[10] * wz + vm[14];
      if (vz > -1.5 || vz < -700) return false;
      const cw = pm[3] * vx + pm[7] * vy + pm[11] * vz + pm[15];
      const invW = 1 / cw;
      out[0] = ((pm[0] * vx + pm[4] * vy + pm[8] * vz + pm[12]) * invW * 0.5 + 0.5) * w;
      out[1] = (-(pm[1] * vx + pm[5] * vy + pm[9] * vz + pm[13]) * invW * 0.5 + 0.5) * h;
      out[2] = -vz;
      return true;
    };

    const s0 = [0, 0, 0], s1 = [0, 0, 0], s2 = [0, 0, 0], s3 = [0, 0, 0];

    const submitWorldQuad = (ax, ay, az, bx, by, bz, cxp, cyp, czp, dx, dy, dz, r, g, b, spec, bias, cull, unlit) => {
      const mx = (ax + bx + cxp + dx) * 0.25;
      const my = (ay + by + cyp + dy) * 0.25;
      const mz = (az + bz + czp + dz) * 0.25;
      const vxCam = camX - mx;
      const vyCam = camY - my;
      const vzCam = camZ - mz;
      const distSq = vxCam * vxCam + vyCam * vyCam + vzCam * vzCam;
      if (distSq > 700 * 700) return;

      const e1x = bx - ax, e1y = by - ay, e1z = bz - az;
      const e2x = dx - ax, e2y = dy - ay, e2z = dz - az;
      let nx = e1y * e2z - e1z * e2y;
      let ny = e1z * e2x - e1x * e2z;
      let nz = e1x * e2y - e1y * e2x;

      if (cull && (nx * vxCam + ny * vyCam + nz * vzCam) <= 0) return;

      if (!projPt(ax, ay, az, s0)) return;
      if (!projPt(bx, by, bz, s1)) return;
      if (!projPt(cxp, cyp, czp, s2)) return;
      if (!projPt(dx, dy, dz, s3)) return;

      // Quick 2D viewport bounding check
      if (
        (s0[0] < -80 && s1[0] < -80 && s2[0] < -80 && s3[0] < -80) ||
        (s0[0] > w + 80 && s1[0] > w + 80 && s2[0] > w + 80 && s3[0] > w + 80) ||
        (s0[1] < -80 && s1[1] < -80 && s2[1] < -80 && s3[1] < -80) ||
        (s0[1] > h + 80 && s1[1] > h + 80 && s2[1] > h + 80 && s3[1] > h + 80)
      ) {
        return;
      }

      const depth = (s0[2] + s1[2] + s2[2] + s3[2]) * 0.25;
      let cr = r, cg = g, cb = b;
      if (!unlit) {
        const nl = Math.hypot(nx, ny, nz) || 1;
        nx /= nl; ny /= nl; nz /= nl;
        if (nx * vxCam + ny * vyCam + nz * vzCam < 0) {
          nx = -nx; ny = -ny; nz = -nz;
        }
        const ndotl = Math.max(0, nx * SUN_X + ny * SUN_Y + nz * SUN_Z);
        const hemi = 0.65 + 0.14 * (ny * 0.5 + 0.5);
        const diff = hemi + 0.30 * ndotl;

        let specAdd = 0;
        if (spec > 0) {
          const invD = 1 / (Math.sqrt(distSq) || 1);
          let hx = SUN_X + vxCam * invD;
          let hy = SUN_Y + vyCam * invD;
          let hz = SUN_Z + vzCam * invD;
          const hl = Math.hypot(hx, hy, hz) || 1;
          hx /= hl; hy /= hl; hz /= hl;
          const ndoth = Math.max(0, nx * hx + ny * hy + nz * hz);
          specAdd = spec * Math.pow(ndoth, 22) * 255;
        }

        cr = Math.min(255, r * diff + specAdd);
        cg = Math.min(255, g * diff + specAdd);
        cb = Math.min(255, b * diff + specAdd);
      }

      if (depth > 160) {
        const fogF = Math.min(1, (depth - 160) / 520);
        cr += (FOG_R - cr) * fogF;
        cg += (FOG_G - cg) * fogF;
        cb += (FOG_B - cb) * fogF;
      }

      const color = `rgb(${cr | 0},${cg | 0},${cb | 0})`;
      emitQuad(depth + bias, color, s0[0], s0[1], s1[0], s1[1], s2[0], s2[1], s3[0], s3[1]);
    };

    poolLen = 0;

    // 1. Static piers, caps, and architectural portals
    for (let qIdx = 0; qIdx < staticQuads.length; qIdx++) {
      const q = staticQuads[qIdx];
      submitWorldQuad(
        q.p0[0], q.p0[1], q.p0[2],
        q.p1[0], q.p1[1], q.p1[2],
        q.p2[0], q.p2[1], q.p2[2],
        q.p3[0], q.p3[1], q.p3[2],
        q.r, q.g, q.b, q.spec, q.bias, q.cull, false
      );
    }

    // 2. Banked 3D viaduct beam, parapet stripes, rails, and foreground sleepers (adaptive LOD)
    const { N, P, U, S } = track;
    let idx = 0;
    while (idx < N) {
      const pA = P[idx];
      const dCam = Math.hypot(pA.x - camX, pA.y - camY, pA.z - camZ);
      const step = dCam < 185 ? 3 : dCam < 420 ? 6 : 12;
      const nextIdx = idx + step;
      const i1 = nextIdx >= N ? 0 : nextIdx;
      const actualStep = nextIdx >= N ? (N - idx) : step;

      if (dCam < 700 && actualStep > 0) {
        const pB = P[i1];
        const sA = S[idx], uA = U[idx];
        const sB = S[i1], uB = U[i1];

        for (let seg = 0; seg < deckProfile.length; seg++) {
          const pr = deckProfile[seg];
          const a0x = pA.x + sA.x * pr[0] + uA.x * pr[1];
          const a0y = pA.y + sA.y * pr[0] + uA.y * pr[1];
          const a0z = pA.z + sA.z * pr[0] + uA.z * pr[1];

          const a1x = pA.x + sA.x * pr[2] + uA.x * pr[3];
          const a1y = pA.y + sA.y * pr[2] + uA.y * pr[3];
          const a1z = pA.z + sA.z * pr[2] + uA.z * pr[3];

          const b1x = pB.x + sB.x * pr[2] + uB.x * pr[3];
          const b1y = pB.y + sB.y * pr[2] + uB.y * pr[3];
          const b1z = pB.z + sB.z * pr[2] + uB.z * pr[3];

          const b0x = pB.x + sB.x * pr[0] + uB.x * pr[1];
          const b0y = pB.y + sB.y * pr[0] + uB.y * pr[1];
          const b0z = pB.z + sB.z * pr[0] + uB.z * pr[1];

          // (a1 - a0) x (b0 - a0) = (+S) x (+T) = +U outward!
          submitWorldQuad(
            a0x, a0y, a0z,
            a1x, a1y, a1z,
            b1x, b1y, b1z,
            b0x, b0y, b0z,
            pr[4], pr[5], pr[6], 0.04, pr[7], true, false
          );
        }

        // Foreground sleepers every 3 units
        if (dCam < 200) {
          const slA = 0.22;
          const tAx = (pB.x - pA.x) * 0.22;
          const tAy = (pB.y - pA.y) * 0.22;
          const tAz = (pB.z - pA.z) * 0.22;
          const cxS = pA.x + uA.x * slA;
          const cyS = pA.y + uA.y * slA;
          const czS = pA.z + uA.z * slA;
          submitWorldQuad(
            cxS - sA.x * 1.25, cyS - sA.y * 1.25, czS - sA.z * 1.25,
            cxS + sA.x * 1.25, cyS + sA.y * 1.25, czS + sA.z * 1.25,
            cxS + sA.x * 1.25 + tAx, cyS + sA.y * 1.25 + tAy, czS + sA.z * 1.25 + tAz,
            cxS - sA.x * 1.25 + tAx, cyS - sA.y * 1.25 + tAy, czS - sA.z * 1.25 + tAz,
            122, 120, 127, 0, -0.15, true, false
          );
        }
      }

      if (nextIdx >= N) break;
      idx = nextIdx;
    }

    // 3. 4-car articulated 3D bullet train
    for (let cIdx = 0; cIdx < cars.length; cIdx++) {
      const car = cars[cIdx];
      const me = car.group.matrix.elements;
      const qs = car.quads;
      for (let qIdx = 0; qIdx < qs.length; qIdx++) {
        const q = qs[qIdx];
        const l0 = q.p0, l1 = q.p1, l2 = q.p2, l3 = q.p3;
        const ax = me[0] * l0[0] + me[4] * l0[1] + me[8] * l0[2] + me[12];
        const ay = me[1] * l0[0] + me[5] * l0[1] + me[9] * l0[2] + me[13];
        const az = me[2] * l0[0] + me[6] * l0[1] + me[10] * l0[2] + me[14];

        const bx = me[0] * l1[0] + me[4] * l1[1] + me[8] * l1[2] + me[12];
        const by = me[1] * l1[0] + me[5] * l1[1] + me[9] * l1[2] + me[13];
        const bz = me[2] * l1[0] + me[6] * l1[1] + me[10] * l1[2] + me[14];

        const cxp = me[0] * l2[0] + me[4] * l2[1] + me[8] * l2[2] + me[12];
        const cyp = me[1] * l2[0] + me[5] * l2[1] + me[9] * l2[2] + me[13];
        const czp = me[2] * l2[0] + me[6] * l2[1] + me[10] * l2[2] + me[14];

        const dx = me[0] * l3[0] + me[4] * l3[1] + me[8] * l3[2] + me[12];
        const dy = me[1] * l3[0] + me[5] * l3[1] + me[9] * l3[2] + me[13];
        const dz = me[2] * l3[0] + me[6] * l3[1] + me[10] * l3[2] + me[14];

        submitWorldQuad(ax, ay, az, bx, by, bz, cxp, cyp, czp, dx, dy, dz, q.r, q.g, q.b, q.spec, q.bias, q.cull, q.unlit);
      }
    }

    // Depth sort back-to-front
    const active = pool.slice(0, poolLen);
    active.sort((a, b) => b.depth - a.depth);

    ctx.save();
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);

    // Subtle studio floor horizon wash + sun-projected soft ground shadow under the viaduct
    const floorGrad = ctx.createRadialGradient(w * 0.5, h * 0.86, 20, w * 0.5, h * 0.86, Math.max(w, h) * 0.65);
    floorGrad.addColorStop(0, 'rgba(226, 222, 226, 0.55)');
    floorGrad.addColorStop(1, 'rgba(244, 243, 245, 0)');
    ctx.fillStyle = floorGrad;
    ctx.fillRect(0, 0, w, h);

    // Soft projected ground shadow ribbon on y = 0
    ctx.fillStyle = 'rgba(34, 28, 36, 0.065)';
    const shStep = 8;
    for (let i = 0; i < N; i += shStep) {
      const i1 = (i + shStep) % N;
      const pA = P[i], pB = P[i1];
      if (Math.hypot(pA.x - camX, pA.z - camZ) > 460) continue;
      const sA = S[i], sB = S[i1];
      const oxA = -pA.y * 0.58, ozA = -pA.y * 0.375;
      const oxB = -pB.y * 0.58, ozB = -pB.y * 0.375;
      if (
        projPt(pA.x - sA.x * 3.6 + oxA, 0.02, pA.z - sA.z * 3.6 + ozA, s0) &&
        projPt(pA.x + sA.x * 3.6 + oxA, 0.02, pA.z + sA.z * 3.6 + ozA, s1) &&
        projPt(pB.x + sB.x * 3.6 + oxB, 0.02, pB.z + sB.z * 3.6 + ozB, s2) &&
        projPt(pB.x - sB.x * 3.6 + oxB, 0.02, pB.z - sB.z * 3.6 + ozB, s3)
      ) {
        ctx.beginPath();
        ctx.moveTo(s0[0], s0[1]);
        ctx.lineTo(s1[0], s1[1]);
        ctx.lineTo(s2[0], s2[1]);
        ctx.lineTo(s3[0], s3[1]);
        ctx.closePath();
        ctx.fill();
      }
    }

    // Rasterize depth-sorted 3D quads with 0.65px same-color seam seal
    ctx.lineJoin = 'round';
    ctx.lineWidth = 0.65;
    for (let i = 0; i < active.length; i++) {
      const q = active[i];
      ctx.fillStyle = q.color;
      ctx.strokeStyle = q.color;
      ctx.beginPath();
      ctx.moveTo(q.x0, q.y0);
      ctx.lineTo(q.x1, q.y1);
      ctx.lineTo(q.x2, q.y2);
      ctx.lineTo(q.x3, q.y3);
      ctx.closePath();
      ctx.fill();
      ctx.stroke();
    }

    ctx.restore();
    rafId = requestAnimationFrame(frame);
  };
  rafId = requestAnimationFrame(frame);

  return () => {
    if (stopped) return;
    stopped = true;
    if (rafId) cancelAnimationFrame(rafId);
    detach();
    window.removeEventListener('resize', resize);
    if (ro) ro.disconnect();
  };
}
