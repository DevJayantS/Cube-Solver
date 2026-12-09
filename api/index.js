const { spawn } = require('node:child_process');
const path = require('node:path');
const readline = require('node:readline');

const WORKER_PATH = path.join(process.cwd(), 'bin', 'rubik_worker');

let worker = null;
let queue = Promise.resolve();

function getWorker() {
  if (worker && !worker.proc.killed && worker.proc.exitCode === null) {
    return worker;
  }

  const proc = spawn(WORKER_PATH, [], {
    stdio: ['pipe', 'pipe', 'pipe'],
  });

  const rl = readline.createInterface({ input: proc.stdout });
  const pending = [];

  rl.on('line', (line) => {
    const next = pending.shift();
    if (next) {
      try {
        next.resolve(JSON.parse(line));
      } catch (err) {
        next.reject(new Error(`Invalid JSON from C++ worker: ${err.message}`));
      }
    }
  });

  let stderrBuf = '';
  proc.stderr.on('data', (chunk) => {
    stderrBuf += chunk.toString();
  });

  proc.on('exit', (code, signal) => {
    while (pending.length > 0) {
      const item = pending.shift();
      item.reject(new Error(`C++ worker exited (${code ?? signal}): ${stderrBuf}`.trim()));
    }
    if (worker && worker.proc === proc) {
      worker = null;
    }
  });

  proc.on('error', (err) => {
    while (pending.length > 0) {
      const item = pending.shift();
      item.reject(err);
    }
    if (worker && worker.proc === proc) {
      worker = null;
    }
  });

  worker = { proc, pending };
  return worker;
}

function runWorkerCommand(commandLine) {
  const cleanLine = commandLine.replace(/[\r\n]+/g, ' ').trim();
  const task = queue.then(() => {
    return new Promise((resolve, reject) => {
      const w = getWorker();
      w.pending.push({ resolve, reject });
      w.proc.stdin.write(`${cleanLine}\n`, (err) => {
        if (err) {
          const idx = w.pending.findIndex((p) => p.resolve === resolve);
          if (idx !== -1) w.pending.splice(idx, 1);
          reject(err);
        }
      });
    });
  });
  queue = task.catch(() => {});
  return task;
}

async function readJsonBody(req) {
  if (req.body && typeof req.body === 'object') {
    return req.body;
  }
  if (typeof req.body === 'string') {
    return req.body ? JSON.parse(req.body) : {};
  }
  const chunks = [];
  for await (const chunk of req) {
    chunks.push(chunk);
  }
  const raw = Buffer.concat(chunks).toString('utf8').trim();
  return raw ? JSON.parse(raw) : {};
}

function sendJson(res, status, data) {
  res.statusCode = status;
  res.setHeader('Content-Type', 'application/json; charset=utf-8');
  res.setHeader('Cache-Control', 'no-store');
  res.end(JSON.stringify(data));
}

module.exports = async function handler(req, res) {
  if (req.method === 'OPTIONS') {
    res.statusCode = 204;
    res.setHeader('Access-Control-Allow-Origin', '*');
    res.setHeader('Access-Control-Allow-Methods', 'GET, POST, OPTIONS');
    res.setHeader('Access-Control-Allow-Headers', 'Content-Type');
    res.end();
    return;
  }

  const url = new URL(req.url, 'http://localhost');
  const routeParam = req.query?.route ?? url.searchParams.get('route') ?? '';
  const route = String(routeParam || url.pathname.replace(/^\/api\/?/, '')).replace(/^\/+/, '');

  try {
    if (req.method === 'GET' && route === 'health') {
      const result = await runWorkerCommand('HEALTH');
      return sendJson(res, 200, result);
    }

    if (req.method !== 'POST') {
      return sendJson(res, 405, { ok: false, error: 'Method not allowed' });
    }

    const body = await readJsonBody(req);

    if (route === 'solve') {
      if (typeof body.facelets !== 'string' || !body.facelets) {
        return sendJson(res, 400, { ok: false, error: "Missing 'facelets' string field." });
      }
      const result = await runWorkerCommand(`SOLVE ${body.facelets}`);
      return sendJson(res, result.ok ? 200 : 400, result);
    }

    if (route === 'scramble') {
      const length = Number.isFinite(Number(body.length)) ? Math.trunc(Number(body.length)) : 22;
      const result = await runWorkerCommand(`SCRAMBLE ${length}`);
      return sendJson(res, result.ok ? 200 : 400, result);
    }

    if (route === 'apply') {
      if (typeof body.moves !== 'string') {
        return sendJson(res, 400, { ok: false, error: "Missing 'moves' string field." });
      }
      const facelets = typeof body.facelets === 'string' && body.facelets ? body.facelets : '-';
      const result = await runWorkerCommand(`APPLY ${facelets} ${body.moves}`);
      return sendJson(res, result.ok ? 200 : 400, result);
    }

    if (route === 'validate') {
      if (typeof body.facelets !== 'string' || !body.facelets) {
        return sendJson(res, 400, { ok: false, error: "Missing 'facelets' string field." });
      }
      const result = await runWorkerCommand(`VALIDATE ${body.facelets}`);
      return sendJson(res, result.ok ? 200 : 400, result);
    }

    return sendJson(res, 404, { ok: false, error: `Unknown API route: ${route}` });
  } catch (err) {
    return sendJson(res, 500, { ok: false, error: err.message || 'Internal server error' });
  }
};
