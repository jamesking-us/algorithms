// Python in the browser: one worker shared by everything on the page that runs a topic's Python,
// whether on an input of the reader's own or from source the reader has edited.

import type { Bundle } from './trace';

export interface PythonRun {
  topic: string;
  data: unknown;
  /** The reader's version of the topic's Python source. Without it the site's own is run. */
  source?: string;
}

export interface PythonResult {
  /** The recording. After an error in edited code, the steps recorded before the error. */
  bundle?: Bundle;
  error?: string;
  /** The line of the edited source the error came from, when it came from there. */
  line?: number;
  /** What the code printed. */
  output?: string;
}

/** Where a reader's edited version of a topic's Python is kept, in this browser only. */
export function editKey(topic: string): string {
  return `algoviz.code.${topic}`;
}

/** A run that has not finished by now is taken to be one that never will. */
const PATIENCE = 30000;

let worker: Worker | null = null;
let loaded = false;
let queue: Promise<unknown> = Promise.resolve();

/** Whether Python is loaded already: the first run takes a few seconds longer than the rest. */
export function pythonLoaded(): boolean {
  return loaded;
}

function once(base: string, run: PythonRun): Promise<PythonResult> {
  return new Promise((resolve) => {
    let timer = 0;
    const finish = (result: PythonResult) => {
      window.clearTimeout(timer);
      resolve(result);
    };
    try {
      worker ??= new Worker(`${base}py-worker.js`, { type: 'module' });
    } catch {
      finish({ error: 'Python could not be started in this browser.' });
      return;
    }
    const mine = worker;
    mine.onmessage = (event: MessageEvent<PythonResult>) => {
      loaded = true;
      finish(event.data);
    };
    mine.onerror = () => {
      mine.terminate();
      if (worker === mine) [worker, loaded] = [null, false];
      finish({ error: 'Python could not be started in this browser.' });
    };
    // A run that never ends is stopped by discarding the worker; the next run starts a new one.
    timer = window.setTimeout(() => {
      mine.terminate();
      if (worker === mine) [worker, loaded] = [null, false];
      finish({ error: 'Stopped after 30 seconds: the run is too long, or it never ends.' });
    }, PATIENCE);
    mine.postMessage({ base, ...run });
  });
}

/** Run a topic's Python and record it. `base` is the address of the site's root. Runs take turns. */
export function runPython(base: string, run: PythonRun): Promise<PythonResult> {
  const result = queue.then(() => once(base, run));
  queue = result;
  return result;
}
