// Runs TypeScript a reader has edited, against the same tracer library the site's own TypeScript
// was recorded with, and returns the recording.
//
// As when Node runs a topic, the types are taken out and not checked. That leaves every line where
// it was, so a line of the running code is the same line of the reader's.

import { parse } from 'acorn';
import { transform } from 'sucrase';

import * as algoviz from '../../../impl/typescript/algoviz/index.ts';
import type { CodeResult } from './sandbox';
import type { TraceEvent } from './trace';

/** Steps: beyond this a recording is too long to watch, and usually means a loop that never ends. */
export const LIMIT = 20000;
/** Characters of printed output kept. */
const PRINTED = 4000;
/** The name the browser gives the reader's code in a stack trace. */
const YOURS = 'your-code.ts';
/** A place in the reader's code in a stack trace: under that name, or under the address it was loaded from. */
const PLACE = new RegExp(`(?:${YOURS.replace('.', '\\.')}|blob:[^\\s()]*/[\\w-]+):(\\d+)(?::\\d+)?`);

type Exports = { run?: (data: unknown, t: algoviz.Tracer) => unknown };
type Body = (require: (name: string) => unknown, exports: Exports, console: object) => void;
/** Turns the JavaScript of the reader's code into a function that runs it. */
export type Loader = (code: string) => Body | Promise<Body>;

// Both wrappers open on the code's own first line, so that the lines keep their numbers.

/** By `eval`, which any engine can do. Safari then leaves the code out of its stack traces. */
export const byEval: Loader = (code) => (0, eval)(`(function (require, exports, console) {${code}\n})\n//# sourceURL=${YOURS}`);

/** As a module with an address of its own, which every browser names in a stack trace. */
export const byModule: Loader = async (code) => {
  const source = `export default function (require, exports, console) {${code}\n}\n//# sourceURL=${YOURS}`;
  const url = URL.createObjectURL(new Blob([source], { type: 'text/javascript' }));
  try {
    return (await import(/* @vite-ignore */ url)).default;
  } finally {
    URL.revokeObjectURL(url);
  }
};

/** An error in how the code is written, found before any of it runs. */
class Unreadable extends Error {
  constructor(message: string, readonly line: number) {
    super(message);
  }
}

/** The line of the reader's code nearest to where a stack trace begins, or 0. */
export function lineIn(stack: string | undefined): number {
  return Number(PLACE.exec(stack ?? '')?.[1] ?? 0);
}

/** The JavaScript for a piece of TypeScript, line for line. */
function compile(source: string): string {
  try {
    const { code } = transform(source, {
      transforms: ['typescript', 'imports'],
      disableESTransforms: true,
      preserveDynamicImport: true,
    });
    // Taking the types out overlooks some mistakes, and a browser does not say where it found one.
    parse(code, { ecmaVersion: 'latest', sourceType: 'script' });
    return code;
  } catch (error) {
    const { message, loc } = error as Error & { loc?: { line: number } };
    const text = message.replace(/^Error transforming [^:]*: /, '').replace(/ ?\(\d+:\d+\)$/, '');
    throw new Unreadable(`SyntaxError: ${text}`, loc?.line ?? 0);
  }
}

function shown(value: unknown): string {
  if (typeof value === 'string') return value;
  if (typeof value !== 'object' || value === null || value instanceof Error) return String(value);
  try {
    return JSON.stringify(value);
  } catch {
    return String(value);
  }
}

export async function recordTypeScript(topic: string, data: unknown, source: string, loader: Loader = byEval): Promise<CodeResult> {
  const rows: string[] = [];
  const printed: string[] = [];
  const result: CodeResult = {};
  const tracer = new algoviz.Tracer({
    write(text) {
      if (rows.length >= LIMIT) {
        throw new Error(`More than ${LIMIT} steps: try a smaller input, or look for a loop that never ends.`);
      }
      rows.push(text);
    },
    line: () => lineIn(new Error().stack),
  });
  const print = (...values: unknown[]) => void printed.push(values.map(shown).join(' '));
  const console = { log: print, info: print, warn: print, error: print, debug: print };
  const load = (name: string): unknown => {
    if (name === '#algoviz') return algoviz;
    throw new Error(`"${name}" cannot be imported here: only '#algoviz' can`);
  };

  try {
    const exported: Exports = {};
    const body = await loader(compile(source));
    body(load, exported, console);
    if (typeof exported.run !== 'function') {
      throw new Error('the code must keep its exported run(input, t) function: that is what the page calls');
    }
    exported.run(structuredClone(data), tracer);
  } catch (error) {
    if (error instanceof Unreadable) {
      result.error = error.message;
      result.line = error.line;
    } else if (error instanceof Error) {
      // An Error of the plain kind says it all in its message.
      result.error = error.name === 'Error' ? error.message : `${error.name}: ${error.message}`;
      result.line = lineIn(error.stack);
    } else {
      result.error = `The code threw ${shown(error)}`;
      result.line = 0;
    }
  }

  const events: TraceEvent[] = [];
  const lines: number[] = [];
  for (const row of rows) {
    const { line, ...event } = JSON.parse(row) as TraceEvent & { line: number };
    events.push(event as TraceEvent);
    lines.push(line);
  }
  result.bundle = { topic, input: 'custom', data, events, lines: { typescript: lines } };
  const text = printed.map((line) => `${line}\n`).join('');
  if (text) result.output = text.length <= PRINTED ? text : `${text.slice(0, PRINTED)}\n… (more was printed)`;
  return result;
}

/** Operations written in one count: past this a run is taken to be too long to wait for. */
export const COUNT_LIMIT = 4_000_000;

export interface CountResult {
  /** How many times each operation was recorded, over all the runs together. */
  ops?: Record<string, number>;
  /** All the events written, annotations included: a measure of how long the runs were. */
  events?: number;
  error?: string;
}

/**
 * Runs a topic's TypeScript on several inputs and counts the operations, keeping no recording: that
 * of a large run would be huge. So it is not held to LIMIT, which is about what can be watched.
 */
export async function countTypeScript(inputs: unknown[], source: string, loader: Loader = byEval): Promise<CountResult> {
  const ops: Record<string, number> = {};
  let events = 0;
  const sink = {
    write(text: string) {
      if (++events > COUNT_LIMIT) throw new Error('the run is too long to count');
      // Every event begins {"op":"...": reading only that is several times faster than parsing the line.
      const op = text.slice(7, text.indexOf('"', 7));
      ops[op] = (ops[op] ?? 0) + 1;
    },
    line: () => 0,
  };
  const quiet = () => {};
  const console = { log: quiet, info: quiet, warn: quiet, error: quiet, debug: quiet };
  try {
    const exported: Exports = {};
    (await loader(compile(source)))(() => algoviz, exported, console);
    for (const data of inputs) exported.run!(structuredClone(data), new algoviz.Tracer(sink));
    return { ops, events };
  } catch (error) {
    return { error: (error as Error).message };
  }
}
