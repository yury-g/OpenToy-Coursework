/* SPDX-License-Identifier: MIT */
(() => {
  'use strict';

  const W = 800;
  const H = 480;
  const RAIL_W = 80;
  const VP_X = 80;
  const VP_W = 640;

  const COLORS = {
    paperWhite: '#f2eee0',
    paperInk: '#161a1e',
    eyesBg: '#0c1016',
    eyesWhite: '#eaf4ee',
    railBg: '#181c22',
    railPanel: '#2a303a',
    railActive: '#e4ae36',
    railAccent: '#52b292',
    railWarn: '#d65c42',
    railBorder: '#546070',
    railText: '#eef2f8',
    pickerBg: '#10141a',
    pickerCard: '#222a34',
    pickerSel: '#38564e',
    pickerBorder: '#8cc4ae',
  };

  const APPS = [
    { id: 'roadchase', label: 'ROADCHASE', sub: '640X480 TOP-DOWN CHASE', note: 'PLAYABLE TOUCH + AF ASSIST' },
    { id: 'eyes1', label: 'EYES 1', sub: 'ANIMATRONIC COMPANION', note: 'TOUCH GAZE + POKE + PERS' },
    { id: 'dither', label: 'DITHER', sub: 'ORDERED & ERR-DIFFUSE', note: 'LEFT/RIGHT + TAP PAUSE' },
    { id: 'vibes', label: 'VIBES', sub: 'PROCEDURAL DITHER LAB', note: 'LIVE SHADER + TAP PAUSE' },
    { id: 'delsarte', label: 'DELSARTE', sub: 'NATIVE 800X480 PLATE', note: '3X3 GAZE + 1.2S PROVENANCE' },
  ];

  const SPECIALS = ['MG', 'OIL', 'SMOKE', 'MISSILE'];
  const MODES = ['CREATIVE', 'AUTO', 'NORMAL'];
  const DELSARTE_ANCHORS = [
    [-0.55, -0.45], [0.0, -0.52], [0.55, -0.45],
    [-0.65, 0.0],  [0.0, 0.0],   [0.65, 0.0],
    [-0.55, 0.48], [0.0, 0.55],  [0.55, 0.48],
  ];
  const CLOCKWISE_ORDER = [4, 1, 2, 5, 8, 7, 6, 3, 0, 1];

  const canvas = document.getElementById('ws7-canvas');
  const ctx = canvas.getContext('2d');
  const btnApps = document.getElementById('btn-apps');
  const btnPause = document.getElementById('btn-pause');
  const btnAf = document.getElementById('btn-af');
  const btnHud = document.getElementById('btn-hud');
  const btnReset = document.getElementById('btn-reset');
  const summaryEl = document.getElementById('state-summary');

  const ditherBuf = document.createElement('canvas');
  ditherBuf.width = 200;
  ditherBuf.height = 150;
  const ditherCtx = ditherBuf.getContext('2d');
  const ditherImg = ditherCtx.createImageData(200, 150);

  const BAYER4 = [
    [0, 8, 2, 10],
    [12, 4, 14, 6],
    [3, 11, 1, 9],
    [15, 7, 13, 5],
  ];

  const keysDown = new Set();
  let pointerDown = false;
  let pointerX = -1;
  let pointerY = -1;
  let pointerDownAtMs = 0;

  let state = null;

  function makeInitialState(nowMs) {
    return {
      activeApp: 0,
      pickerOpen: false,
      overlayVisible: false,
      autoFireAssist: true,
      simFps: 30,
      fpsCount: 0,
      fpsWindowStartMs: nowMs,
      lastTickMs: nowMs,
      rc: {
        state: 'PLAY', // PLAY, PAUSE, OVER
        modeIdx: 0,    // CREATIVE, AUTO, NORMAL
        score: 0,
        bestScore: 0,
        dist: 0,
        fuel: 100,
        lives: 3,
        playerB: 0.1,  // -3..4
        speed: 5.5,
        weaponIdx: 1,
        fireCooldown: 0,
        specialCooldown: 0,
        spawnCooldown: 0.6,
        camA: 0,
        bullets: [],
        enemies: [
          { kind: 'CIV', a: 18, b: -1.4, va: 3.1, hp: 2, spin: 0 },
          { kind: 'RAMMER', a: 30, b: 1.8, va: 3.8, hp: 2, spin: 0 },
        ],
        particles: [],
      },
      eyes: {
        tx: 0,
        ty: 0,
        x: 0,
        y: 0,
        blinkUntil: 0,
        nextBlinkAt: nowMs + 2200,
        persIdx: 0,
      },
      dither: {
        sceneIdx: 0,
        algoIdx: 0,
        playing: true,
        phase: 0,
      },
      vibes: {
        sceneIdx: 0,
        algoIdx: 0,
        playing: true,
        phase: 0,
      },
      delsarte: {
        stepIdx: 0,
        gazeIdx: 4,
        lastStepMs: nowMs,
        manualHoldUntilMs: 0,
        provenance: false,
        curX: 0,
        curY: 0,
        startX: 0,
        startY: 0,
        targetX: 0,
        targetY: 0,
        animStartMs: nowMs,
        animDurMs: 1,
      },
    };
  }

  function resetAll() {
    state = makeInitialState(performance.now());
    syncDomButtons();
  }

  function syncDomButtons() {
    btnAf.setAttribute('aria-pressed', state.autoFireAssist ? 'true' : 'false');
    btnAf.textContent = `AF ASSIST: ${state.autoFireAssist ? 'ON' : 'OFF'}`;
    btnHud.setAttribute('aria-pressed', state.overlayVisible ? 'true' : 'false');
    btnHud.textContent = `HUD OVERLAY: ${state.overlayVisible ? 'ON' : 'OFF'}`;
    const appName = APPS[state.activeApp].label;
    const subState = state.pickerOpen ? 'PICKER' : (state.activeApp === 0 ? `ST_${state.rc.state}` : 'ACTIVE');
    summaryEl.textContent = `APP: ${appName} · ${subState} · SIM ${state.simFps} FB/S`;
    canvas.dataset.activeApp = APPS[state.activeApp].id;
    canvas.dataset.pickerOpen = state.pickerOpen ? '1' : '0';
    canvas.dataset.rcState = state.rc.state;
    canvas.dataset.rcScore = String(Math.floor(state.rc.score));
    canvas.dataset.overlayVisible = state.overlayVisible ? '1' : '0';
  }

  function togglePause() {
    if (state.activeApp === 0 && !state.pickerOpen) {
      if (state.rc.state === 'PLAY') state.rc.state = 'PAUSE';
      else if (state.rc.state === 'PAUSE') state.rc.state = 'PLAY';
      else if (state.rc.state === 'OVER') {
        const best = state.rc.bestScore;
        const modeIdx = state.rc.modeIdx;
        state.rc = makeInitialState(performance.now()).rc;
        state.rc.bestScore = best;
        state.rc.modeIdx = modeIdx;
      }
      syncDomButtons();
    }
  }

  function triggerDelsarteGaze(cellIdx, nowMs, isManual) {
    const [tx, ty] = DELSARTE_ANCHORS[cellIdx];
    state.delsarte.gazeIdx = cellIdx;
    state.delsarte.startX = state.delsarte.curX;
    state.delsarte.startY = state.delsarte.curY;
    state.delsarte.targetX = tx;
    state.delsarte.targetY = ty;
    state.delsarte.animStartMs = nowMs;
    state.delsarte.animDurMs = isManual ? 120 : 480;
    if (isManual) {
      state.delsarte.manualHoldUntilMs = nowMs + 4000;
    }
  }

  function handleCanvasTap(x, y, nowMs) {
    if (state.pickerOpen) {
      if (x >= 260 && x < 540 && y >= 404 && y < 454) {
        state.pickerOpen = false;
        syncDomButtons();
        return;
      }
      if (x >= 600 && x < 760 && y >= 404 && y < 454) {
        state.overlayVisible = !state.overlayVisible;
        syncDomButtons();
        return;
      }
      for (let i = 0; i < APPS.length; i += 1) {
        const row = Math.floor(i / 3);
        const col = i % 3;
        const cx = 44 + col * 244;
        const cy = 88 + row * 144;
        if (x >= cx && x < cx + 224 && y >= cy && y < cy + 124) {
          state.activeApp = i;
          state.pickerOpen = false;
          syncDomButtons();
          return;
        }
      }
      return;
    }

    if (x < RAIL_W && y < (state.activeApp === 4 && !state.overlayVisible ? 40 : 64)) {
      state.pickerOpen = true;
      syncDomButtons();
      return;
    }
    if ((state.activeApp === 0 || state.overlayVisible) && x >= W - RAIL_W && y < 64) {
      state.overlayVisible = !state.overlayVisible;
      syncDomButtons();
      return;
    }

    if (state.activeApp === 0) {
      if (x < RAIL_W && y < 132) {
        togglePause();
      } else if (x >= W - RAIL_W) {
        if (y < 136) state.rc.modeIdx = (state.rc.modeIdx + 1) % MODES.length;
        else if (y < 208) state.autoFireAssist = !state.autoFireAssist;
        else if (y < 280) state.rc.weaponIdx = 1 + (state.rc.weaponIdx % 3);
        else if (y < 376) triggerSpecial();
      } else if (x >= VP_X && x < VP_X + VP_W && state.rc.state !== 'PLAY') {
        togglePause();
      }
      syncDomButtons();
      return;
    }

    if (state.activeApp === 1) {
      if (x >= W - RAIL_W && y >= 408) {
        state.eyes.persIdx = (state.eyes.persIdx + 1) % 3;
      } else if (x >= VP_X && x < VP_X + VP_W) {
        state.eyes.blinkUntil = nowMs + 160;
      }
      syncDomButtons();
      return;
    }

    if (state.activeApp === 2 || state.activeApp === 3) {
      const tgt = state.activeApp === 2 ? state.dither : state.vibes;
      if (x < RAIL_W && y >= 96) tgt.algoIdx = (tgt.algoIdx + 1) % 2;
      else if (x >= W - RAIL_W && y >= 96) tgt.sceneIdx = (tgt.sceneIdx + 1) % 6;
      else if (x >= VP_X && x < VP_X + VP_W) tgt.playing = !tgt.playing;
      syncDomButtons();
      return;
    }

    if (state.activeApp === 4) {
      if (state.delsarte.provenance) {
        state.delsarte.provenance = false;
      } else {
        const col = Math.max(0, Math.min(2, Math.floor((x * 3) / W)));
        const row = Math.max(0, Math.min(2, Math.floor((y * 3) / H)));
        triggerDelsarteGaze(row * 3 + col, nowMs, true);
      }
      syncDomButtons();
    }
  }

  function triggerSpecial() {
    if (state.rc.state !== 'PLAY' || state.rc.specialCooldown > 0) return;
    state.rc.specialCooldown = 0.4;
    if (state.rc.weaponIdx === 3) {
      state.rc.bullets.push({ a: 2.2, b: state.rc.playerB, va: 18, missile: true });
    } else {
      state.rc.particles.push({ a: 0.4, b: state.rc.playerB, ttl: 0.8, kind: SPECIALS[state.rc.weaponIdx] });
    }
  }

  function stepRoadChase(dt) {
    const rc = state.rc;
    if (rc.state !== 'PLAY') return;

    let steerX = 0;
    let speedY = 0;
    let fireDown = state.autoFireAssist && rc.modeIdx !== 1;

    if (keysDown.has('ArrowLeft') || keysDown.has('KeyA')) steerX -= 1;
    if (keysDown.has('ArrowRight') || keysDown.has('KeyD')) steerX += 1;
    if (keysDown.has('ArrowUp') || keysDown.has('KeyW')) speedY += 1;
    if (keysDown.has('ArrowDown') || keysDown.has('KeyS')) speedY -= 1;
    if (keysDown.has('Space')) fireDown = true;

    if (pointerDown && !state.pickerOpen) {
      if (pointerX < RAIL_W) {
        if (pointerY >= 134 && pointerY < 326) {
          steerX = Math.max(-1, Math.min(1, (pointerX - 40) / 32));
          speedY = Math.max(-1, Math.min(1, (230 - pointerY) / 84));
        } else if (pointerY >= 330 && pointerY < 402) steerX = -1;
        else if (pointerY >= 404) steerX = 1;
      } else if (pointerX >= W - RAIL_W && pointerY >= 372) {
        fireDown = true;
      } else if (pointerX >= VP_X && pointerX < VP_X + VP_W) {
        const frac = (pointerX - VP_X) / VP_W;
        const targetB = -3.0 + frac * 7.0;
        steerX = Math.max(-1, Math.min(1, (targetB - rc.playerB) * 1.4));
      }
    }

    if (rc.modeIdx === 1) {
      // Simulated AUTO demo steering
      steerX = Math.sin(rc.camA * 0.11) * 0.7;
      fireDown = true;
    }

    rc.speed = Math.max(2.2, Math.min(9.0, rc.speed + speedY * 4.5 * dt + (5.5 - rc.speed) * 0.5 * dt));
    rc.playerB = Math.max(-2.7, Math.min(3.7, rc.playerB + steerX * 4.4 * dt));
    rc.camA += rc.speed * dt;
    rc.dist += rc.speed * dt * 10;
    rc.score += rc.speed * dt * 4.5;
    if (rc.score > rc.bestScore) rc.bestScore = rc.score;

    rc.fireCooldown = Math.max(0, rc.fireCooldown - dt);
    rc.specialCooldown = Math.max(0, rc.specialCooldown - dt);
    if (fireDown && rc.fireCooldown <= 0) {
      rc.fireCooldown = 0.14;
      rc.bullets.push({ a: 2.0, b: rc.playerB, va: 20, missile: false });
    }

    rc.spawnCooldown -= dt;
    if (rc.spawnCooldown <= 0 && rc.enemies.length < 8) {
      rc.spawnCooldown = 0.85;
      const lane = -2.2 + ((Math.floor(rc.camA * 7) % 6) * 0.9);
      const kind = (Math.floor(rc.camA) % 3 === 0) ? 'RAMMER' : 'CIV';
      rc.enemies.push({ kind, a: 36, b: lane, va: kind === 'RAMMER' ? 4.2 : 3.0, hp: 2, spin: 0 });
    }

    for (let i = rc.bullets.length - 1; i >= 0; i -= 1) {
      const b = rc.bullets[i];
      b.a += b.va * dt;
      if (b.a > 40) rc.bullets.splice(i, 1);
    }

    for (let i = rc.enemies.length - 1; i >= 0; i -= 1) {
      const e = rc.enemies[i];
      e.a += (e.va - rc.speed) * dt;
      if (e.kind === 'RAMMER' && e.a < 18 && e.a > 1) {
        e.b += Math.sign(rc.playerB - e.b) * 1.1 * dt;
      }
      for (let bi = rc.bullets.length - 1; bi >= 0; bi -= 1) {
        const bul = rc.bullets[bi];
        if (Math.abs(bul.a - e.a) < 2.0 && Math.abs(bul.b - e.b) < 0.75) {
          rc.bullets.splice(bi, 1);
          e.hp -= bul.missile ? 3 : 1;
          if (e.hp <= 0) {
            rc.score += 100;
            rc.particles.push({ a: e.a, b: e.b, ttl: 0.45, kind: 'BOOM' });
            rc.enemies.splice(i, 1);
            break;
          }
        }
      }
      if (e.hp > 0 && Math.abs(e.a - 0.5) < 1.8 && Math.abs(e.b - rc.playerB) < 0.85) {
        if (rc.modeIdx === 2) {
          rc.lives -= 1;
          if (rc.lives <= 0) rc.state = 'OVER';
        }
        rc.particles.push({ a: e.a, b: e.b, ttl: 0.45, kind: 'BUMP' });
        rc.enemies.splice(i, 1);
      } else if (e.a < -8 || e.a > 45) {
        rc.enemies.splice(i, 1);
      }
    }

    for (let i = rc.particles.length - 1; i >= 0; i -= 1) {
      rc.particles[i].ttl -= dt;
      if (rc.particles[i].ttl <= 0) rc.particles.splice(i, 1);
    }
  }

  function stepSimulation(nowMs) {
    const dt = Math.min(0.05, Math.max(0.001, (nowMs - state.lastTickMs) / 1000));
    state.lastTickMs = nowMs;

    if (!state.pickerOpen) {
      if (state.activeApp === 0) {
        stepRoadChase(dt);
      } else if (state.activeApp === 1) {
        if (pointerDown && pointerX >= VP_X && pointerX < VP_X + VP_W) {
          state.eyes.tx = ((pointerX - 400) / 300);
          state.eyes.ty = ((pointerY - 240) / 220);
        } else {
          state.eyes.tx = Math.sin(nowMs * 0.0011) * 0.55;
          state.eyes.ty = Math.cos(nowMs * 0.0007) * 0.3;
        }
        state.eyes.x += (state.eyes.tx - state.eyes.x) * Math.min(1, dt * 10);
        state.eyes.y += (state.eyes.ty - state.eyes.y) * Math.min(1, dt * 10);
        if (nowMs > state.eyes.nextBlinkAt) {
          state.eyes.blinkUntil = nowMs + 150;
          state.eyes.nextBlinkAt = nowMs + 3400;
        }
      } else if (state.activeApp === 2 && state.dither.playing) {
        state.dither.phase += dt;
      } else if (state.activeApp === 3 && state.vibes.playing) {
        state.vibes.phase += dt;
      } else if (state.activeApp === 4) {
        if (pointerDown && !state.delsarte.provenance && (nowMs - pointerDownAtMs) >= 1200) {
          state.delsarte.provenance = true;
          pointerDown = false;
        }
        if (!state.delsarte.provenance && nowMs >= state.delsarte.manualHoldUntilMs &&
            (nowMs - state.delsarte.lastStepMs) >= 2200) {
          state.delsarte.stepIdx = (state.delsarte.stepIdx + 1) % CLOCKWISE_ORDER.length;
          state.delsarte.lastStepMs = nowMs;
          triggerDelsarteGaze(CLOCKWISE_ORDER[state.delsarte.stepIdx], nowMs, false);
        }
        const u = Math.min(1, (nowMs - state.delsarte.animStartMs) / Math.max(1, state.delsarte.animDurMs));
        const ease = 1 - Math.pow(1 - u, 3);
        state.delsarte.curX = state.delsarte.startX + (state.delsarte.targetX - state.delsarte.startX) * ease;
        state.delsarte.curY = state.delsarte.startY + (state.delsarte.targetY - state.delsarte.startY) * ease;
      }
    }

    state.fpsCount += 1;
    if (nowMs - state.fpsWindowStartMs >= 1000) {
      state.simFps = Math.round((state.fpsCount * 1000) / (nowMs - state.fpsWindowStartMs));
      state.fpsCount = 0;
      state.fpsWindowStartMs = nowMs;
      syncDomButtons();
    }
  }

  function drawRailBtn(x, y, w, h, line1, line2, bg) {
    ctx.fillStyle = bg;
    ctx.fillRect(x, y, w, h);
    ctx.strokeStyle = COLORS.railBorder;
    ctx.lineWidth = 2;
    ctx.strokeRect(x + 1, y + 1, w - 2, h - 2);
    ctx.fillStyle = COLORS.railText;
    ctx.font = 'bold 12px monospace';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    if (line2) {
      ctx.fillText(line1, x + w / 2, y + h / 2 - 8);
      ctx.fillStyle = '#d4e2ec';
      ctx.fillText(line2, x + w / 2, y + h / 2 + 10);
    } else {
      ctx.fillText(line1, x + w / 2, y + h / 2);
    }
  }

  function drawHaloLabel(text, x, y, align = 'left', fg = COLORS.paperInk, halo = '#f8f6ee') {
    ctx.font = 'bold 13px monospace';
    ctx.textAlign = align;
    ctx.textBaseline = 'top';
    ctx.lineWidth = 4;
    ctx.strokeStyle = halo;
    ctx.strokeText(text, x, y);
    ctx.fillStyle = fg;
    ctx.fillText(text, x, y);
  }

  function drawRoadChaseView() {
    const rc = state.rc;
    ctx.fillStyle = COLORS.paperWhite;
    ctx.fillRect(VP_X, 0, VP_W, H);

    // Road boundaries + lane dashes
    const roadLeft = VP_X + 120;
    const roadRight = VP_X + VP_W - 120;
    ctx.fillStyle = COLORS.paperInk;
    const off = (rc.camA * 28) % 64;
    for (let y = -64; y < H + 64; y += 64) {
      ctx.fillRect(roadLeft - 8, y + off, 8, 36);
      ctx.fillRect(roadRight, y + off, 8, 36);
      for (let lane = 1; lane <= 2; lane += 1) {
        const lx = roadLeft + ((roadRight - roadLeft) * lane) / 3;
        ctx.fillRect(lx - 2, y + off, 4, 28);
      }
      // Roadside trees
      ctx.strokeStyle = COLORS.paperInk;
      ctx.lineWidth = 2;
      ctx.beginPath();
      ctx.arc(VP_X + 58, y + off + 18, 13, 0, Math.PI * 2);
      ctx.arc(VP_X + VP_W - 58, y + off + 40, 13, 0, Math.PI * 2);
      ctx.stroke();
    }

    const bToX = (b) => roadLeft + ((b + 3.0) / 7.0) * (roadRight - roadLeft);
    const aToY = (a) => 380 - a * 11;

    // Bullets & enemies
    ctx.fillStyle = COLORS.paperInk;
    for (const bul of rc.bullets) {
      ctx.fillRect(bToX(bul.b) - 2, aToY(bul.a), 4, bul.missile ? 14 : 9);
    }
    for (const e of rc.enemies) {
      const ex = bToX(e.b);
      const ey = aToY(e.a);
      ctx.fillStyle = e.kind === 'RAMMER' ? '#161a1e' : '#f2eee0';
      ctx.fillRect(ex - 14, ey - 22, 28, 44);
      ctx.strokeStyle = COLORS.paperInk;
      ctx.lineWidth = 3;
      ctx.strokeRect(ex - 14, ey - 22, 28, 44);
    }

    // Player car
    const px = bToX(rc.playerB);
    const py = aToY(0);
    ctx.fillStyle = '#ffffff';
    ctx.fillRect(px - 16, py - 24, 32, 48);
    ctx.strokeStyle = COLORS.paperInk;
    ctx.lineWidth = 3;
    ctx.strokeRect(px - 16, py - 24, 32, 48);
    ctx.fillRect(px - 10, py - 10, 20, 14);

    // Particles
    for (const p of rc.particles) {
      ctx.beginPath();
      ctx.arc(bToX(p.b), aToY(p.a), (0.6 - p.ttl) * 28, 0, Math.PI * 2);
      ctx.stroke();
    }

    // Playfield HUD inside 640x480
    ctx.fillStyle = COLORS.paperInk;
    ctx.font = 'bold 16px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(`SCR:${String(Math.floor(rc.score)).padStart(6, '0')} ${MODES[rc.modeIdx]}`, VP_X + 14, 32);

    if (rc.state === 'PAUSE') {
      ctx.fillStyle = 'rgba(16, 20, 26, 0.85)';
      ctx.fillRect(VP_X + 170, 180, 300, 110);
      ctx.strokeStyle = COLORS.pickerBorder;
      ctx.strokeRect(VP_X + 170, 180, 300, 110);
      ctx.fillStyle = COLORS.railText;
      ctx.textAlign = 'center';
      ctx.font = 'bold 24px monospace';
      ctx.fillText('PAUSED', VP_X + 320, 224);
      ctx.font = 'bold 13px monospace';
      ctx.fillText('TAP PAUSE OR PLAYFIELD TO RESUME', VP_X + 320, 258);
    }

    // Left & right touch rails
    ctx.fillStyle = COLORS.railBg;
    ctx.fillRect(0, 0, RAIL_W, H);
    ctx.fillRect(W - RAIL_W, 0, RAIL_W, H);
    drawRailBtn(0, 0, RAIL_W, 64, 'APPS', null, COLORS.railPanel);
    drawRailBtn(0, 66, RAIL_W, 66, rc.state === 'PAUSE' ? 'PLAY' : 'PAUSE', null,
                rc.state === 'PAUSE' ? COLORS.railActive : COLORS.railPanel);
    drawRailBtn(0, 134, RAIL_W, 192, 'STEER', 'PAD', COLORS.railPanel);
    drawRailBtn(0, 330, RAIL_W, 72, '<<', 'LEFT', COLORS.railPanel);
    drawRailBtn(0, 404, RAIL_W, 74, '>>', 'RIGHT', COLORS.railPanel);

    const rx = W - RAIL_W;
    drawRailBtn(rx, 0, RAIL_W, 64, 'HUD', state.overlayVisible ? 'ON' : 'OFF', COLORS.railPanel);
    drawRailBtn(rx, 66, RAIL_W, 68, 'MODE', MODES[rc.modeIdx].slice(0, 4), COLORS.railAccent);
    drawRailBtn(rx, 136, RAIL_W, 68, 'AF', state.autoFireAssist ? 'ON' : 'OFF',
                state.autoFireAssist ? COLORS.railAccent : COLORS.railPanel);
    drawRailBtn(rx, 206, RAIL_W, 70, 'WPN', SPECIALS[rc.weaponIdx], COLORS.railPanel);
    drawRailBtn(rx, 278, RAIL_W, 92, 'SPEC', 'GO', COLORS.railPanel);
    drawRailBtn(rx, 372, RAIL_W, 106, 'FIRE', 'MG', COLORS.railWarn);
  }

  function drawDitheredCanvas(isVibes, nowMs) {
    const cfg = isVibes ? state.vibes : state.dither;
    const t = cfg.phase * 2.1;
    const data = ditherImg.data;
    for (let y = 0; y < 150; y += 1) {
      for (let x = 0; x < 200; x += 1) {
        let val = 0;
        const nx = x / 200;
        const ny = y / 150;
        if (isVibes) {
          if (cfg.sceneIdx % 3 === 0) {
            const w = Math.sin(nx * 9 + t) * 0.16 + Math.cos(nx * 4 - t * 0.7) * 0.1;
            val = ny > 0.52 + w ? 0.92 - (ny - 0.5) * 0.4 : 0.12;
          } else if (cfg.sceneIdx % 3 === 1) {
            val = 0.5 + 0.5 * Math.sin(nx * 14 + t) * Math.cos(ny * 11 - t);
          } else {
            const dx = nx - 0.5;
            const dy = ny - 0.5;
            const d = Math.hypot(dx, dy);
            val = 0.5 + 0.5 * Math.sin(d * 28 - t * 3 + Math.atan2(dy, dx) * 3);
          }
        } else {
          const cx = nx - 0.5;
          const cy = ny - 0.5;
          const rings = Math.sin(Math.hypot(cx, cy) * 20 - t * 1.4 + cfg.sceneIdx);
          val = 0.5 + 0.45 * (rings + 0.5 * Math.cos((nx - ny) * 10 + t)) / 1.5;
        }
        const thresh = cfg.algoIdx === 0
          ? (BAYER4[y & 3][x & 3] + 0.5) / 16
          : ((BAYER4[y & 3][x & 3] ^ ((x + y) & 3)) + 0.5) / 16;
        const on = val > thresh;
        const idx = (y * 200 + x) * 4;
        data[idx] = on ? 242 : 22;
        data[idx + 1] = on ? 238 : 26;
        data[idx + 2] = on ? 224 : 30;
        data[idx + 3] = 255;
      }
    }
    ditherCtx.putImageData(ditherImg, 0, 0);
    ctx.fillStyle = COLORS.railBg;
    ctx.fillRect(0, 0, W, H);
    ctx.imageSmoothingEnabled = false;
    ctx.drawImage(ditherBuf, VP_X, 0, VP_W, H);
    drawRailBtn(0, 200, RAIL_W, 88, 'ALG', 'MODE', COLORS.railPanel);
    drawRailBtn(W - RAIL_W, 200, RAIL_W, 88, 'NEXT', 'SCENE', COLORS.railAccent);
  }

  function drawEyes1View(nowMs) {
    ctx.fillStyle = COLORS.railBg;
    ctx.fillRect(0, 0, W, H);
    ctx.fillStyle = COLORS.eyesBg;
    ctx.fillRect(VP_X, 0, VP_W, H);
    const blinking = nowMs < state.eyes.blinkUntil;
    const gx = state.eyes.x * 26;
    const gy = state.eyes.y * 22;
    const h = blinking ? 12 : 138;
    const persLabels = ['CURIOUS', 'HAPPY', 'FOCUSED'];
    for (const ex of [VP_X + 185, VP_X + 455]) {
      ctx.fillStyle = COLORS.eyesWhite;
      ctx.beginPath();
      ctx.roundRect(ex - 68, 240 - h / 2, 136, h, 36);
      ctx.fill();
      if (!blinking) {
        ctx.fillStyle = COLORS.eyesBg;
        ctx.beginPath();
        ctx.arc(ex + gx, 240 + gy, 36, 0, Math.PI * 2);
        ctx.fill();
      }
    }
    drawRailBtn(W - RAIL_W, 408, RAIL_W, 68, 'PERS', persLabels[state.eyes.persIdx], COLORS.railPanel);
  }

  function drawDelsarteView() {
    ctx.fillStyle = COLORS.paperWhite;
    ctx.fillRect(0, 0, W, H);
    if (state.delsarte.provenance) {
      ctx.fillStyle = COLORS.paperInk;
      ctx.textAlign = 'center';
      ctx.font = 'bold 26px serif';
      ctx.fillText('Chart VIII: Attitudes of the Eyeball (1886)', 400, 175);
      ctx.font = '18px serif';
      ctx.fillText('Genevieve Stebbins — Delsarte System of Dramatic Expression', 400, 220);
      ctx.fillText('9 Registered Gaze Anchors · Hold/Tap to Return', 400, 260);
    } else {
      ctx.strokeStyle = COLORS.paperInk;
      ctx.lineWidth = 9;
      ctx.beginPath();
      ctx.moveTo(95, 245);
      ctx.quadraticCurveTo(380, 95, 705, 245);
      ctx.quadraticCurveTo(380, 395, 95, 245);
      ctx.stroke();

      const px = 395 + state.delsarte.curX * 92;
      const py = 245 + state.delsarte.curY * 46;
      for (const r of [76, 62, 48]) {
        ctx.lineWidth = 3;
        ctx.beginPath();
        ctx.arc(px, py, r, 0, Math.PI * 2);
        ctx.stroke();
      }
      ctx.fillStyle = COLORS.paperInk;
      ctx.beginPath();
      ctx.arc(px, py, 26, 0, Math.PI * 2);
      ctx.fill();
    }
  }

  function drawPickerOverlay() {
    ctx.fillStyle = COLORS.pickerBg;
    ctx.fillRect(0, 0, W, H);
    ctx.strokeStyle = COLORS.pickerBorder;
    ctx.lineWidth = 3;
    ctx.strokeRect(8, 8, W - 16, H - 16);

    ctx.fillStyle = COLORS.railText;
    ctx.textAlign = 'left';
    ctx.font = 'bold 20px monospace';
    ctx.fillText('OPENTOY 7 V0.1.0 2026-12-11', 26, 40);
    ctx.textAlign = 'right';
    ctx.fillText('BAT --', W - 26, 40);
    ctx.textAlign = 'left';
    ctx.font = 'bold 13px monospace';
    ctx.fillStyle = COLORS.railAccent;
    ctx.fillText('TOUCH ANY APP CARD TO LAUNCH OR RESUME', 26, 68);

    for (let i = 0; i < APPS.length; i += 1) {
      const row = Math.floor(i / 3);
      const col = i % 3;
      const cx = 44 + col * 244;
      const cy = 88 + row * 144;
      const sel = state.activeApp === i;
      ctx.fillStyle = sel ? COLORS.pickerSel : COLORS.pickerCard;
      ctx.fillRect(cx, cy, 224, 124);
      ctx.strokeStyle = sel ? COLORS.railActive : COLORS.pickerBorder;
      ctx.lineWidth = sel ? 3 : 2;
      ctx.strokeRect(cx, cy, 224, 124);
      ctx.fillStyle = COLORS.railText;
      ctx.font = 'bold 19px monospace';
      ctx.fillText(APPS[i].label, cx + 14, cy + 36);
      ctx.fillStyle = COLORS.railAccent;
      ctx.font = 'bold 11px monospace';
      ctx.fillText(APPS[i].sub, cx + 14, cy + 62);
      ctx.fillStyle = '#dce6ef';
      ctx.fillText(APPS[i].note, cx + 14, cy + 82);
      ctx.fillStyle = sel ? COLORS.railActive : COLORS.railBorder;
      ctx.font = 'bold 13px monospace';
      ctx.fillText(sel ? '> ACTIVE' : 'TAP TO OPEN', cx + 14, cy + 108);
    }

    drawRailBtn(260, 404, 280, 50, 'RESUME APP', null, COLORS.railAccent);
    drawRailBtn(600, 404, 160, 50, 'HUD', state.overlayVisible ? 'ON' : 'OFF', COLORS.railPanel);
  }

  function renderFrame(nowMs) {
    if (state.pickerOpen) {
      drawPickerOverlay();
      return;
    }
    if (state.activeApp === 0) drawRoadChaseView();
    else if (state.activeApp === 1) drawEyes1View(nowMs);
    else if (state.activeApp === 2) drawDitheredCanvas(false, nowMs);
    else if (state.activeApp === 3) drawDitheredCanvas(true, nowMs);
    else drawDelsarteView();

    const edge = state.activeApp === 4;
    if (state.activeApp !== 0) {
      if (state.overlayVisible) {
        drawRailBtn(0, 0, RAIL_W, 52, 'APPS', null, COLORS.railPanel);
        drawRailBtn(W - RAIL_W, 0, RAIL_W, 52, 'HUD', 'ON', COLORS.railPanel);
      } else if (edge) {
        ctx.fillStyle = COLORS.paperWhite;
        ctx.fillRect(6, 6, 56, 24);
        ctx.strokeStyle = COLORS.railBorder;
        ctx.lineWidth = 2;
        ctx.strokeRect(7, 7, 54, 22);
        ctx.fillStyle = COLORS.paperInk;
        ctx.font = 'bold 11px monospace';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        ctx.fillText('APPS', 34, 18);
      } else {
        drawRailBtn(8, 6, 64, 28, 'APPS', null, COLORS.railPanel);
      }
    }

    if (state.overlayVisible) {
      const lx = edge ? 92 : VP_X + 10;
      const rx = edge ? W - 92 : VP_X + VP_W - 10;
      const lightInk = state.activeApp === 1;
      drawHaloLabel(`${APPS[state.activeApp].label} V0.1.0 2026-12-11`, lx, 8, 'left',
                    lightInk ? COLORS.eyesWhite : COLORS.paperInk, lightInk ? '#0e1014' : '#f8f6ee');
      drawHaloLabel('BAT --', rx, 8, 'right',
                    lightInk ? COLORS.eyesWhite : COLORS.paperInk, lightInk ? '#0e1014' : '#f8f6ee');
      drawHaloLabel(`SIM ${state.simFps} FB/S`, rx, H - 24, 'right', COLORS.paperInk, '#f8f6ee');
    }
  }

  function frameLoop(nowMs) {
    stepSimulation(nowMs);
    renderFrame(nowMs);
    requestAnimationFrame(frameLoop);
  }

  function canvasCoords(ev) {
    const rect = canvas.getBoundingClientRect();
    return {
      x: Math.round(((ev.clientX - rect.left) * W) / rect.width),
      y: Math.round(((ev.clientY - rect.top) * H) / rect.height),
    };
  }

  canvas.addEventListener('pointerdown', (ev) => {
    const p = canvasCoords(ev);
    pointerDown = true;
    pointerX = p.x;
    pointerY = p.y;
    pointerDownAtMs = performance.now();
    handleCanvasTap(p.x, p.y, pointerDownAtMs);
  });
  canvas.addEventListener('pointermove', (ev) => {
    if (!pointerDown) return;
    const p = canvasCoords(ev);
    pointerX = p.x;
    pointerY = p.y;
  });
  window.addEventListener('pointerup', () => {
    pointerDown = false;
  });

  window.addEventListener('keydown', (ev) => {
    keysDown.add(ev.code);
    if (ev.code === 'KeyP') togglePause();
    else if (ev.code === 'KeyH') { state.overlayVisible = !state.overlayVisible; syncDomButtons(); }
    else if (ev.code === 'KeyM') { state.pickerOpen = !state.pickerOpen; syncDomButtons(); }
    else if (ev.code === 'KeyQ') { state.rc.weaponIdx = 1 + (state.rc.weaponIdx % 3); syncDomButtons(); }
    else if (ev.code === 'KeyX' || ev.code === 'KeyE') { triggerSpecial(); syncDomButtons(); }
    else if (ev.code === 'Space') ev.preventDefault();
  });
  window.addEventListener('keyup', (ev) => keysDown.delete(ev.code));

  btnApps.addEventListener('click', () => { state.pickerOpen = !state.pickerOpen; syncDomButtons(); });
  btnPause.addEventListener('click', togglePause);
  btnAf.addEventListener('click', () => { state.autoFireAssist = !state.autoFireAssist; syncDomButtons(); });
  btnHud.addEventListener('click', () => { state.overlayVisible = !state.overlayVisible; syncDomButtons(); });
  btnReset.addEventListener('click', resetAll);

  resetAll();
  requestAnimationFrame(frameLoop);
})();
