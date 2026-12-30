// Every test of the server: the search by itself, then the server as two kinds of client see it.

import { spawn, spawnSync } from 'node:child_process';
import { serve } from './server.mjs';

let failed = spawnSync(process.execPath, [`${import.meta.dirname}/find.test.mjs`], { stdio: 'inherit' }).status !== 0;
const stop = await serve();
// Not spawnSync: the stand-in site lives in this process, and must go on answering while the tests run.
const status = await new Promise((done) => spawn(process.execPath, [`${import.meta.dirname}/mcp.test.mjs`], { stdio: 'inherit' }).on('exit', done));
failed = status !== 0 || failed;
stop();
process.exit(failed ? 1 : 0);
