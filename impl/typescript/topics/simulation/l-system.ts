// L-systems: rewrite every symbol of a word by its rule, generation after generation, then draw the word with a turtle.
//
// The rules are applied to all symbols at once; a symbol with no rule is copied. The turtle reads
// the final word: F and G draw a step forward, + and - turn left and right by a fixed angle,
// [ saves the turtle's position and heading on a stack and ] returns to the saved state, which
// is how a word draws branches. Other symbols only steer the rewriting.
import { fmath, type PlaneSpec, type TracedPlane, type TracedStack, type TracedText, type Tracer } from '#algoviz';

const LONGEST_SHOWN = 20; // longer words are rewritten without being shown

/** Round to nine decimals, so that 16.000000000000004 is 16 and the dust of cos(90°) does not pile up. */
function snap(v: number): number {
  return Math.floor(v * 1e9 + 0.5) / 1e9;
}

/** One generation: every symbol replaced by its rule, all at once. */
function rewrite(word: string, rules: Map<string, string>): string {
  return [...word].map((symbol) => rules.get(symbol) ?? symbol).join('');
}

/** The same, symbol by symbol, on texts that are shown. */
function rewriteShown(before: TracedText, after: TracedText, rules: Map<string, string>): void {
  for (let i = 0; i < before.size(); i++) {
    const symbol = before.get(i);
    after.append(rules.get(symbol) ?? symbol);
  }
}

/** Rewrite the axiom `generations` times. Returns the word and, if it is short enough to be shown, its text. */
function grow(t: Tracer, axiom: string, rules: Map<string, string>, generations: number): [string, TracedText | null] {
  const first = t.text('generation 0', axiom);
  let shown: TracedText | null = first;
  let word = axiom;
  for (let generation = 1; generation <= generations; generation++) {
    const after = rewrite(word, rules);
    if (shown !== null && after.length <= LONGEST_SHOWN) {
      const text = t.text(`generation ${generation}`, '');
      text.align(first, 0);
      rewriteShown(shown, text, rules);
      shown = text;
    } else if (shown !== null) {
      t.note(`Generation ${generation} has ${after.length} symbols: too long to show, so it is rewritten off screen.`);
      shown = null;
    }
    word = after;
    t.set('generation', generation);
    t.set('symbols', word.length);
  }
  return [word, shown];
}

/** Walk the turtle along the word, one unit per step. Returns the number of steps drawn. */
function draw(
  plane: TracedPlane,
  saved: TracedStack<number>,
  word: string,
  text: TracedText | null,
  angle: number,
  heading: number,
): number {
  const turn = (angle * fmath.PI) / 180.0;
  let direction = (heading * fmath.PI) / 180.0;
  let x = 0.0; // the turtle is at the end of the line being drawn
  let y = 0.0;
  let stroke = 0;
  plane.extend('stroke 0', x, y);
  const states: [number, number, number][] = []; // what each point on the saved stack stands for
  let steps = 0;
  for (let i = 0; i < word.length; i++) {
    const symbol = word[i];
    if (text !== null) {
      text.pointer('turtle', i);
    }
    if (symbol === 'F' || symbol === 'G') {
      x = snap(x + fmath.cos(direction));
      y = snap(y + fmath.sin(direction));
      plane.extend(`stroke ${stroke}`, x, y);
      steps++;
    } else if (symbol === '+') {
      direction += turn; // turn left
    } else if (symbol === '-') {
      direction -= turn; // turn right
    } else if (symbol === '[') {
      states.push([x, y, direction]);
      saved.push(plane.add(x, y)); // a dot marks the saved position
    } else if (symbol === ']') {
      [x, y, direction] = states.pop()!;
      plane.remove(saved.pop());
      stroke++; // the turtle jumped back: the next steps start a new line
      plane.extend(`stroke ${stroke}`, x, y);
    }
  }
  if (text !== null) {
    text.pointer('turtle', -1);
  }
  return steps;
}

interface Input {
  axiom: string;
  rules: [string, string][];
  angle: number;
  heading: number;
  generations: number;
  plane: PlaneSpec;
}

export function run(input: Input, t: Tracer): void {
  const rules = new Map<string, string>(input.rules);
  const [word, text] = grow(t, input.axiom, rules, input.generations);
  const plane = t.plane('drawing', input.plane);
  const saved = t.stack('saved');
  const steps = draw(plane, saved, word, text, input.angle, input.heading);
  t.set('steps drawn', steps);
}
