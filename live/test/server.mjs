// The service on this machine, set up for the tests: any page may use it, anyone may sign in with a made-up
// name, and the tests stand in for Google and GitHub at PROVIDER.
//
//   npm run dev       runs it until it is stopped
//
// LIVE_SERVER, LIVE_PROVIDER and LIVE_BARE choose other addresses, so that two runs can go on at once.

import { spawn } from 'node:child_process';

export const HTTP = process.env.LIVE_SERVER ?? 'http://127.0.0.1:8787';
export const PROVIDER = process.env.LIVE_PROVIDER ?? 'http://127.0.0.1:8786';
/** Where the tests start a second copy, set up as it is on Cloudflare. */
export const BARE = process.env.LIVE_BARE ?? 'http://127.0.0.1:8789';
export const ADMIN_KEY = 'admin-key';

const VARS = {
  ALLOWED_ORIGINS: '*', DEV_SIGNIN: '1', DEV_PROVIDER: PROVIDER, ACCOUNT_PEPPER: 'test', ADMIN_KEY,
  GOOGLE_CLIENT_ID: 'google-id', GOOGLE_CLIENT_SECRET: 'google-secret', GITHUB_CLIENT_ID: 'github-id', GITHUB_CLIENT_SECRET: 'github-secret',
};

export async function up(at = HTTP) {
  try {
    return (await fetch(`${at}/health`, { signal: AbortSignal.timeout(1500) })).ok;
  } catch {
    return false;
  }
}

function run(port, vars, more, stdio) {
  return spawn('npx', [
    // Without the second flag wrangler tells the service it was reached at the address in wrangler.toml.
    'wrangler', 'dev', '--port', String(port), '--infer-origin-from-routes=false', ...more,
    ...Object.entries(vars).flatMap(([name, value]) => ['--var', `${name}:${value}`]),
  ], { stdio, detached: stdio === 'ignore', cwd: `${import.meta.dirname}/..` });
}

/** Start the service at an address if nothing answers there. Gives a function that stops it again, if it was started here. */
export async function serve(at = HTTP, vars = VARS, more = []) {
  if (await up(at)) return () => {};
  const started = run(new URL(at).port, vars, more, 'ignore');
  const stop = () => {
    try {
      process.kill(-started.pid);
    } catch { /* it has stopped already */ }
  };
  for (let tries = 0; tries < 60 && !(await up(at)); tries++) await new Promise((done) => setTimeout(done, 500));
  if (!(await up(at))) {
    stop();
    throw new Error('the service did not start');
  }
  return stop;
}

if (process.argv[1] === import.meta.filename) run(new URL(HTTP).port, VARS, [], 'inherit').on('exit', (code) => process.exit(code ?? 0));
