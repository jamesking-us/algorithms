// The weeks of the challenge for this catalog (see lib/challenge.ts), worked out once for a build.

import { modules, topics } from './catalog';
import { schedule, type Challenge } from './challenge';

let weeks: Challenge[] | null = null;

export function challenges(): Challenge[] {
  if (!weeks) {
    const ready = new Map(topics().map((topic) => [topic.id, topic]));
    weeks = schedule(modules().map(({ dir, name, topics: listed }) => ({
      id: dir,
      name,
      topics: listed.flatMap(({ id }) => {
        const topic = ready.get(id);
        // A topic with nothing to play has no questions to pass.
        return topic && topic.inputs.length > 0 ? [{ id, title: topic.title, summary: topic.summary }] : [];
      }),
    })));
  }
  return weeks;
}
