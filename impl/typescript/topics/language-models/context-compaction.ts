// Context compaction: a conversation fills a context window one turn at a time. Nothing is done
// until the window overflows and the oldest turns fall out; or, past a threshold, the old turns are
// replaced by a short summary; or only the stale tool results are cleared (context editing).
//
// No language model runs here. The summary is a stand-in: `scriptedSummary` keeps the turns the
// script flags as decisions, one short line each, and forgets the rest.
import type { TracedArray, Tracer } from '#algoviz';

/** Stand-in for a model writing a summary: one line of `lineTokens` tokens per decision kept. */
function scriptedSummary(decisions: number[], lineTokens: number): number {
  return lineTokens * decisions.length;
}

interface Turn {
  kind: string;
  tokens: number;
  decision?: string;
}

interface Input {
  window: number;
  threshold: number;
  keep_recent: number;
  strategy: string;
  summary_line_tokens: number;
  placeholder_tokens: number;
  turns: Turn[];
}

/** What the model would be sent: one slot per turn, holding the tokens that turn still costs. */
class Context {
  t: Tracer;
  turns: Turn[];
  window: number; // the most tokens the model can be sent
  threshold: number; // compact when the context passes this
  keepRecent: number; // the newest turns are never compacted
  lineTokens: number;
  placeholder: number; // what a cleared tool result still costs
  slots: TracedArray;
  held: number[]; // tokens each slot holds now
  remembers: number[][]; // the decisions each slot still carries
  oldest = 0; // every slot before this one is empty
  folded = -1; // the last slot a summary has replaced
  total = 0;
  lost = 0; // decisions no longer anywhere in the context

  constructor(input: Input, t: Tracer) {
    this.t = t;
    this.turns = input.turns;
    this.window = input.window;
    this.threshold = input.threshold;
    this.keepRecent = input.keep_recent;
    this.lineTokens = input.summary_line_tokens;
    this.placeholder = input.placeholder_tokens;
    const n = this.turns.length;
    this.slots = t.array('context', new Array<number>(n).fill(0));
    this.slots.extent(0, n);
    this.held = new Array<number>(n).fill(0);
    this.remembers = Array.from({ length: n }, () => []);
  }

  /** Turn i joins the context. */
  add(i: number): void {
    const turn = this.turns[i];
    this.held[i] = turn.tokens;
    this.total += turn.tokens;
    this.slots.set(i, turn.tokens);
    if (turn.decision !== undefined) {
      this.remembers[i] = [i];
      this.slots.mark(i, 'done');
    } else if (turn.kind === 'tool') {
      this.slots.mark(i, 'visited');
    }
  }

  /** Cut slot j down to `keep` tokens. */
  empty(j: number, keep: number): void {
    this.total -= this.held[j] - keep;
    this.held[j] = keep;
    this.slots.set(j, keep);
    this.slots.mark(j, 'rejected');
  }

  /** The decisions slot j carried are gone from the context. */
  forget(j: number): void {
    for (const d of this.remembers[j]) {
      this.lost++;
      this.t.note(`Lost with turn ${d}: "${this.turns[d].decision}"`);
    }
    this.remembers[j] = [];
  }

  /** Replace everything older than the last `keepRecent` turns by one summary block. */
  summarise(i: number): boolean {
    const cut = i - this.keepRecent; // the last slot to fold into the summary
    if (cut <= this.folded) {
      return false;
    }
    const before = this.total;
    let decisions: number[] = [];
    for (let j = this.oldest; j < cut + 1; j++) {
      decisions = decisions.concat(this.remembers[j]);
      this.remembers[j] = [];
      if (this.held[j] > 0) {
        this.empty(j, 0);
      }
    }
    const size = scriptedSummary(decisions, this.lineTokens);
    if (size > 0) {
      this.held[cut] = size;
      this.total += size;
      this.remembers[cut] = decisions;
      this.slots.set(cut, size);
      this.slots.mark(cut, 'target');
    }
    this.oldest = cut;
    this.folded = cut;
    this.t.note(
      `Over the threshold at ${before} tokens: everything up to turn ${cut} is replaced by a ` +
        `summary block of ${size} tokens. Context is now ${this.total}`,
    );
    return true;
  }

  /** Context editing: cut every tool result older than the last `keepRecent` turns down to a placeholder. */
  clearToolResults(i: number): boolean {
    const before = this.total;
    for (let j = this.oldest; j < i - this.keepRecent + 1; j++) {
      if (this.turns[j].kind === 'tool' && this.held[j] > this.placeholder) {
        this.empty(j, this.placeholder);
        this.forget(j);
      }
    }
    if (this.total === before) {
      return false;
    }
    this.t.note(
      `Over the threshold at ${before} tokens: old tool results are cleared, the conversation ` +
        `stays. Context is now ${this.total}`,
    );
    return true;
  }

  /** The window is full: the oldest slots fall out until the rest fits. */
  truncate(i: number): boolean {
    if (this.total <= this.window) {
      return false;
    }
    const before = this.total;
    while (this.total > this.window && this.oldest < i) {
      if (this.held[this.oldest] > 0) {
        this.empty(this.oldest, 0);
      }
      this.forget(this.oldest);
      this.oldest++;
    }
    this.t.note(
      `${before} tokens do not fit the window of ${this.window}: the oldest turns are dropped. ` +
        `Context is now ${this.total}`,
    );
    return true;
  }
}

/** Play the scripted conversation through the context window with the input's strategy. */
function converse(input: Input, t: Tracer): Context {
  const strategy = input.strategy;
  const context = new Context(input, t);
  const series = strategy === 'none' ? ['context', 'window'] : ['context', 'threshold', 'window'];
  const chart = t.plot('context size', series, 'turn', 'tokens');
  let decisions = 0;
  for (let i = 0; i < context.turns.length; i++) {
    context.add(i);
    if (context.turns[i].decision !== undefined) {
      decisions++;
    }
    chart.add('context', i, context.total);
    if (strategy !== 'none') {
      chart.add('threshold', i, context.threshold);
    }
    chart.add('window', i, context.window);
    let changed = false;
    if (strategy === 'summarise' && context.total > context.threshold) {
      changed = context.summarise(i);
    } else if (strategy === 'clear-tool-results' && context.total > context.threshold) {
      changed = context.clearToolResults(i);
    }
    if (context.truncate(i)) {
      changed = true;
    }
    if (changed) {
      chart.add('context', i + 0.5, context.total);
    }
    t.set('context tokens', context.total);
    if (context.turns[i].decision !== undefined || changed) {
      t.set('decisions kept', `${decisions - context.lost} of ${decisions}`);
    }
  }
  return context;
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Tool result');
  t.legend('done', 'Decision');
  t.legend('target', 'Summary');
  t.legend('rejected', 'Cleared or dropped');
  converse(input, t);
}
