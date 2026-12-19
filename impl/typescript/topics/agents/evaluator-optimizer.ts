// Evaluator-optimizer loop: a generator proposes a draft, an evaluator checks it against a list of
// concrete rules and reports the first failures, the generator repairs what the report names, and the
// two go round until nothing fails or the round limit is reached. The evaluator here is real code; the
// generator is a stand-in for a model, with one fixed repair for each kind of rule.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

interface Rule {
  kind: string;
  n?: number;
  ch?: string;
}

/** A rule in words, as a column heading. */
function ruleName(rule: Rule): string {
  const kind = rule.kind;
  if (kind === 'min') {
    return `length >= ${rule.n}`;
  }
  if (kind === 'max') {
    return `length <= ${rule.n}`;
  }
  if (kind === 'digit') {
    return 'has a digit';
  }
  if (kind === 'upper') {
    return 'starts with a capital';
  }
  if (kind === 'nospace') {
    return 'no spaces';
  }
  if (kind === 'ends') {
    return `ends with ${rule.ch}`;
  }
  return `no ${rule.ch}`; // "without"
}

/** Does the text satisfy one rule? This is the grader: ordinary code with a yes or no answer. */
function passes(rule: Rule, text: string): boolean {
  const kind = rule.kind;
  if (kind === 'min') {
    return text.length >= rule.n!;
  }
  if (kind === 'max') {
    return text.length <= rule.n!;
  }
  if (kind === 'digit') {
    for (const ch of text) {
      if ('0' <= ch && ch <= '9') {
        return true;
      }
    }
    return false;
  }
  if (kind === 'upper') {
    return text.length > 0 && 'A' <= text[0] && text[0] <= 'Z';
  }
  if (kind === 'nospace') {
    return !text.includes(' ');
  }
  if (kind === 'ends') {
    return text.length > 0 && text[text.length - 1] === rule.ch;
  }
  return !text.includes(rule.ch!); // "without"
}

/** The stand-in for the generator: change the draft so that it satisfies the one rule named, with
 * no regard for any other rule. */
function scriptedRepair(draft: TracedText, rule: Rule): void {
  const kind = rule.kind;
  if (kind === 'min') {
    if (draft.size() < rule.n!) {
      draft.append('x'.repeat(rule.n! - draft.size()));
    }
  } else if (kind === 'max') {
    if (draft.size() > rule.n!) {
      draft.remove(rule.n!, draft.size() - rule.n!);
    }
  } else if (kind === 'digit') {
    draft.append('7');
  } else if (kind === 'upper') {
    if (draft.size() > 0 && 'a' <= draft.peek(0) && draft.peek(0) <= 'z') {
      draft.set(0, String.fromCharCode(draft.peek(0).charCodeAt(0) - 32));
    } else {
      draft.insert(0, 'A');
    }
  } else if (kind === 'nospace') {
    for (let i = 0; i < draft.size(); i++) {
      if (draft.peek(i) === ' ') {
        draft.set(i, '-');
      }
    }
  } else if (kind === 'ends') {
    draft.append(rule.ch!);
  } else {
    // "without"
    for (let i = draft.size() - 1; i >= 0; i--) {
      if (draft.peek(i) === rule.ch) {
        draft.remove(i);
      }
    }
  }
}

/** Check the text against the first `checked` rules, in order, stopping at the `limit`-th failure.
 * Return the numbers of the rules that failed: the feedback. */
function evaluate(checks: TracedGrid, row: number, text: string, rules: Rule[], checked: number, limit: number): number[] {
  const failures: number[] = [];
  for (let k = 0; k < checked; k++) {
    if (passes(rules[k], text)) {
      checks.setText(row, k, 'ok');
      checks.mark(row, k, 'done');
    } else {
      checks.setText(row, k, 'no');
      checks.mark(row, k, 'rejected');
      failures.push(k);
      if (failures.length === limit) {
        break;
      }
    }
  }
  return failures;
}

/** Run the loop on the draft. The evaluator looks at the first `checked` rules only and reports at
 * most `feedbackLimit` failures a round. Return whether the evaluator accepted, and the rounds used. */
function refine(
  draft: TracedText,
  checks: TracedGrid,
  t: Tracer,
  rules: Rule[],
  checked: number,
  feedbackLimit: number,
  maxRounds: number,
): [boolean, number] {
  let rounds = 0;
  while (true) {
    rounds += 1;
    t.set('round', rounds);
    const row = checks.addRow(`round ${rounds}: ${draft.toString()}`);
    const failures = evaluate(checks, row, draft.toString(), rules, checked, feedbackLimit);
    if (failures.length === 0) {
      return [true, rounds];
    }
    if (rounds === maxRounds) {
      return [false, rounds];
    }
    for (const k of failures) {
      scriptedRepair(draft, rules[k]);
    }
  }
}

interface Input {
  rules: Rule[];
  draft: string;
  checked: number;
  feedback_limit: number;
  max_rounds: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Passes');
  t.legend('rejected', 'Fails');
  const rules = input.rules;
  const draft = t.text('draft', input.draft);
  const checks = t.table(
    'checks',
    [],
    rules.map((rule) => ruleName(rule)),
  );
  const [accepted, rounds] = refine(draft, checks, t, rules, input.checked, input.feedback_limit, input.max_rounds);
  if (accepted) {
    t.note(`Round ${rounds}: the evaluator finds nothing wrong, and the loop ends with the draft accepted`);
  } else {
    t.note(`Round ${rounds} is the last one allowed: the loop stops with the draft still failing`);
  }
  // An audit against every acceptance criterion, whatever the evaluator looked at.
  const row = checks.addRow(`audit: ${draft.toString()}`);
  const missed = evaluate(checks, row, draft.toString(), rules, rules.length, rules.length);
  if (accepted && missed.length > 0) {
    t.note(
      `The evaluator looked at only ${input.checked} of the ${rules.length} acceptance criteria: ` +
        `the draft it accepted fails ${missed.length} of the others`,
    );
  }
}
