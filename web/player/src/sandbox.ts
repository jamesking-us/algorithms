// Runs a topic's code in the browser, off the main thread. Each language has one worker, shared by
// everything on the page; its runs take turns, and a run that never ends is stopped by discarding
// the worker.

import type { Bundle } from './trace';

export interface CodeRun {
  topic: string;
  data: unknown;
  /** The reader's version of the topic's source. */
  source?: string;
}

export interface CodeResult {
  /** The recording. After an error in edited code, the steps recorded before the error. */
  bundle?: Bundle;
  error?: string;
  /** The line of the edited source the error came from, when it came from there. */
  line?: number;
  /** What the code printed. */
  output?: string;
}

/** A run that has not finished by now is taken to be one that never will. */
const PATIENCE = 30000;

export class Sandbox {
  private worker: Worker | null = null;
  private queue: Promise<unknown> = Promise.resolve();
  private started = false;

  /** `language` is its name, for messages; `create` starts its worker. */
  constructor(private readonly language: string, private readonly create: (base: string) => Worker) {}

  /** Whether a run has finished already: the first one also has to load the language. */
  get loaded(): boolean {
    return this.started;
  }

  /** Run a topic's code and record it. `base` is the address of the site's root. Runs take turns. */
  run(base: string, run: CodeRun): Promise<CodeResult> {
    const result = this.queue.then(() => this.once(base, run));
    this.queue = result;
    return result;
  }

  private once(base: string, run: CodeRun): Promise<CodeResult> {
    const failed = `${this.language} could not be started in this browser.`;
    return new Promise((resolve) => {
      let timer = 0;
      const finish = (result: CodeResult) => {
        window.clearTimeout(timer);
        resolve(result);
      };
      try {
        this.worker ??= this.create(base);
      } catch {
        finish({ error: failed });
        return;
      }
      const mine = this.worker;
      const discard = () => {
        mine.terminate();
        if (this.worker === mine) [this.worker, this.started] = [null, false];
      };
      mine.onmessage = (event: MessageEvent<CodeResult>) => {
        this.started = true;
        finish(event.data);
      };
      mine.onerror = () => {
        discard();
        finish({ error: failed });
      };
      timer = window.setTimeout(() => {
        discard();
        finish({ error: 'Stopped after 30 seconds: the run is too long, or it never ends.' });
      }, PATIENCE);
      mine.postMessage({ base, ...run });
    });
  }
}
