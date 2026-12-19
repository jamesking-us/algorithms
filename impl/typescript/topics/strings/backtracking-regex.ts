// Regular expressions by backtracking: try one way to match, and when it fails, go back and try the next.
import type { TracedText, Tracer } from '#algoviz';

/**
 * Matches a whole text against an expression of characters, `.` and the repetitions `*`, `+` and `?`.
 *
 * A repetition applies to the single character or `.` before it. Repetitions are greedy:
 * they try to take as many characters as they can, and give them back one at a time.
 */
class Matcher {
  private readonly regex: TracedText;
  private readonly text: TracedText;
  private readonly t: Tracer;
  private calls = 0;

  constructor(regex: TracedText, text: TracedText, t: Tracer) {
    this.regex = regex;
    this.text = text;
    this.t = t;
  }

  /** Does the character or `.` at regex[r] match text[i]? */
  private one(r: number, i: number): boolean {
    if (i >= this.text.size()) {
      return false;
    }
    if (this.regex.peek(r) === '.') {
      return true;
    }
    return this.regex.equal(r, this.text, i);
  }

  /** Does regex[r:] match all of text[i:]? Tries each choice in turn, most greedy first. */
  private matchHere(r: number, i: number): boolean {
    this.calls += 1;
    this.t.enter('match', { r, i });
    this.t.set('calls', this.calls);
    this.regex.pointer('r', r);
    this.text.pointer('i', i);
    const found = this.attempt(r, i);
    this.t.exit();
    return found;
  }

  private attempt(r: number, i: number): boolean {
    if (r === this.regex.size()) {
      return i === this.text.size(); // the expression is used up: the text must be too
    }
    const op = r + 1 < this.regex.size() ? this.regex.peek(r + 1) : '';
    if (!['?', '*', '+'].includes(op)) { // a single character or `.`
      return this.one(r, i) && this.matchHere(r + 1, i + 1);
    }
    // A repetition: the range named after it shows the characters it has taken.
    const piece = `${this.regex.peek(r)}${op} at ${r}`;
    if (op === '?') { // take one, or else take none
      if (this.one(r, i)) {
        this.text.range(piece, i, i);
        if (this.matchHere(r + 2, i + 1)) {
          return true;
        }
        this.text.range(piece, i, i - 1);
      }
      return this.matchHere(r + 2, i);
    }
    // * and +: take as many as possible, then give them back one at a time.
    const fewest = op === '+' ? 1 : 0;
    let most = 0;
    while (this.one(r, i + most)) {
      most += 1;
    }
    for (let taken = most; taken >= fewest; taken--) {
      this.text.range(piece, i, i + taken - 1); // empty, and so not shown, when nothing is taken
      if (this.matchHere(r + 2, i + taken)) {
        return true;
      }
    }
    if (fewest > 0) {
      this.text.range(piece, i, i - 1); // + never tries taking none, so its range is still showing
    }
    return false;
  }

  matches(): boolean {
    const found = this.matchHere(0, 0);
    this.regex.pointer('r', -1);
    this.text.pointer('i', -1);
    if (found) {
      this.text.range('match', 0, this.text.size() - 1);
      this.t.note(`It matches, after ${this.calls} calls`);
    } else {
      this.t.note(`Every choice has been tried, in ${this.calls} calls: no match`);
    }
    return found;
  }
}

interface Input {
  regex: string;
  text: string;
}

export function run(input: Input, t: Tracer): void {
  const regex = t.text('regex', input.regex);
  const text = t.text('text', input.text);
  new Matcher(regex, text, t).matches();
}
