// Reads a stated complexity such as "O(n log² n)" as a function of n, so that its shape can be drawn
// beside measured counts. Whatever it cannot read for certain it refuses: no curve is better than a wrong one.

/** Words after the closing bracket that say how the bound holds, and leave its shape alone. */
const QUALIFIER = /^(expected|amorti[sz]ed|on average)?$/;

const POWERS: Record<string, number> = { '²': 2, '³': 3 };

type F = (n: number) => number;

const TOKEN = /\s+|log₂|[a-zA-Z]+|\d+(?:\.\d+)?|[²³√·*×+^()]/y;

function tokens(text: string): string[] | null {
  const out: string[] = [];
  TOKEN.lastIndex = 0;
  while (TOKEN.lastIndex < text.length) {
    const found = TOKEN.exec(text);
    if (!found) return null;
    const word = found[0];
    if (!word.trim()) continue;
    if (/^[a-zA-Z]/.test(word) && !word.startsWith('log')) {
      // "nm" is n times m. Three letters or more are a word, such as "cells".
      if (word.length > 2) return null;
      out.push(...word);
    } else out.push(word === 'log₂' ? 'log' : word);
  }
  return out;
}

/** Thrown inside the reader for anything outside its grammar. */
class Unread extends Error {}

/**
 * The function of n inside "O(...)", or null when the text cannot be read: other letters than those
 * in `letters`, a quotient, an exponential, a remark that changes the meaning. Each letter stands for
 * something that grows in step with n, which is all that a shape needs.
 */
export function shapeOf(text: string, letters: Iterable<string> = ['n']): F | null {
  const whole = /^O\((.*)\)([^()]*)$/.exec(text.trim());
  if (!whole || !QUALIFIER.test(whole[2].trim())) return null;
  const list = tokens(whole[1]);
  if (!list?.length) return null;
  const known = new Set(letters);
  let at = 0;

  const sum = (): F => {
    const terms = [product()];
    while (list[at] === '+') {
      at += 1;
      terms.push(product());
    }
    return (n) => terms.reduce((total, f) => total + f(n), 0);
  };
  const product = (): F => {
    const factors = [factor()];
    while (at < list.length && list[at] !== '+' && list[at] !== ')') {
      if ('·*×'.includes(list[at])) at += 1;
      factors.push(factor());
    }
    return (n) => factors.reduce((total, f) => total * f(n), 1);
  };
  /** A power written after `f`, if there is one. */
  const raised = (f: F): F => {
    let power = POWERS[list[at]];
    if (power) at += 1;
    else if (list[at] === '^') {
      power = Number(list[at + 1]);
      if (!Number.isFinite(power)) throw new Unread();
      at += 2;
    } else return f;
    return (n) => f(n) ** power;
  };
  const factor = (): F => {
    const word = list[at++];
    if (word === 'log') {
      // "log² n" is the square of log n.
      const outer = raised((x) => x);
      const inner = factor();
      return (n) => outer(Math.max(0, Math.log2(inner(n))));
    }
    if (word === '√') {
      const inner = factor();
      return (n) => Math.sqrt(inner(n));
    }
    if (word === '(') {
      const inner = sum();
      if (list[at++] !== ')') throw new Unread();
      return raised(inner);
    }
    if (known.has(word)) return raised((n) => n);
    if (/^\d/.test(word ?? '')) {
      // A number to a power that is not a number is an exponential, and `raised` refuses it.
      const value = Number(word);
      return raised(() => value);
    }
    throw new Unread();
  };

  try {
    const f = sum();
    return at === list.length ? f : null;
  } catch (error) {
    if (error instanceof Unread) return null;
    throw error;
  }
}

export interface Textbook {
  /** The bound as the topic states it. */
  text: string;
  /** The cases it is stated for: "best", "average", "worst". */
  cases: string[];
  /** The bound scaled to meet the measurement at the largest n, or null when it could not be read. */
  at: F | null;
}

/**
 * The stated best, average and worst cases as curves through the last measurement, a bound stated
 * for several cases once. `repeated` says that the bound is for one of the n things a run does.
 */
export function textbookCurves(
  complexity: Record<string, string>,
  last: { n: number; count: number },
  options: { letters?: Iterable<string>; repeated?: boolean } = {},
): Textbook[] {
  const curves = new Map<string, Textbook>();
  for (const name of ['best', 'average', 'worst']) {
    const text = complexity[name];
    if (!text) continue;
    const same = curves.get(text);
    if (same) {
      same.cases.push(name);
      continue;
    }
    const one = shapeOf(text, new Set(['n', ...(options.letters ?? [])]));
    const shape = one && options.repeated ? (n: number) => n * one(n) : one;
    const end = shape?.(last.n) ?? 0;
    const at = shape && end > 0 && last.count > 0 ? (n: number) => (last.count * shape(n)) / end : null;
    curves.set(text, { text, cases: [name], at });
  }
  return [...curves.values()];
}
