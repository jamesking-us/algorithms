// Prompt chaining: a fixed sequence of model calls, each working on the output of the one before, with a
// check written in ordinary code (a gate) after every step. A failed gate stops the chain, so the later
// steps are never paid for. The model calls here are stand-ins: simple rules on the words of the text.
import type { GraphSpec, TracedGraph, TracedGrid, TracedText, Tracer } from '#algoviz';

const IN = 0; // the columns of the calls table
const OUT = 1;
const GATE = 2;

interface Step {
  op: string;
  n?: number;
  text?: string;
  to?: string;
  gate: string;
  gate_n?: number;
  gate_word?: string;
}

/** The words of a text, split at whitespace. */
function split(text: string): string[] {
  return text.split(/\s+/).filter((w) => w !== '');
}

/** The stand-in for one model call: apply the step's rule to the words of the text. */
function scriptedStep(step: Step, text: string): string {
  let words = split(text);
  const op = step.op;
  if (op === 'first') {
    // keep the first n words, as a crude summary
    words = words.slice(0, step.n);
  } else if (op === 'upper') {
    // capitals, as a headline
    words = words.map((word) => word.toUpperCase());
  } else if (op === 'append') {
    // add fixed words at the end
    words = [...words, ...split(step.text!)];
  } else if (op === 'drop') {
    // remove every copy of a word
    words = words.filter((word) => word !== step.text);
  } else if (op === 'swap') {
    // replace a word by another
    words = words.map((word) => (word === step.text ? step.to! : word));
  }
  return words.join(' ');
}

/** The check after a step: plain code, not a model. */
function gatePasses(step: Step, text: string): boolean {
  const words = split(text);
  const gate = step.gate;
  if (gate === 'max') {
    return words.length <= step.gate_n!;
  }
  if (gate === 'min') {
    return words.length >= step.gate_n!;
  }
  if (gate === 'has') {
    return words.includes(step.gate_word!);
  }
  if (gate === 'lacks') {
    return !words.includes(step.gate_word!);
  }
  return true; // "none": no check
}

/** A gate as a few words, to label the edge it guards. */
function gateText(step: Step): string {
  const gate = step.gate;
  if (gate === 'max') {
    return `at most ${step.gate_n} words`;
  }
  if (gate === 'min') {
    return `at least ${step.gate_n} words`;
  }
  if (gate === 'has') {
    return `has ${step.gate_word}`;
  }
  if (gate === 'lacks') {
    return `no ${step.gate_word}`;
  }
  return 'no check';
}

/** Run the chain on the text in `data`. Node 0 of the graph is the input, node k the k-th step and
 * the last node the output. Return the number of the step whose gate failed (0 if none did), the
 * text at the end, and the tokens used (words read plus words written, over the calls made). */
function promptChain(g: TracedGraph, data: TracedText, calls: TracedGrid, t: Tracer, steps: Step[]): [number, string, number] {
  const n = steps.length;
  for (let k = 0; k < n; k++) {
    g.labelEdge(k + 1, k + 2, gateText(steps[k]));
  }
  g.markNode(0, 'done');
  let tokens = 0;
  for (let k = 0; k < n; k++) {
    const node = k + 1;
    g.markEdge(node - 1, node, 'path');
    g.markNode(node, 'active');
    const before = data.toString();
    const after = scriptedStep(steps[k], before);
    data.splice(0, before.length, after);
    const row = calls.addRow(g.label(node));
    calls.set(row, IN, split(before).length);
    calls.set(row, OUT, split(after).length);
    tokens += split(before).length + split(after).length;
    t.set('tokens used', tokens);
    if (!gatePasses(steps[k], after)) {
      calls.setText(row, GATE, 'fail');
      calls.mark(row, GATE, 'rejected');
      g.markNode(node, 'rejected');
      g.markEdge(node, node + 1, 'rejected');
      const skipped = n - node;
      if (skipped === 0) {
        t.note(`The gate after ${g.label(node)} fails (${gateText(steps[k])}): nothing is delivered`);
      } else {
        t.note(
          `The gate after ${g.label(node)} fails (${gateText(steps[k])}): the chain stops, ` +
            `and the ${skipped} later ${skipped === 1 ? 'step is' : 'steps are'} never called`,
        );
      }
      return [node, after, tokens];
    }
    calls.setText(row, GATE, 'ok');
    calls.mark(row, GATE, 'done');
    g.markNode(node, 'done');
  }
  g.markEdge(n, n + 1, 'path');
  g.markNode(n + 1, 'done');
  return [0, data.toString(), tokens];
}

interface Input {
  graph: GraphSpec;
  text: string;
  steps: Step[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Running');
  t.legend('done', 'Passed');
  t.legend('rejected', 'Stopped at the gate');
  t.legend('path', 'Handed on');
  const g = t.graph('chain', input.graph);
  const data = t.text('data', input.text);
  const calls = t.table('calls', [], ['in', 'out', 'gate']);
  promptChain(g, data, calls, t, input.steps);
}
