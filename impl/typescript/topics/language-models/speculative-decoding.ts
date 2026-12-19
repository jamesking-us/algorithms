// Speculative decoding: a small draft model guesses the next k tokens, the large target model checks
// all of them in one pass and keeps the longest run it agrees with, then adds one token of its own.
// The text is exactly what the target would have written alone, in fewer target passes when the
// draft guesses well.
//
// Both models are scripted stand-ins: each is a table from the last few tokens to the next one.
import type { TracedGrid, TracedPlot, Tracer } from '#algoviz';

const END = '<end>';
const TARGET_ORDER = 4; // the target looks at up to this many tokens back
const DRAFT_ORDER = 1; // the draft only at the last one

type Table = Map<string, string>;

/** The next token after `context`: the entry for its longest listed ending, at most `order` tokens long. */
function scriptedModel(table: Table, order: number, context: string[]): string {
  for (let length = Math.min(order, context.length); length > 0; length--) {
    const key = context.slice(context.length - length).join(' ');
    const next = table.get(key);
    if (next !== undefined) {
      return next;
    }
  }
  return END;
}

/** What the target writes by itself: one pass per token. */
function plainDecoding(target: Table, prompt: string[], limit: number): string[] {
  const text = [...prompt];
  while (text.length - prompt.length < limit) {
    const token = scriptedModel(target, TARGET_ORDER, text);
    if (token === END) {
      break;
    }
    text.push(token);
  }
  return text.slice(prompt.length);
}

interface Costs {
  target: number;
  draft: number;
}

/** Write up to `limit` tokens after the prompt. Returns the tokens, the target passes and the draft passes. */
function speculativeDecoding(
  target: Table,
  draft: Table,
  prompt: string[],
  k: number,
  limit: number,
  costs: Costs,
  rounds: TracedGrid,
  output: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
): [string[], number, number] {
  const text = [...prompt];
  let written = 0;
  let targetPasses = 0;
  let draftPasses = 0;
  let wasted = 0;
  let finished = false;
  while (written < limit && !finished) {
    // The draft model writes k tokens, one cheap pass each.
    const guesses: string[] = [];
    const row = rounds.addRow(`draft ${targetPasses + 1}`);
    while (guesses.length < k) {
      const guess = scriptedModel(draft, DRAFT_ORDER, [...text, ...guesses]);
      draftPasses++;
      if (guess === END) {
        break; // the draft has nothing to propose; whether the text ends here is for the target to say
      }
      guesses.push(guess);
      rounds.setText(row, guesses.length - 1, guess);
    }
    t.set('draft passes', draftPasses);

    // One target pass gives the target's own choice after the text and after each guess.
    const choices: string[] = [];
    for (let i = 0; i < guesses.length + 1; i++) {
      choices.push(scriptedModel(target, TARGET_ORDER, [...text, ...guesses.slice(0, i)]));
    }
    targetPasses++;
    t.set('target passes', targetPasses);
    const check = rounds.addRow(`target ${targetPasses}`);
    let accepted = 0;
    while (accepted < guesses.length && guesses[accepted] === choices[accepted]) {
      rounds.setText(check, accepted, choices[accepted]);
      rounds.mark(row, accepted, 'done');
      accepted++;
    }
    for (let i = accepted; i < guesses.length; i++) {
      rounds.mark(row, i, 'rejected');
    }
    wasted += guesses.length - accepted;
    rounds.setText(check, accepted, choices[accepted]);
    rounds.mark(check, accepted, 'target');

    // Keep the agreed guesses, then the target's own token: a correction, or one more token for free.
    for (let i = 0; i < accepted + 1; i++) {
      const token = i < accepted ? guesses[i] : choices[accepted];
      if (token === END || written === limit) {
        finished = true;
        break;
      }
      text.push(token);
      output.setText(0, written, token);
      output.mark(0, written, i < accepted ? 'done' : 'target');
      written++;
    }
    t.set('tokens written', written);
    t.set('guesses thrown away', wasted);
    chart.add('plain decoding', written, written);
    chart.add('speculative', written, targetPasses);
  }
  t.set('cost', targetPasses * costs.target + draftPasses * costs.draft);
  return [text.slice(prompt.length), targetPasses, draftPasses];
}

interface Input {
  prompt: string;
  k: number;
  max_tokens: number;
  costs: Costs;
  target: Record<string, string>;
  draft: Record<string, string>;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Guess the target agrees with');
  t.legend('rejected', 'Guess thrown away');
  t.legend('target', "The target's own token");
  const prompt = input.prompt.split(/\s+/).filter((word) => word !== '');
  const k = input.k;
  const limit = input.max_tokens;
  const costs = input.costs;
  const target: Table = new Map(Object.entries(input.target));
  const draft: Table = new Map(Object.entries(input.draft));
  const rounds = t.table('rounds', [], Array.from({ length: k + 1 }, (_, i) => String(i + 1)));
  const output = t.table('output', ['token'], Array.from({ length: limit }, (_, i) => String(i + 1)));
  const chart = t.plot('target passes', ['plain decoding', 'speculative'], 'tokens written', 'target passes');
  t.set('k', k);
  const [text, targetPasses, draftPasses] = speculativeDecoding(target, draft, prompt, k, limit, costs, rounds, output, chart, t);
  const plain = plainDecoding(target, prompt, limit);
  // Plain decoding also needs the pass that says "stop here" when the text ends before the limit.
  const plainPasses = plain.length + (plain.length < limit ? 1 : 0);
  t.set('cost of plain decoding', plainPasses * costs.target);
  const same = text.length === plain.length && text.every((token, i) => token === plain[i]) ? 'The same text as' : 'A different text from';
  t.note(`${same} plain decoding. Target passes: ${targetPasses} instead of ${plainPasses}. Draft passes: ${draftPasses}`);
}
