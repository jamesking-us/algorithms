// The server on this machine, for the tests, reading a stand-in for the site (site.mjs).
//
//   MCP_SERVER and MCP_SITE choose other addresses, so that two runs can go on at once.

import { spawn } from 'node:child_process';
import { site } from './site.mjs';

export const HTTP = process.env.MCP_SERVER ?? 'http://127.0.0.1:8790';
export const SITE = process.env.MCP_SITE ?? 'http://127.0.0.1:8791';

async function up() {
  try {
    return (await fetch(`${HTTP}/health`, { signal: AbortSignal.timeout(1500) })).ok;
  } catch {
    return false;
  }
}

/** Start the stand-in site and the server. Gives a function that stops both. */
export async function serve() {
  const stopSite = await site(Number(new URL(SITE).port));
  if (await up()) return stopSite;
  const started = spawn('npx', ['wrangler', 'dev', '--port', new URL(HTTP).port, '--infer-origin-from-routes=false', '--var', `SITE:${SITE}`], {
    stdio: 'ignore', detached: true, cwd: `${import.meta.dirname}/..`,
  });
  for (let k = 0; k < 120 && !(await up()); k++) await new Promise((done) => setTimeout(done, 500));
  if (!(await up())) throw new Error(`the server did not start at ${HTTP}`);
  return () => {
    stopSite();
    try {
      process.kill(-started.pid);
    } catch {
      // It had stopped already.
    }
  };
}
