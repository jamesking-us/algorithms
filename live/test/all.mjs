// Every test of the service, one file after the other, against one server.

import { spawnSync } from 'node:child_process';
import { serve } from './server.mjs';

const stop = await serve();
let failed = false;
for (const file of ['room.test.mjs', 'accounts.test.mjs']) {
  console.log(`\n${file}`);
  failed = spawnSync(process.execPath, [`${import.meta.dirname}/${file}`], { stdio: 'inherit' }).status !== 0 || failed;
}
stop();
process.exit(failed ? 1 : 0);
