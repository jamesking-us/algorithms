// A copy of the service (/live: live lectures, accounts and leaderboards) on this machine, for the
// browser checks that need one. It is started only if none answers already, with the settings of a
// test: any page may use it, a made-up account can sign in, and its storage is a folder of its own
// that is emptied first, so one run of the checks never sees what another left.

import { spawn, spawnSync } from 'node:child_process';
import { existsSync, rmSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

export const SERVICE = 'http://127.0.0.1:8787';
const live = resolve(dirname(fileURLToPath(import.meta.url)), '..', '..', 'live');

export async function up() {
  return fetch(`${SERVICE}/health`, { signal: AbortSignal.timeout(1500) }).then((response) => response.ok, () => false);
}

/**
 * Makes sure the service answers. Gives a function that stops it again (which does nothing if it was
 * already running: that copy is someone else's), or null if it could not be started.
 */
export async function startService() {
  if (await up()) return () => {};
  if (!existsSync(resolve(live, 'node_modules', '.bin', 'wrangler'))) {
    const install = spawnSync('npm', ['ci', '--no-audit', '--no-fund'], { cwd: live, stdio: 'inherit' });
    if (install.status !== 0) return null;
  }
  const state = resolve(live, '.wrangler', 'checks');
  rmSync(state, { recursive: true, force: true });
  const child = spawn(
    resolve(live, 'node_modules', '.bin', 'wrangler'),
    // Without the second flag wrangler tells the service it was reached at the address in wrangler.toml,
    // and the service then takes itself for the real one, where nobody signs in with a made-up name.
    ['dev', '--port', '8787', '--infer-origin-from-routes=false', '--persist-to', state, '--var', 'ALLOWED_ORIGINS:*', '--var', 'DEV_SIGNIN:1', '--var', 'ACCOUNT_PEPPER:checks'],
    { cwd: live, stdio: 'ignore', detached: true, env: { ...process.env, WRANGLER_SEND_METRICS: 'false', CI: '1' } },
  );
  const stop = () => {
    try {
      // The whole group: wrangler starts the program that does the work as a child of its own.
      process.kill(-child.pid, 'SIGTERM');
    } catch { /* it has gone already */ }
  };
  for (let tries = 0; tries < 120; tries++) {
    if (await up()) return stop;
    if (child.exitCode !== null) break;
    await new Promise((done) => setTimeout(done, 500));
  }
  stop();
  return null;
}
