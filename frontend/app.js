(() => {
  'use strict';

  const SOLVED_FACELETS = 'UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB';

  const FACE_NAMES = {
    U: 'Up',
    R: 'Right',
    F: 'Front',
    D: 'Down',
    L: 'Left',
    B: 'Back',
  };

  const COLOR_NAMES = {
    U: 'White',
    R: 'Red',
    F: 'Green',
    D: 'Yellow',
    L: 'Orange',
    B: 'Blue',
  };

  const NET_FACE_ORDER = ['U', 'L', 'F', 'R', 'B', 'D'];
  const FACE_OFFSET = { U: 0, R: 9, F: 18, D: 27, L: 36, B: 45 };
  const CENTER_INDICES = new Set([4, 13, 22, 31, 40, 49]);

  // Rotation definitions for 3D slice animation (CSS coordinates: +X=Right, +Y=Down, +Z=Front)
  const SLICE_CONFIG = {
    U: { axis: 'y', value: -1, rotAxis: 'Y', deg: -90 },
    D: { axis: 'y', value: 1, rotAxis: 'Y', deg: 90 },
    R: { axis: 'x', value: 1, rotAxis: 'X', deg: 90 },
    L: { axis: 'x', value: -1, rotAxis: 'X', deg: -90 },
    F: { axis: 'z', value: 1, rotAxis: 'Z', deg: 90 },
    B: { axis: 'z', value: -1, rotAxis: 'Z', deg: -90 },
  };

  // Application state
  const state = {
    facelets: SOLVED_FACELETS,
    cameraX: -26,
    cameraY: -36,
    animating: false,
    // Solution playback state
    solutionStartFacelets: SOLVED_FACELETS,
    solutionMoves: [],
    solutionStep: 0,
    playing: false,
    playTimer: null,
  };

  // DOM references
  const els = {
    cubeViewport: document.getElementById('cube-viewport'),
    cubeAssembly: document.getElementById('cube-assembly'),
    scrambleBtn: document.getElementById('scramble-btn'),
    solveBtn: document.getElementById('solve-btn'),
    resetBtn: document.getElementById('reset-btn'),
    solutionMeta: document.getElementById('solution-meta'),
    metaMoves: document.getElementById('meta-moves'),
    metaTime: document.getElementById('meta-time'),
    stepStartBtn: document.getElementById('step-start-btn'),
    stepPrevBtn: document.getElementById('step-prev-btn'),
    playPauseBtn: document.getElementById('play-pause-btn'),
    stepNextBtn: document.getElementById('step-next-btn'),
    stepEndBtn: document.getElementById('step-end-btn'),
    solutionSteps: document.getElementById('solution-steps'),
    solvedBadge: document.getElementById('solved-badge'),
    cubeNet: document.getElementById('cube-net'),
    moveButtons: document.getElementById('move-buttons'),
  };

  // --- Visual 54-facelet move simulation (matches C++ backend exactly) ---
  function cycle4(arr, a, b, c, d) {
    const tmp = arr[d];
    arr[d] = arr[c];
    arr[c] = arr[b];
    arr[b] = arr[a];
    arr[a] = tmp;
  }

  function rotateFaceClockwise(arr, face) {
    const off = FACE_OFFSET[face];
    cycle4(arr, off + 0, off + 2, off + 8, off + 6);
    cycle4(arr, off + 1, off + 5, off + 7, off + 3);
    switch (face) {
      case 'U':
        cycle4(arr, 18, 36, 45, 9);
        cycle4(arr, 19, 37, 46, 10);
        cycle4(arr, 20, 38, 47, 11);
        break;
      case 'R':
        cycle4(arr, 8, 45, 35, 26);
        cycle4(arr, 5, 48, 32, 23);
        cycle4(arr, 2, 51, 29, 20);
        break;
      case 'F':
        cycle4(arr, 6, 9, 29, 44);
        cycle4(arr, 7, 12, 28, 41);
        cycle4(arr, 8, 15, 27, 38);
        break;
      case 'D':
        cycle4(arr, 24, 15, 51, 42);
        cycle4(arr, 25, 16, 52, 43);
        cycle4(arr, 26, 17, 53, 44);
        break;
      case 'L':
        cycle4(arr, 0, 18, 27, 53);
        cycle4(arr, 3, 21, 30, 50);
        cycle4(arr, 6, 24, 33, 47);
        break;
      case 'B':
        cycle4(arr, 2, 36, 33, 17);
        cycle4(arr, 1, 39, 34, 14);
        cycle4(arr, 0, 42, 35, 11);
        break;
    }
  }

  function applyMoveString(facelets, move) {
    const face = move[0];
    const mod = move.slice(1);
    const reps = mod === '2' ? 2 : mod === "'" ? 3 : 1;
    const arr = Array.from(facelets);
    for (let i = 0; i < reps; i += 1) {
      rotateFaceClockwise(arr, face);
    }
    return arr.join('');
  }

  function invertMove(move) {
    const face = move[0];
    const mod = move.slice(1);
    if (mod === '2') return move;
    if (mod === "'") return face;
    return `${face}'`;
  }

  // --- API Helpers ---
  async function apiPost(path, payload) {
    const response = await fetch(path, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(payload),
      signal: AbortSignal.timeout(10_000),
    });
    const data = await response.json();
    if (!response.ok || !data.ok) {
      throw new Error(data.error || `Request failed (${response.status})`);
    }
    return data;
  }

  // --- 3D Cube Rendering & Slice Animation ---
  function getCubieStickerColor(facelets, x, y, z, face) {
    if (face === 'U' && y === -1) return facelets[0 + (z + 1) * 3 + (x + 1)];
    if (face === 'R' && x === 1) return facelets[9 + (y + 1) * 3 + (1 - z)];
    if (face === 'F' && z === 1) return facelets[18 + (y + 1) * 3 + (x + 1)];
    if (face === 'D' && y === 1) return facelets[27 + (1 - z) * 3 + (x + 1)];
    if (face === 'L' && x === -1) return facelets[36 + (y + 1) * 3 + (z + 1)];
    if (face === 'B' && z === -1) return facelets[45 + (y + 1) * 3 + (1 - x)];
    return null;
  }

  function updateCameraTransform() {
    els.cubeAssembly.style.transform = `rotateX(${state.cameraX}deg) rotateY(${state.cameraY}deg)`;
  }

  const cubieElements = [];

  function build3DCube() {
    const nodes = [];
    cubieElements.length = 0;

    for (let x = -1; x <= 1; x += 1) {
      for (let y = -1; y <= 1; y += 1) {
        for (let z = -1; z <= 1; z += 1) {
          if (x === 0 && y === 0 && z === 0) continue;
          const cubie = document.createElement('div');
          cubie.className = 'cubie';
          cubie.dataset.x = String(x);
          cubie.dataset.y = String(y);
          cubie.dataset.z = String(z);
          cubie.style.transform = `translate3d(calc(${x} * var(--cubie-size)), calc(${y} * var(--cubie-size)), calc(${z} * var(--cubie-size)))`;

          const faces = [
            { id: 'U', tf: 'rotateX(90deg) translateZ(calc(var(--cubie-size) / 2))' },
            { id: 'R', tf: 'rotateY(90deg) translateZ(calc(var(--cubie-size) / 2))' },
            { id: 'F', tf: 'translateZ(calc(var(--cubie-size) / 2))' },
            { id: 'D', tf: 'rotateX(-90deg) translateZ(calc(var(--cubie-size) / 2))' },
            { id: 'L', tf: 'rotateY(-90deg) translateZ(calc(var(--cubie-size) / 2))' },
            { id: 'B', tf: 'rotateY(180deg) translateZ(calc(var(--cubie-size) / 2))' },
          ];

          const faceMap = {};
          for (const f of faces) {
            const faceEl = document.createElement('div');
            faceEl.className = 'cubie-face';
            faceEl.style.transform = f.tf;
            const label = document.createElement('span');
            label.className = 'face-label';
            faceEl.appendChild(label);
            cubie.appendChild(faceEl);
            faceMap[f.id] = { el: faceEl, label };
          }

          nodes.push(cubie);
          cubieElements.push({ el: cubie, x, y, z, faceMap });
        }
      }
    }

    els.cubeAssembly.replaceChildren(...nodes);
    updateCameraTransform();
  }

  function sync3DCubeColors() {
    for (const cubie of cubieElements) {
      for (const face of Object.keys(cubie.faceMap)) {
        const color = getCubieStickerColor(state.facelets, cubie.x, cubie.y, cubie.z, face);
        const { el, label } = cubie.faceMap[face];
        if (color) {
          el.dataset.color = color;
          label.textContent = color;
        } else {
          delete el.dataset.color;
          label.textContent = '';
        }
      }
    }
  }

  function getTurnDurationMs() {
    if (window.matchMedia('(prefers-reduced-motion: reduce)').matches) {
      return 0;
    }
    return 280;
  }

  function animateSingleMove(move) {
    const face = move[0];
    const mod = move.slice(1);
    const cfg = SLICE_CONFIG[face];
    const mult = mod === '2' ? 2 : mod === "'" ? -1 : 1;
    const angle = cfg.deg * mult;
    const duration = getTurnDurationMs();

    if (duration === 0) {
      state.facelets = applyMoveString(state.facelets, move);
      renderAll();
      return Promise.resolve();
    }

    state.animating = true;
    document.documentElement.style.setProperty('--turn-duration', `${duration}ms`);

    const pivot = document.createElement('div');
    pivot.className = 'slice-pivot';

    const movingCubies = cubieElements.filter((c) => c[cfg.axis] === cfg.value);
    for (const c of movingCubies) {
      pivot.appendChild(c.el);
    }
    els.cubeAssembly.appendChild(pivot);

    // Force layout before applying rotation transform
    void pivot.offsetWidth;
    pivot.style.transform = `rotate${cfg.rotAxis}(${angle}deg)`;

    return new Promise((resolve) => {
      let finished = false;
      const cleanup = () => {
        if (finished) return;
        finished = true;
        for (const c of movingCubies) {
          els.cubeAssembly.appendChild(c.el);
        }
        pivot.remove();
        state.facelets = applyMoveString(state.facelets, move);
        state.animating = false;
        renderAll();
        resolve();
      };

      pivot.addEventListener('transitionend', cleanup, { once: true });
      setTimeout(cleanup, duration + 60);
    });
  }

  // --- 2D Net and Manual Move Pad ---
  const stickerTiles = new Array(54);

  function build2DNet() {
    const faceNodes = NET_FACE_ORDER.map((faceId) => {
      const grid = document.createElement('div');
      grid.className = 'face-grid';
      grid.dataset.face = faceId;
      grid.setAttribute('aria-label', `${FACE_NAMES[faceId]} face`);

      const off = FACE_OFFSET[faceId];
      for (let i = 0; i < 9; i += 1) {
        const idx = off + i;
        const isCenter = CENTER_INDICES.has(idx);
        const tile = document.createElement('div');
        tile.className = 'sticker';
        tile.dataset.index = String(idx);
        tile.dataset.center = isCenter ? 'true' : 'false';

        const label = document.createElement('span');
        label.className = 'face-label';
        tile.appendChild(label);

        stickerTiles[idx] = { tile, label, faceId, row: Math.floor(i / 3) + 1, col: (i % 3) + 1 };
        grid.appendChild(tile);
      }
      return grid;
    });

    els.cubeNet.replaceChildren(...faceNodes);
  }

  function update2DNet() {
    for (let idx = 0; idx < 54; idx += 1) {
      const item = stickerTiles[idx];
      const color = state.facelets[idx];
      item.tile.dataset.color = color;
      item.label.textContent = color;
      item.tile.setAttribute(
        'aria-label',
        `${FACE_NAMES[item.faceId]} row ${item.row} column ${item.col}, ${COLOR_NAMES[color]} (${color})`,
      );
    }
  }

  function buildMoveButtons() {
    const faces = ['U', 'R', 'F', 'D', 'L', 'B'];
    const cols = faces.map((f) => {
      const col = document.createElement('div');
      col.className = 'move-col';
      for (const suffix of ['', "'", '2']) {
        const move = `${f}${suffix}`;
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = 'move-btn';
        btn.textContent = move;
        btn.setAttribute('aria-label', `Turn ${FACE_NAMES[f]} face ${suffix === "'" ? 'counter-clockwise' : suffix === '2' ? '180 degrees' : 'clockwise'}`);
        btn.addEventListener('click', async () => {
          if (state.animating) return;
          stopPlayback();
          clearSolution();
          await animateSingleMove(move);
        });
        col.appendChild(btn);
      }
      return col;
    });

    els.moveButtons.replaceChildren(...cols);
  }

  // --- Solution Playback ---
  function clearSolution() {
    stopPlayback();
    state.solutionMoves = [];
    state.solutionStep = 0;
    state.solutionStartFacelets = state.facelets;
    els.solutionMeta.hidden = true;
    renderSolutionSteps();
  }

  function stopPlayback() {
    state.playing = false;
    if (state.playTimer !== null) {
      clearTimeout(state.playTimer);
      state.playTimer = null;
    }
    updatePlaybackControls();
  }

  function updatePlaybackControls() {
    const hasSolution = state.solutionMoves.length > 0;
    const atStart = state.solutionStep === 0;
    const atEnd = state.solutionStep >= state.solutionMoves.length;

    els.stepStartBtn.disabled = !hasSolution || atStart || state.animating;
    els.stepPrevBtn.disabled = !hasSolution || atStart || state.animating;
    els.playPauseBtn.disabled = !hasSolution || (atEnd && !state.playing);
    els.playPauseBtn.textContent = state.playing ? '⏸ Pause' : '▶ Play';
    els.stepNextBtn.disabled = !hasSolution || atEnd || state.animating;
    els.stepEndBtn.disabled = !hasSolution || atEnd || state.animating;
  }

  function renderSolutionSteps() {
    if (state.solutionMoves.length === 0) {
      const empty = document.createElement('li');
      empty.className = 'empty-steps';
      empty.textContent = 'No active solution yet.';
      els.solutionSteps.replaceChildren(empty);
      updatePlaybackControls();
      return;
    }

    const items = state.solutionMoves.map((move, idx) => {
      const li = document.createElement('li');
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'step-chip';
      btn.textContent = move;
      btn.setAttribute('aria-label', `Step ${idx + 1}: ${move}`);

      if (idx < state.solutionStep) {
        btn.dataset.state = 'done';
      } else if (idx === state.solutionStep) {
        btn.dataset.state = 'current';
        btn.setAttribute('aria-current', 'step');
      }

      btn.addEventListener('click', () => {
        if (state.animating) return;
        stopPlayback();
        jumpToSolutionStep(idx + 1);
      });
      li.appendChild(btn);
      return li;
    });

    els.solutionSteps.replaceChildren(...items);
    updatePlaybackControls();
  }

  function jumpToSolutionStep(targetStep) {
    let f = state.solutionStartFacelets;
    for (let i = 0; i < targetStep; i += 1) {
      f = applyMoveString(f, state.solutionMoves[i]);
    }
    state.facelets = f;
    state.solutionStep = targetStep;
    renderAll();
  }

  async function stepForward() {
    if (state.animating || state.solutionStep >= state.solutionMoves.length) return false;
    const move = state.solutionMoves[state.solutionStep];
    state.solutionStep += 1;
    await animateSingleMove(move);
    return true;
  }

  async function stepBackward() {
    if (state.animating || state.solutionStep <= 0) return;
    state.solutionStep -= 1;
    const inv = invertMove(state.solutionMoves[state.solutionStep]);
    await animateSingleMove(inv);
  }

  async function runPlaybackLoop() {
    if (!state.playing) return;
    if (state.solutionStep >= state.solutionMoves.length) {
      stopPlayback();
      return;
    }
    await stepForward();
    if (!state.playing) return;
    if (state.solutionStep >= state.solutionMoves.length) {
      stopPlayback();
      return;
    }
    state.playTimer = setTimeout(runPlaybackLoop, 80);
  }

  function renderAll() {
    sync3DCubeColors();
    update2DNet();
    renderSolutionSteps();

    const isSolved = state.facelets === SOLVED_FACELETS;
    els.solvedBadge.dataset.solved = isSolved ? 'true' : 'false';
    els.solvedBadge.textContent = isSolved ? 'Solved' : 'Unsolved';
  }

  // --- User Actions calling C++ Backend ---
  async function handleScramble() {
    if (state.animating) return;
    stopPlayback();
    clearSolution();
    els.scrambleBtn.disabled = true;
    try {
      const data = await apiPost('/api/scramble', { length: 22 });
      state.facelets = data.facelets;
      state.solutionStartFacelets = data.facelets;
      renderAll();
    } catch (err) {
      console.error('Scramble failed:', err);
    } finally {
      els.scrambleBtn.disabled = false;
    }
  }

  async function handleSolve() {
    if (state.animating) return;
    stopPlayback();
    els.solveBtn.disabled = true;
    try {
      const data = await apiPost('/api/solve', { facelets: state.facelets });
      state.solutionStartFacelets = state.facelets;
      state.solutionMoves = data.moves;
      state.solutionStep = 0;

      els.solutionMeta.hidden = false;
      els.metaMoves.textContent = `${data.moveCount} moves`;
      els.metaTime.textContent = `${data.solveTimeMs.toFixed(2)} ms`;

      renderSolutionSteps();
    } catch (err) {
      clearSolution();
      console.error('Solve failed:', err);
    } finally {
      els.solveBtn.disabled = false;
    }
  }

  function handleReset() {
    if (state.animating) return;
    stopPlayback();
    state.facelets = SOLVED_FACELETS;
    clearSolution();
    renderAll();
  }

  // --- Camera Orbit Drag & Keyboard ---
  function setupCameraControls() {
    let dragging = false;
    let lastX = 0;
    let lastY = 0;

    els.cubeViewport.addEventListener('pointerdown', (e) => {
      dragging = true;
      lastX = e.clientX;
      lastY = e.clientY;
      els.cubeViewport.setPointerCapture(e.pointerId);
    });

    els.cubeViewport.addEventListener('pointermove', (e) => {
      if (!dragging) return;
      const dx = e.clientX - lastX;
      const dy = e.clientY - lastY;
      lastX = e.clientX;
      lastY = e.clientY;
      state.cameraY += dx * 0.55;
      state.cameraX = Math.max(-85, Math.min(85, state.cameraX - dy * 0.55));
      updateCameraTransform();
    });

    const stopDrag = () => {
      dragging = false;
    };
    els.cubeViewport.addEventListener('pointerup', stopDrag);
    els.cubeViewport.addEventListener('pointercancel', stopDrag);

    els.cubeViewport.addEventListener('keydown', (e) => {
      const step = 12;
      if (e.key === 'ArrowLeft') {
        e.preventDefault();
        state.cameraY -= step;
      } else if (e.key === 'ArrowRight') {
        e.preventDefault();
        state.cameraY += step;
      } else if (e.key === 'ArrowUp') {
        e.preventDefault();
        state.cameraX = Math.min(85, state.cameraX + step);
      } else if (e.key === 'ArrowDown') {
        e.preventDefault();
        state.cameraX = Math.max(-85, state.cameraX - step);
      } else {
        return;
      }
      updateCameraTransform();
    });
  }

  // --- Wire Events & Initialize ---
  function init() {
    build3DCube();
    build2DNet();
    buildMoveButtons();
    setupCameraControls();

    els.scrambleBtn.addEventListener('click', handleScramble);
    els.solveBtn.addEventListener('click', handleSolve);
    els.resetBtn.addEventListener('click', handleReset);

    els.stepStartBtn.addEventListener('click', () => {
      if (state.animating) return;
      stopPlayback();
      jumpToSolutionStep(0);
    });

    els.stepPrevBtn.addEventListener('click', () => {
      stopPlayback();
      stepBackward();
    });

    els.stepNextBtn.addEventListener('click', () => {
      stopPlayback();
      stepForward();
    });

    els.stepEndBtn.addEventListener('click', () => {
      if (state.animating) return;
      stopPlayback();
      jumpToSolutionStep(state.solutionMoves.length);
    });

    els.playPauseBtn.addEventListener('click', () => {
      if (state.playing) {
        stopPlayback();
      } else {
        if (state.solutionStep >= state.solutionMoves.length) {
          jumpToSolutionStep(0);
        }
        state.playing = true;
        updatePlaybackControls();
        runPlaybackLoop();
      }
    });

    renderAll();
  }

  init();
})();
