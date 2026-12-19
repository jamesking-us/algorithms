// Coverage-guided fuzzing: feed a program inputs made by small random changes to earlier inputs, and
// watch which branches each run reaches. An input that reaches a branch no earlier input reached is kept
// in the corpus and mutated further, so the fuzzer climbs through nested checks one at a time instead of
// having to guess them all at once. The target is a stand-in for a parser: a chain of checks on the bytes
// of its input, with a bug behind the last one.
import { Prng, type TracedGrid, type TracedText, type Tracer } from '#algoviz';

const SHOWN = 5; // how many runs are shown in full before the trace skips to the ones that find something

interface Check {
  at: number;
  text: string;
}

/** The program under test. Each check compares some bytes of the input with a constant and is
 * only reached if the one before it passed. Return how many passed; all of them means the bug. */
function checksPassed(data: string, checks: Check[]): number {
  let passed = 0;
  for (const check of checks) {
    const at = check.at;
    if (data.slice(at, at + check.text.length) !== check.text) {
      break;
    }
    passed += 1;
  }
  return passed;
}

/** Change the input in one place: one byte to a random value or, if there is a dictionary, half
 * of the time a whole dictionary word written over the bytes at a random position. */
function mutate(trial: TracedText, alphabet: string, dictionary: string[], prng: Prng): void {
  let at: number;
  if (dictionary.length > 0 && prng.nextInt(2) === 1) {
    const word = dictionary[prng.nextInt(dictionary.length)];
    at = prng.nextInt(trial.size() - word.length + 1);
    trial.splice(at, word.length, word);
  } else {
    at = prng.nextInt(trial.size());
    const value = alphabet[prng.nextInt(alphabet.length)];
    trial.set(at, value);
  }
  trial.mark(at, 'active');
}

/** Add an input to the table of the corpus: its bytes, with those that pass a check marked, and
 * the run that made it. */
function showInCorpus(kept: TracedGrid, data: string, checks: Check[], execution: number, passed: number): void {
  const row = kept.addRow(String(kept.rows() + 1));
  for (let i = 0; i < data.length; i++) {
    kept.setText(row, i, data[i]);
  }
  kept.set(row, data.length, execution);
  for (const check of checks.slice(0, passed)) {
    for (let i = check.at; i < check.at + check.text.length; i++) {
      kept.mark(row, i, 'done');
    }
  }
}

/** Run the program on up to `budget` mutated inputs, stopping at the bug. Return the number of
 * runs made, the deepest check passed, and the corpus. Without guidance the corpus never grows. */
function fuzz(first: string, checks: Check[], alphabet: string, dictionary: string[], guided: boolean, budget: number,
  prng: Prng, trial: TracedText, coverage: TracedGrid, kept: TracedGrid, t: Tracer): [number, number, string[]] {
  const size = first.length;
  const corpus = [first];
  let deepest = checksPassed(first, checks);
  showInCorpus(kept, first, checks, 0, deepest);
  for (let branch = 0; branch < deepest + 1; branch++) {
    coverage.set(0, branch, 0);
    coverage.mark(0, branch, 'done');
  }
  for (let execution = 1; execution < budget + 1; execution++) {
    if (deepest === checks.length) {
      return [execution - 1, deepest, corpus];
    }
    const skipping = execution > SHOWN;
    if (execution === SHOWN + 1) {
      t.note('Most runs reach nothing new and are thrown away. From here on only the runs that reach a '
        + 'new branch are shown');
    }
    if (skipping) {
      t.pause();
    }
    const parent = corpus[prng.nextInt(corpus.length)];
    trial.splice(0, size, parent);
    mutate(trial, alphabet, dictionary, prng);
    const child = trial.toString();
    const passed = checksPassed(child, checks);
    t.set('checks this run passed', passed);
    if (passed > deepest) { // this run reached a branch that no run before it did
      if (skipping) {
        t.resume();
        trial.splice(0, size, child); // show what the skipped steps arrived at
        t.set('checks this run passed', passed);
      }
      t.set('runs', execution);
      for (let branch = deepest + 1; branch < passed + 1; branch++) {
        coverage.set(0, branch, execution);
        coverage.mark(0, branch, 'done');
      }
      deepest = passed;
      if (guided) {
        corpus.push(child);
        showInCorpus(kept, child, checks, execution, passed);
      }
    }
    t.resume();
  }
  t.set('runs', budget);
  return [budget, deepest, corpus];
}

/** A check as a column heading: "[0]=c" for one byte, "[1..3]=afe" for several. */
function describe(check: Check): string {
  const at = check.at;
  const text = check.text;
  if (text.length === 1) {
    return `[${at}]=${text}`;
  }
  return `[${at}..${at + text.length - 1}]=${text}`;
}

interface Input {
  first_input: string;
  checks: Check[];
  guided: boolean;
  budget: number;
  alphabet: string;
  dictionary: string[];
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Check passed');
  t.legend('active', 'Mutated');
  const first = input.first_input;
  const checks = input.checks;
  const guided = input.guided;
  const budget = input.budget;
  const trial = t.text('input', first);
  const coverage = t.table('coverage', ['first reached by run'], ['start', ...checks.map((check) => describe(check))]);
  const kept = t.table('corpus', [], [...[...Array(first.length).keys()].map((i) => `byte ${i}`), 'made by run']);
  const [runs, deepest, corpus] = fuzz(first, checks, input.alphabet, input.dictionary, guided, budget,
    new Prng(input.seed), trial, coverage, kept, t);
  if (deepest === checks.length) {
    t.note(`Run ${runs} passes every check and reaches the bug. The corpus holds ${corpus.length} `
      + `input${corpus.length > 1 ? 's' : ''}`);
  } else if (!guided) {
    t.note(`${budget} runs, and check ${deepest + 1} never passed. Without coverage feedback every run starts `
      + 'again from the first input, so a byte that was right is never kept');
  } else if (checks[deepest].text.length > 1) {
    t.note(`${budget} runs, and check ${deepest + 1} never passed. It compares ${checks[deepest].text.length} `
      + 'bytes at once: getting one of them right reaches no new branch, so nothing is kept to build on');
  } else {
    t.note(`The budget of ${budget} runs is spent before check ${deepest + 1} passed`);
  }
}
