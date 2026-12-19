// The agent loop: call the model, run the tools it asks for, append the results to the transcript, and
// repeat until the model answers without a tool call or the harness stops the loop (a turn limit, or the
// same call returning the same result several times in a row). The model here is a stand-in: a short
// table of rules that looks only at the results of the last turn. A token is a word.
import type { TracedGrid, Tracer } from '#algoviz';

const ROLE = 0; // the columns of the transcript
const TOKENS = 1;
const CONTEXT = 2;
const HITS = 0; // the columns of the files table
const READS = 1;
const FIRED = 0; // the column of the rules table
const ROLE_MARK = new Map<string, string>([
  ['user', 'target'],
  ['model', 'active'],
  ['tool', 'visited'],
]);

interface Rule {
  after: string;
  has: string;
  calls: string[][];
  answer: string;
}

/** The words of a text, split at whitespace. */
function split(text: string): string[] {
  return text.split(/\s+/).filter((w) => w !== '');
}

/** The value of a word of one to six digits, or -1 if it is anything else. */
function number(word: string): number {
  if (!(word.length >= 1 && word.length <= 6)) {
    return -1;
  }
  let value = 0;
  for (const ch of word) {
    if (!('0' <= ch && ch <= '9')) {
      return -1;
    }
    value = value * 10 + (ch.charCodeAt(0) - 48);
  }
  return value;
}

/** Replace a placeholder: "$2" stands for the second word of the last results, "?" if there is none. */
function fill(word: string, seen: string[]): string {
  if (word.length === 2 && word[0] === '$' && '1' <= word[1] && word[1] <= '9') {
    const k = word.charCodeAt(1) - 49;
    return k < seen.length ? seen[k] : '?';
  }
  return word;
}

/** A rule as one line of text, for the rules table. */
function describe(rule: Rule): string {
  let when = 'after ' + rule.after;
  if (rule.has !== '') {
    when += ' with ' + rule.has;
  }
  if (rule.calls.length === 0) {
    return when + ': answer ' + rule.answer;
  }
  return when + ': ' + rule.calls.map((call) => call.join(' ')).join('; ');
}

/** The stand-in for a language model: the number of the first rule that fits what came last, or -1.
 * `after` is "user" or the tool whose result came last, and `seen` the words of the last results. */
function scriptedModel(rules: Rule[], after: string, seen: string[]): number {
  for (let k = 0; k < rules.length; k++) {
    const rule = rules[k];
    if (rule.after === after && (rule.has === '' || seen.includes(rule.has))) {
      return k;
    }
  }
  return -1;
}

/** A few named files, and the tools that work on them. */
class Environment {
  readonly names: string[];
  readonly contents: string[];
  readonly table: TracedGrid;

  constructor(t: Tracer, names: string[], contents: string[]) {
    this.names = names;
    this.contents = contents;
    this.table = t.table(
      'files',
      names.map((name, f) => `${name}: ${contents[f]}`),
      ['hits', 'reads'],
    );
  }

  /** Execute one tool call and return its result as text. */
  runTool(call: string[]): string {
    const tool = call[0];
    if (tool === 'search' && call.length === 2) {
      // the names of the files that hold the word
      const found: string[] = [];
      for (let f = 0; f < this.names.length; f++) {
        if (split(this.contents[f]).includes(call[1])) {
          this.table.set(f, HITS, this.table.value(f, HITS) + 1);
          found.push(this.names[f]);
        }
      }
      return found.length > 0 ? found.join(' ') : 'no match';
    }
    if (tool === 'read' && call.length === 2) {
      // the whole of one file
      for (let f = 0; f < this.names.length; f++) {
        if (this.names[f] === call[1]) {
          this.table.set(f, READS, this.table.value(f, READS) + 1);
          return this.contents[f];
        }
      }
      return 'no such file';
    }
    if (tool === 'add' && call.length === 3) {
      // the sum of two numbers
      const a = number(call[1]);
      const b = number(call[2]);
      return a >= 0 && b >= 0 ? String(a + b) : 'not a number';
    }
    return 'no such tool';
  }
}

/** Every message so far, in order. The whole of it is the context of the next model call. */
class Transcript {
  readonly t: Tracer;
  readonly table: TracedGrid;
  readonly messages: [string, string][] = [];
  context = 0; // tokens in the transcript

  constructor(t: Tracer) {
    this.t = t;
    this.table = t.table('transcript', [], ['role', 'tokens', 'context']);
  }

  /** Append a message and return its row. */
  add(role: string, content: string): number {
    this.messages.push([role, content]);
    const row = this.table.addRow(`${this.messages.length}: ${content}`);
    this.table.setText(row, ROLE, role);
    this.table.mark(row, ROLE, ROLE_MARK.get(role)!);
    const tokens = split(content).length;
    this.table.set(row, TOKENS, tokens);
    this.context += tokens;
    this.table.set(row, CONTEXT, this.context);
    this.t.set('context tokens', this.context);
    return row;
  }
}

/** Run the loop on one task. Return why it stopped ("answered", "max turns" or "doom loop"), the
 * answer ("" if there is none), the number of turns, and the transcript as (role, content) pairs. */
function agentLoop(
  t: Tracer,
  task: string,
  names: string[],
  contents: string[],
  rules: Rule[],
  maxTurns: number,
  repeatLimit: number,
): [string, string, number, [string, string][]] {
  const env = new Environment(t, names, contents);
  const ruleTable = t.table(
    'rules',
    rules.map((rule) => describe(rule)),
    ['fired'],
  );
  const transcript = new Transcript(t);
  transcript.add('user', task);
  let after = 'user'; // what the model is answering: the user, or the tool whose result came last
  let seen = split(task); // the words of the last results
  let turns = 0;
  let read = 0; // tokens the model has read over all its calls
  let previous = ''; // the calls and results of the turn before
  let repeats = 0;
  while (true) {
    if (turns === maxTurns) {
      t.note(`The turn limit of ${maxTurns} is reached: the harness stops the loop without an answer`);
      return ['max turns', '', turns, transcript.messages];
    }
    turns += 1;
    t.set('turn', turns);
    read += transcript.context; // every call reads the whole transcript again
    t.set('tokens read', read);
    const k = scriptedModel(rules, after, seen);
    if (k >= 0) {
      ruleTable.set(k, FIRED, ruleTable.value(k, FIRED) + 1);
    }
    if (k < 0 || rules[k].calls.length === 0) {
      // no tool call: this is the answer, and the loop ends
      const answer =
        k < 0
          ? 'I do not know'
          : split(rules[k].answer)
              .map((word) => fill(word, seen))
              .join(' ');
      const row = transcript.add('model', answer);
      transcript.table.mark(row, ROLE, 'done');
      return ['answered', answer, turns, transcript.messages];
    }
    const calls = rules[k].calls.map((call) => call.map((word) => fill(word, seen)));
    transcript.add('model', calls.map((call) => call.join(' ')).join('; '));
    if (calls.length > 1) {
      t.note(
        `One turn asks for ${calls.length} tool calls that do not depend on each other: ` +
          'the harness may run them at the same time',
      );
    }
    const results: string[] = [];
    let row = 0;
    for (const call of calls) {
      const result = env.runTool(call);
      row = transcript.add('tool', result);
      results.push(result);
    }
    const outcome = calls.map((call) => call.join(' ')).join('; ') + ' => ' + results.join('; ');
    repeats = outcome === previous ? repeats + 1 : 1;
    previous = outcome;
    if (repeats === repeatLimit) {
      transcript.table.mark(row, ROLE, 'rejected');
      t.note(
        `The same call has returned the same result ${repeats} times in a row: ` + 'the repeat detector stops the loop',
      );
      return ['doom loop', '', turns, transcript.messages];
    }
    after = calls[calls.length - 1][0];
    seen = split(results.join(' '));
  }
}

interface Input {
  files: [string, string][];
  task: string;
  rules: Rule[];
  max_turns: number;
  repeat_limit: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'User');
  t.legend('active', 'Model');
  t.legend('visited', 'Tool result');
  t.legend('done', 'Final answer');
  t.legend('rejected', 'Loop stopped');
  const names = input.files.map((file) => file[0]);
  const contents = input.files.map((file) => file[1]);
  agentLoop(t, input.task, names, contents, input.rules, input.max_turns, input.repeat_limit);
}
