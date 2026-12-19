// Secret scanning by entropy: split each line into tokens and look for the ones that could be a key or
// a password. Two rules flag a token: it starts with a prefix that known kinds of key carry, or it is long
// and its characters are spread so evenly (high Shannon entropy per character) that it looks random.
// English words and identifiers repeat a few letters; random keys do not.
import { fmath, type TracedGrid, type TracedText, type Tracer } from '#algoviz';

const LN2 = 0.6931471805599453;
const SEPARATORS = ' \t=:,;"\'()[]{}<>'; // what ends a token
const LENGTH = 0; // the columns of the table
const DISTINCT = 1;
const ENTROPY = 2;
const PREFIX = 3;
const FLAGGED = 4;

/** Shannon entropy in bits per character: the sum over the distinct characters of -p * log2(p),
 * where p is the share of the token's characters that are that one. */
function entropy(token: string): number {
  const counts = new Array<number>(128).fill(0);
  for (let i = 0; i < token.length; i++) {
    counts[token.charCodeAt(i)] += 1;
  }
  let bits = 0.0;
  for (let code = 0; code < 128; code++) {
    if (counts[code] > 0) {
      const p = counts[code] / token.length;
      bits -= p * (fmath.log(p) / LN2);
    }
  }
  return bits;
}

/** How many different characters the token uses. */
function distinct(token: string): number {
  const seen = new Array<boolean>(128).fill(false);
  let count = 0;
  for (let i = 0; i < token.length; i++) {
    const code = token.charCodeAt(i);
    if (!seen[code]) {
      seen[code] = true;
      count += 1;
    }
  }
  return count;
}

/** The tokens of a line as [start, end] positions, end exclusive. */
function tokens(line: string): [number, number][] {
  const found: [number, number][] = [];
  let start = -1;
  for (let i = 0; i < line.length + 1; i++) {
    if (i < line.length && !SEPARATORS.includes(line[i])) {
      if (start < 0) {
        start = i;
      }
    } else if (start >= 0) {
      found.push([start, i]);
      start = -1;
    }
  }
  return found;
}

class Scanner {
  readonly prefixes: string[];
  readonly minLength: number; // shorter tokens are not looked at
  readonly threshold: number; // bits per character at which a long token is flagged
  readonly t: Tracer;
  readonly view: TracedText;
  readonly table: TracedGrid;
  readonly flagged: string[] = [];

  constructor(firstLine: string, prefixes: string[], minLength: number, threshold: number, t: Tracer) {
    this.prefixes = prefixes;
    this.minLength = minLength;
    this.threshold = threshold;
    this.t = t;
    this.view = t.text('line', firstLine);
    this.table = t.table('candidates', [], ['length', 'distinct', 'entropy', 'prefix', 'flagged']);
  }

  /** Show the line, step through its tokens, and judge each one long enough to be a secret. */
  scanLine(number: number, line: string): void {
    this.t.set('line number', number);
    if (number > 1) {
      this.view.splice(0, this.view.size(), line);
    }
    for (const [start, end] of tokens(line)) {
      const token = line.slice(start, end);
      this.view.range('token', start, end - 1);
      if (token.length < this.minLength) {
        continue;
      }
      const row = this.table.addRow(token.length <= 10 ? token : token.slice(0, 8) + '..');
      const bits = entropy(token);
      this.table.set(row, LENGTH, token.length);
      this.table.set(row, DISTINCT, distinct(token));
      this.table.setReal(row, ENTROPY, bits);
      const reason = this.judge(token, bits);
      this.table.setText(row, PREFIX, reason === 'prefix' ? 'yes' : 'no');
      if (reason === 'pass') {
        this.table.setText(row, FLAGGED, 'no');
        this.table.mark(row, FLAGGED, 'done');
      } else {
        this.table.setText(row, FLAGGED, 'yes');
        this.table.mark(row, FLAGGED, 'rejected');
        for (let i = start; i < end; i++) {
          this.view.mark(i, 'rejected');
        }
        this.flagged.push(token);
        this.t.set('flagged', this.flagged.length);
      }
    }
    this.view.range('token', 0, -1);
  }

  /** Why the token is flagged ("prefix" or "entropy"), or "pass". */
  judge(token: string, bits: number): string {
    for (const prefix of this.prefixes) {
      if (token.startsWith(prefix)) {
        return 'prefix';
      }
    }
    if (bits >= this.threshold) {
      return 'entropy';
    }
    return 'pass';
  }
}

interface Input {
  lines: string[];
  prefixes: string[];
  min_length: number;
  threshold: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Flagged');
  t.legend('done', 'Passed');
  const scanner = new Scanner(input.lines[0], input.prefixes, input.min_length, input.threshold, t);
  t.set('flagged', 0);
  input.lines.forEach((line, number) => scanner.scanLine(number + 1, line));
  const count = scanner.flagged.length;
  if (count === 0) {
    t.note('Nothing is flagged: the commit goes through');
  } else if (count === 1) {
    t.note('1 token is flagged: the commit is stopped until someone looks at it');
  } else {
    t.note(`${count} tokens are flagged: the commit is stopped until someone looks at them`);
  }
}
