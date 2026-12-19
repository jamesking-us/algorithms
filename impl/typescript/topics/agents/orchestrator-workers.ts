// Orchestrator and workers: a lead agent splits a task into subtasks and hands each to a worker. A
// worker reads its material in a context of its own and sends back only a short summary, so the lead's
// context grows by the summaries and not by the reading. Beside them, one agent that does all the
// reading itself. Nothing here calls a model: the plan and every size, in tokens, come from the input.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const LEAD = 0; // node 0 of the graph and row 0 of the table; worker w is node w and row w
const TOKENS = 0; // the only column of the table

interface Subtask {
  brief: number;
  documents: number[];
  summary: number;
}

/** The context size of every agent, and whether it has outgrown the context window. */
class Contexts {
  readonly table: TracedGrid;
  readonly window: number;
  readonly size: number[];

  constructor(table: TracedGrid, window: number) {
    this.table = table;
    this.window = window;
    this.size = new Array<number>(table.rows()).fill(0);
  }

  /** Add tokens to one agent's context. */
  grow(row: number, tokens: number): void {
    this.size[row] += tokens;
    this.table.set(row, TOKENS, this.size[row]);
    if (this.size[row] > this.window && this.size[row] - tokens <= this.window) {
      this.table.mark(row, TOKENS, 'rejected'); // it no longer fits in the window
    }
  }
}

/** Run the lead and its workers, and the solo agent beside them. Subtask w - 1 goes to worker w; it
 * has the size of the lead's brief, of each document the worker must read, and of the summary the
 * worker returns. Every worker starts with `overhead` tokens of instructions. Return the final
 * context sizes: the lead, each worker, then the solo agent. */
function orchestrate(
  g: TracedGraph,
  table: TracedGrid,
  t: Tracer,
  task: number,
  window: number,
  overhead: number,
  subtasks: Subtask[],
  answer: number,
): number[] {
  const m = subtasks.length;
  const solo = m + 1; // the row of the agent that works alone
  const contexts = new Contexts(table, window);
  t.set('context window', window);
  g.markNode(LEAD, 'active');
  contexts.grow(LEAD, task);
  contexts.grow(solo, task);
  for (let w = 1; w <= m; w++) {
    const subtask = subtasks[w - 1];
    contexts.grow(LEAD, subtask.brief); // what the lead writes stays in its own context
    g.labelEdge(LEAD, w, `brief ${subtask.brief}`);
    g.markNode(w, 'active');
    contexts.grow(w, overhead + subtask.brief);
    for (const document of subtask.documents) {
      contexts.grow(w, document); // the reading lands in the worker's context only
      contexts.grow(solo, document);
    }
    contexts.grow(w, subtask.summary);
    g.labelEdge(LEAD, w, `summary ${subtask.summary}`);
    contexts.grow(LEAD, subtask.summary); // all the lead ever sees of the reading
    if (contexts.size[w] > window) {
      g.markNode(w, 'rejected');
      t.note(
        `${g.label(w)} needs ${contexts.size[w]} tokens, more than the window of ${window}: ` +
          'this subtask is too big for one worker and should be split again',
      );
    } else {
      g.markNode(w, 'done');
    }
  }
  contexts.grow(LEAD, answer);
  contexts.grow(solo, answer);
  g.markNode(LEAD, contexts.size[LEAD] > window ? 'rejected' : 'done');
  return contexts.size;
}

interface Input {
  graph: GraphSpec;
  window: number;
  task: number;
  overhead: number;
  subtasks: Subtask[];
  answer: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Working');
  t.legend('done', 'Finished');
  t.legend('rejected', 'Over the window');
  const g = t.graph('team', input.graph);
  const labels: string[] = [];
  for (let v = 0; v < g.size(); v++) {
    labels.push(g.label(v));
  }
  const table = t.table('context', [...labels, 'solo agent'], ['tokens']);
  const window = input.window;
  const sizes = orchestrate(g, table, t, input.task, window, input.overhead, input.subtasks, input.answer);
  const lead = sizes[LEAD];
  const solo = sizes[sizes.length - 1];
  let total = 0;
  for (const size of sizes.slice(0, sizes.length - 1)) {
    total += size;
  }
  let verdict: string;
  if (lead > window) {
    verdict = `both are over the window of ${window}`;
  } else if (solo > window) {
    verdict = `only the lead fits the window of ${window}`;
  } else {
    verdict = `both fit the window of ${window}`;
  }
  t.note(`The lead ends with ${lead} tokens in its context, and one agent doing all the reading itself with ${solo}: ${verdict}`);
  t.note(`Isolation is not free: the lead and its workers held ${total} tokens between them, the solo agent ${solo}`);
}
