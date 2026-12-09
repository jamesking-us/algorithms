// "Predict the next step": every few steps the player stops and asks what the algorithm does next.
// The right answer is the caption of the next recorded step; the others are captions of nearby steps
// of the same kind, so every choice is something this algorithm really does on this input.

import type { Model } from './model';
import { describe } from './narrate';

export interface Question {
  /** The step the question is asked at: the choices describe what would be step + 1. */
  step: number;
  choices: string[];
  answer: number;
}

/**
 * Steps not worth predicting: ones that only annotate the picture or set it up, ones that bring in the
 * next piece of the input, and ones whose caption is mostly a computed number.
 */
const SKIPPED = /^(note|var|call|return|legend)$|\.(new|pointer|drop|range|extent|field|path|extend|clear|note)$|^(plot|net)\.|^(nodes|plane)\.add$|^plane\.move$/;

/** How many nearby steps are read for wrong answers before giving up: each one costs a replay. */
const LOOKS = 30;

/** How many steps pass between questions. */
export const GAP = 7;

function caption(model: Model, index: number): string {
  // Event `index` takes the state at step `index` to the state at step `index + 1`.
  return describe(model.events[index], model.stateAt(index), model.stateAt(index + 1));
}

/** A question about what happens after `step`, or null if that step is not worth asking about. */
export function question(model: Model, step: number): Question | null {
  const next = model.events[step];
  if (!next || SKIPPED.test(next.op)) return null;
  const right = caption(model, step);
  const wrong: string[] = [];
  let looked = 0;
  const consider = (index: number, sameKind: boolean): void => {
    if (wrong.length >= 2 || looked >= LOOKS || index < 0 || index >= model.length || index === step) return;
    const other = model.events[index];
    if (SKIPPED.test(other.op) || (other.op === next.op) !== sameKind) return;
    looked++;
    const text = caption(model, index);
    if (text !== right && !wrong.includes(text)) wrong.push(text);
  };
  // Nearest steps of the same kind first, then of any other kind, looking further afield each time.
  for (const sameKind of [true, false]) {
    for (let distance = 1; distance <= 60 && wrong.length < 2; distance++) {
      consider(step + distance, sameKind);
      consider(step - distance, sameKind);
    }
  }
  if (wrong.length === 0) return null;
  // The right answer's place depends on the step alone, so a question looks the same each time it is met.
  const choices = [...wrong];
  const answer = step % (wrong.length + 1);
  choices.splice(answer, 0, right);
  return { step, choices, answer };
}
