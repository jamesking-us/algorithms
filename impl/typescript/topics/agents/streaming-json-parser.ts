// Parsing streamed tool arguments: the JSON object of a tool call arrives in fragments that cut it
// anywhere, even inside a string escape or a number. An incremental parser reads one character at a time,
// keeping a state and a stack of the containers still open, so that after every fragment it can say which
// top-level fields are complete and usable, which is still arriving, and, if the stream stops or breaks,
// exactly where.
import type { TracedGrid, TracedStack, Tracer } from '#algoviz';

const STATUS = 0; // the columns of the fields table
const CHARS = 1;
const SPACE = ' \t\n\r';
const DIGITS = '0123456789';
const HEX = '0123456789abcdefABCDEF';
const ENDED_NUMBER = ['zero', 'integer', 'fraction', 'exponent digits']; // states in which a number may stop
const IN_NUMBER = ['minus', 'zero', 'integer', 'point', 'fraction', 'exponent', 'exponent sign', 'exponent digits'];

/** A JSON parser that can be fed one character at a time. Its whole memory is `state`, the stack of
 * open containers and a few counters, so it can stop after any character and go on with the next. */
class StreamParser {
  readonly stack: TracedStack<string>; // "{" or "[" for every container still open, innermost on top
  readonly fields: TracedGrid;
  readonly names: string[]; // the top-level fields: the rows of the table
  readonly values: string[]; // the text of each complete value, "" until then
  state = 'start';
  readonly text: string[] = []; // everything received so far, one character at a time
  error = ''; // what was expected where the input went wrong
  isKey = false; // the string being read is a key, not a value
  keyStart = 0;
  literal = ''; // the rest of true, false or null still to come
  hexLeft = 0; // hexadecimal digits of a unicode escape still to come
  keyRow = -1; // the row of the top-level key read last
  field = -1; // the row of the top-level field whose value is arriving, -1 between values
  valueStart = 0;
  numberStart = 0;

  constructor(stack: TracedStack<string>, fields: TracedGrid, names: string[]) {
    this.stack = stack;
    this.fields = fields;
    this.names = [...names];
    this.values = names.map(() => '');
  }

  /** The text received from position `start` up to (not including) `end`. */
  slice(start: number, end: number = this.text.length): string {
    return this.text.slice(start, end).join('');
  }

  /** Consume one character. False if no JSON object can continue this way. */
  feed(ch: string): boolean {
    const pos = this.text.length;
    this.text.push(ch);
    if (IN_NUMBER.includes(this.state)) {
      if (this.number(ch)) {
        return true;
      }
      if (!ENDED_NUMBER.includes(this.state)) {
        return this.fail('a digit');
      }
      this.endValue(pos); // the number ended before this character, which is still to be dealt with
    }
    const state = this.state;
    if (state === 'string') {
      if (ch === '"') {
        if (this.isKey) {
          this.endKey(pos);
        } else {
          this.endValue(pos + 1);
        }
      } else if (ch === '\\') {
        this.state = 'escape';
      } else if (ch < ' ') {
        return this.fail('no control character inside a string');
      }
      return true;
    }
    if (state === 'escape') {
      if (ch === 'u') {
        this.state = 'unicode';
        this.hexLeft = 4;
      } else if ('"\\/bfnrt'.includes(ch)) {
        this.state = 'string';
      } else {
        return this.fail('one of " \\ / b f n r t u after a backslash');
      }
      return true;
    }
    if (state === 'unicode') {
      if (!HEX.includes(ch)) {
        return this.fail('a hexadecimal digit');
      }
      this.hexLeft -= 1;
      if (this.hexLeft === 0) {
        this.state = 'string';
      }
      return true;
    }
    if (state === 'literal') {
      if (ch !== this.literal[0]) {
        return this.fail(`"${this.literal[0]}"`);
      }
      this.literal = this.literal.slice(1);
      if (this.literal === '') {
        this.endValue(pos + 1);
      }
      return true;
    }
    if (SPACE.includes(ch)) {
      // between tokens, white space means nothing
      return true;
    }
    if (state === 'start') {
      if (ch !== '{') {
        return this.fail('{ to open the arguments');
      }
      this.stack.push('{');
      this.state = 'first key';
    } else if (state === 'first key' || state === 'key') {
      if (ch === '"') {
        this.isKey = true;
        this.keyStart = pos + 1;
        this.state = 'string';
      } else if (ch === '}' && state === 'first key') {
        this.close(pos);
      } else {
        return this.fail('a key in double quotes' + (state === 'first key' ? ' or }' : ''));
      }
    } else if (state === 'colon') {
      if (ch !== ':') {
        return this.fail(':');
      }
      this.state = 'value';
    } else if (state === 'value' || state === 'first item') {
      if (ch === ']' && state === 'first item') {
        this.close(pos);
      } else {
        return this.beginValue(ch, pos);
      }
    } else if (state === 'after value') {
      const inside = this.stack.top();
      if (ch === ',') {
        this.state = inside === '{' ? 'key' : 'value';
      } else if ((ch === '}' && inside === '{') || (ch === ']' && inside === '[')) {
        this.close(pos);
      } else {
        return this.fail(inside === '{' ? ', or }' : ', or ]');
      }
    } else {
      // state === "end"
      return this.fail('nothing after the closing }');
    }
    return true;
  }

  beginValue(ch: string, pos: number): boolean {
    if (this.stack.size() === 1) {
      // directly inside the arguments object: a field's value starts here
      this.field = this.keyRow;
      this.valueStart = pos;
      this.values[this.field] = '';
      this.fields.setText(this.field, STATUS, 'part');
      this.fields.mark(this.field, STATUS, 'active');
    }
    if (ch === '"') {
      this.isKey = false;
      this.state = 'string';
    } else if (ch === '{') {
      this.stack.push('{');
      this.state = 'first key';
    } else if (ch === '[') {
      this.stack.push('[');
      this.state = 'first item';
    } else if (ch === '-' || DIGITS.includes(ch)) {
      this.numberStart = pos;
      this.state = ch === '-' ? 'minus' : ch === '0' ? 'zero' : 'integer';
    } else if (ch === 't') {
      this.state = 'literal';
      this.literal = 'rue';
    } else if (ch === 'f') {
      this.state = 'literal';
      this.literal = 'alse';
    } else if (ch === 'n') {
      this.state = 'literal';
      this.literal = 'ull';
    } else {
      return this.fail('a value');
    }
    return true;
  }

  /** Take the next character of a number if it can be one. A number is an optional minus, then 0 or
   * digits that do not start with 0, then optionally a point and digits, then optionally an exponent. */
  number(ch: string): boolean {
    const state = this.state;
    const digit = DIGITS.includes(ch);
    if (state === 'minus') {
      if (!digit) {
        return false;
      }
      this.state = ch === '0' ? 'zero' : 'integer';
    } else if (state === 'zero' || state === 'integer' || state === 'fraction') {
      if (digit && state !== 'zero') {
        return true;
      }
      if (ch === '.' && state !== 'fraction') {
        this.state = 'point';
      } else if (ch === 'e' || ch === 'E') {
        this.state = 'exponent';
      } else {
        return false;
      }
    } else if (state === 'point') {
      if (!digit) {
        return false;
      }
      this.state = 'fraction';
    } else if (state === 'exponent' && (ch === '+' || ch === '-')) {
      this.state = 'exponent sign';
    } else {
      // after the e, after its sign, or among the exponent's digits
      if (!digit) {
        return false;
      }
      this.state = 'exponent digits';
    }
    return true;
  }

  endKey(pos: number): void {
    this.state = 'colon';
    if (this.stack.size() !== 1) {
      return;
    }
    const name = this.slice(this.keyStart, pos);
    this.keyRow = -1;
    for (let row = 0; row < this.names.length; row++) {
      if (this.names[row] === name) {
        this.keyRow = row;
      }
    }
    if (this.keyRow < 0) {
      // a field nobody announced
      this.keyRow = this.fields.addRow(name);
      this.names.push(name);
      this.values.push('');
    }
  }

  /** A value is complete; `end` is the position just after its last character. */
  endValue(end: number): void {
    this.state = 'after value';
    if (this.stack.size() === 1) {
      this.values[this.field] = this.slice(this.valueStart, end);
      this.fields.setText(this.field, STATUS, 'done');
      this.fields.mark(this.field, STATUS, 'done');
      this.fields.set(this.field, CHARS, end - this.valueStart);
      this.field = -1;
    }
  }

  close(pos: number): void {
    this.stack.pop();
    if (this.stack.empty()) {
      this.state = 'end';
    } else {
      this.endValue(pos + 1);
    }
  }

  fail(expected: string): boolean {
    this.error = expected;
    return false;
  }
}

/** Feed the fragments to a parser. Return how it ended ("complete", "cut off" or "malformed"), the
 * names of the fields, their values ("" for a field that is not complete), and the position of the
 * character that was rejected (-1 if none was). */
function parseStream(fragments: string[], names: string[], t: Tracer): [string, string[], string[], number] {
  const pieces = fragments.map((fragment) => [...fragment]);
  let width = 1;
  for (const piece of pieces) {
    width = Math.max(width, piece.length);
  }
  const stream = t.table(
    'stream',
    [],
    Array.from({ length: width }, (_, c) => String(c + 1)),
  );
  const stack = t.symbolStack('open containers');
  const fields = t.table('fields', names, ['status', 'chars']);
  for (let row = 0; row < names.length; row++) {
    fields.setText(row, STATUS, '-');
  }
  const parser = new StreamParser(stack, fields, names);
  let warned = false;
  for (let k = 0; k < pieces.length; k++) {
    const piece = pieces[k];
    const row = stream.addRow(`fragment ${k + 1}`);
    piece.forEach((ch, c) => stream.setText(row, c, ch));
    for (let c = 0; c < piece.length; c++) {
      const ch = piece[c];
      if (!parser.feed(ch)) {
        stream.mark(row, c, 'rejected');
        const bad = parser.text.length - 1;
        if (parser.field >= 0) {
          fields.setText(parser.field, STATUS, 'bad');
          fields.mark(parser.field, STATUS, 'rejected');
        }
        t.note(`Malformed at character ${bad + 1}: "${ch}" where the parser expected ${parser.error}. The call is rejected`);
        return ['malformed', parser.names, parser.values, bad];
      }
      stream.mark(row, c, 'visited');
    }
    t.set('complete fields', parser.values.filter((value) => value !== '').length);
    if (parser.field >= 0) {
      fields.set(parser.field, CHARS, parser.text.length - parser.valueStart);
    }
    if (ENDED_NUMBER.includes(parser.state) && k + 1 < pieces.length && !warned) {
      warned = true;
      t.note(
        `The fragment ends with the number ${parser.slice(parser.numberStart)}, but more digits may ` +
          'follow: a number is complete only when the character after it arrives',
      );
    }
  }
  if (parser.state === 'end') {
    t.note('The closing } arrived: every field is complete and the call can run');
    return ['complete', parser.names, parser.values, -1];
  }
  if (parser.field >= 0) {
    fields.setText(parser.field, STATUS, 'cut');
    fields.mark(parser.field, STATUS, 'rejected');
  }
  const usable = parser.names.filter((_, row) => parser.values[row] !== '');
  const cut = parser.field >= 0 ? `"${parser.names[parser.field]}" was cut short and must be discarded` : 'it ends between fields';
  t.note(
    `The stream stopped with ${stack.size()} ${stack.size() === 1 ? 'container' : 'containers'} open: ${cut}. ` +
      `Complete: ${usable.length > 0 ? usable.join(', ') : 'nothing'}`,
  );
  return ['cut off', parser.names, parser.values, -1];
}

interface Input {
  fragments: string[];
  fields: string[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Read');
  t.legend('active', 'Arriving');
  t.legend('done', 'Complete');
  t.legend('rejected', 'Rejected');
  parseStream(input.fragments, input.fields, t);
}
