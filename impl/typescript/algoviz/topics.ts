// Finding a topic by its id. There is no registry: `sorting/quicksort` is the module
// impl/typescript/topics/sorting/quicksort.ts, which exports `run(input, tracer)`. Adding a topic
// is adding that one file.

import type { Tracer } from './tracer.ts';

export type Run = (input: never, t: Tracer) => void;

const TOPICS = new URL('../topics/', import.meta.url);

/** The file that implements a topic id. */
export function topicUrl(id: string): URL {
  if (!/^[a-z0-9-]+(\/[a-z0-9-]+)+$/.test(id)) {
    throw new Error(`not a topic id: ${id}`);
  }
  return new URL(`${id}.ts`, TOPICS);
}

/** The `run` function of a topic. */
export async function loadTopic(id: string): Promise<Run> {
  const module = (await import(topicUrl(id).href)) as { run?: Run };
  if (typeof module.run !== 'function') {
    throw new Error(`${topicUrl(id).pathname} does not export a run(input, tracer) function`);
  }
  return module.run;
}
