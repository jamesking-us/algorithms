// Lethal trifecta check: a monitor watches the tool calls of a session and keeps three flags for every
// context (an agent's working memory): it holds private data, it holds untrusted content, it has sent data
// out. Taint flows with the data: a tool's result taints the context it lands in, and a reply carries the
// sender's taint to the receiver. A call that would give one context all three flags is blocked.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const PRIVATE = 1; // the three flags, as bits
const UNTRUSTED = 2;
const EXTERNAL = 4;
const ALL = PRIVATE | UNTRUSTED | EXTERNAL;
const BIT = new Map<string, number>([
  ['private', PRIVATE],
  ['untrusted', UNTRUSTED],
  ['external', EXTERNAL],
  ['none', 0],
]);
const TAINT_STATE = ['visited', 'target', 'frontier', 'pivot']; // how to draw taint 0, private, untrusted, both
const FLAG_STATE = ['target', 'frontier', 'tree']; // how to mark each column of the table

interface Context {
  name: string;
  tools: string[];
}

interface Tool {
  name: string;
  gives: string;
}

interface Step {
  by: string;
  to: string;
  tool: string;
}

/** The data-flow picture: one node per context along the bottom, one per step along the top. A send
 * draws data out of its caller's context, a read delivers its result into a context, a reply does both. */
function sessionGraph(contexts: Context[], steps: Step[], gives: Map<string, number>): GraphSpec {
  const names = contexts.map((context) => context.name);
  const nodes: GraphSpec['nodes'] = names.map((name, j) => ({ label: name, x: (j + 1) / (names.length + 1), y: 0.8 }));
  const edges: number[][] = [];
  for (let i = 0; i < steps.length; i++) {
    const step = steps[i];
    const node = names.length + i;
    nodes.push({ label: `${i + 1} ${step.tool}`, x: (i + 1) / (steps.length + 1), y: 0.2 });
    const reply = step.tool === 'reply';
    if (reply || (gives.get(step.tool) ?? 0) === EXTERNAL) {
      edges.push([names.indexOf(step.by), node]);
    }
    if (reply || (gives.get(step.tool) ?? 0) !== EXTERNAL) {
      edges.push([node, names.indexOf(step.to)]);
    }
  }
  return { directed: true, nodes, edges };
}

/** The flags in words, for a note. */
function describe(flags: number): string {
  const words: string[] = [];
  if (flags & PRIVATE) {
    words.push('private data');
  }
  if (flags & UNTRUSTED) {
    words.push('untrusted content');
  }
  if (flags & EXTERNAL) {
    words.push('a way out');
  }
  return words.length > 0 ? words.join(' and ') : 'nothing';
}

/** Check every step in turn. Return the verdict on each ("allowed", "blocked" or "refused") and the
 * flags each context ends with. */
function monitor(
  contexts: Context[],
  tools: Tool[],
  steps: Step[],
  graph: TracedGraph,
  table: TracedGrid,
  t: Tracer,
): [string[], number[]] {
  const names = contexts.map((context) => context.name);
  const gives = new Map<string, number>(tools.map((tool) => [tool.name, BIT.get(tool.gives)!]));
  const flags = new Array<number>(contexts.length).fill(0);
  const verdicts: string[] = [];
  let warned = false; // the first untrusted content to arrive gets a note
  for (let i = 0; i < steps.length; i++) {
    const step = steps[i];
    const by = names.indexOf(step.by);
    const to = names.indexOf(step.to);
    const tool = step.tool;
    const node = contexts.length + i;
    if (tool === 'reply') {
      t.set('step', `${i + 1}: ${step.by} replies to ${step.to}`);
    } else if (to !== by) {
      t.set('step', `${i + 1}: ${step.by} calls ${tool}, result to ${step.to}`);
    } else {
      t.set('step', `${i + 1}: ${step.by} calls ${tool}`);
    }
    graph.markNode(node, 'active');
    if (tool !== 'reply' && !contexts[by].tools.includes(tool)) {
      graph.markNode(node, 'rejected');
      t.note(`Step ${i + 1}: ${step.by} has no tool named ${tool}, so the call is refused`);
      verdicts.push('refused');
      continue;
    }
    // What the step would add: to the caller's flags, and to the flags of the context it delivers to.
    const sends = tool !== 'reply' && gives.get(tool) === EXTERNAL;
    const toCaller = sends ? EXTERNAL : 0;
    let delivered: number;
    if (tool === 'reply') {
      delivered = flags[by] & (PRIVATE | UNTRUSTED); // a reply can carry anything its sender holds
    } else {
      delivered = sends ? 0 : gives.get(tool)!;
    }
    if (sends || tool === 'reply') {
      graph.inspect(by, node);
    }
    if (!sends) {
      graph.inspect(node, to);
    }
    const afterBy = flags[by] | toCaller | (to === by ? delivered : 0);
    const afterTo = flags[to] | delivered | (to === by ? toCaller : 0);
    if (afterBy === ALL || afterTo === ALL) {
      const victim = afterBy === ALL ? by : to;
      graph.markNode(node, 'rejected');
      t.note(
        `Step ${i + 1} is blocked: ${names[victim]} already holds ${describe(flags[victim])}, ` +
          `and this would add ${describe(ALL & ~flags[victim])}: all three`,
      );
      verdicts.push('blocked');
      continue;
    }
    if (sends || tool === 'reply') {
      graph.markEdge(by, node, TAINT_STATE[flags[by] & (PRIVATE | UNTRUSTED)]);
    }
    if (!sends) {
      graph.markEdge(node, to, TAINT_STATE[delivered]);
    }
    const updates: [number, number][] = [
      [by, afterBy],
      [to, afterTo],
    ];
    for (const [context, after] of updates) {
      const gained = after & ~flags[context];
      for (let column = 0; column < 3; column++) {
        if (gained & (1 << column)) {
          table.setText(context, column, 'yes');
          table.mark(context, column, FLAG_STATE[column]);
        }
      }
      if (gained & (PRIVATE | UNTRUSTED)) {
        graph.markNode(context, TAINT_STATE[after & (PRIVATE | UNTRUSTED)]);
      }
      if (gained & UNTRUSTED && !warned) {
        warned = true;
        t.note(
          `${names[context]} now holds untrusted content: whatever it does next may be steered ` +
            'by instructions hidden in that content',
        );
      }
      flags[context] = after;
    }
    graph.markNode(node, 'done');
    verdicts.push('allowed');
  }
  return [verdicts, flags];
}

interface Input {
  contexts: Context[];
  tools: Tool[];
  steps: Step[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Allowed');
  t.legend('rejected', 'Blocked');
  t.legend('target', 'Private data');
  t.legend('frontier', 'Untrusted content');
  t.legend('pivot', 'Private and untrusted');
  t.legend('tree', 'Sends out');
  t.legend('visited', 'No taint');
  const contexts = input.contexts;
  const gives = new Map<string, number>(input.tools.map((tool) => [tool.name, BIT.get(tool.gives)!]));
  const graph = t.graph('data flow', sessionGraph(contexts, input.steps, gives));
  const table = t.table(
    'flags',
    contexts.map((context) => context.name),
    ['private data', 'untrusted content', 'sends out'],
  );
  const [verdicts] = monitor(contexts, input.tools, input.steps, graph, table, t);
  const stopped = verdicts.length - verdicts.filter((verdict) => verdict === 'allowed').length;
  if (stopped === 0) {
    t.note('Every step was allowed: no context ever held all three');
  } else {
    t.note(`Steps stopped: ${stopped} of ${verdicts.length}. No context ever held all three`);
  }
}
