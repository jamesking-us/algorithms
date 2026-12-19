// Reflexion: an agent attempts a task, an evaluator names what went wrong, a short lesson about it is
// written to a memory, and the next attempt is made with the lessons in front of it. Blind retries make
// the same attempts with no memory. The loop, the memory and its limit are the real mechanism; the agent
// is a stand-in that falls into each pitfall of the task with a given chance unless a lesson forbids it,
// and the evaluator is code that reports the first step that went wrong.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const RIGHT = 0; // the two ways to do a step
const WRONG = 1;
const NO_LESSON = -1;

/** The lessons kept between attempts, oldest first. A lesson says which way of doing one step to
 * avoid. A new lesson about a step replaces the old one, and when there are more than `capacity`
 * lessons (0 for no limit) the oldest is dropped. */
class Memory {
  readonly capacity: number;
  readonly steps: number[] = []; // the step each lesson is about
  readonly avoid: number[] = []; // the way it says to avoid
  readonly rows: number[] = []; // where each lesson is shown

  constructor(capacity: number) {
    this.capacity = capacity;
  }

  /** Which way the memory says to avoid at this step, or NO_LESSON. */
  lessonFor(step: number): number {
    for (let k = 0; k < this.steps.length; k++) {
      if (this.steps[k] === step) {
        return this.avoid[k];
      }
    }
    return NO_LESSON;
  }

  /** Add a lesson. Return the rows of the lessons that had to go to make room for it. */
  learn(step: number, avoid: number, row: number): number[] {
    const dropped: number[] = [];
    for (let k = 0; k < this.steps.length; k++) {
      if (this.steps[k] === step) {
        dropped.push(this.rows[k]);
        this.steps.splice(k, 1);
        this.avoid.splice(k, 1);
        this.rows.splice(k, 1);
        break;
      }
    }
    this.steps.push(step);
    this.avoid.push(avoid);
    this.rows.push(row);
    if (this.capacity > 0 && this.steps.length > this.capacity) {
      dropped.push(this.rows[0]);
      this.steps.splice(0, 1);
      this.avoid.splice(0, 1);
      this.rows.splice(0, 1);
    }
    return dropped;
  }
}

/** The stand-in for the agent: at every step it takes the wrong way with the step's chance, unless a
 * lesson rules one of the two ways out, in which case it takes the other. */
function scriptedAttempt(pulls: number[], memory: Memory | null, prng: Prng): number[] {
  const choices: number[] = [];
  for (let step = 0; step < pulls.length; step++) {
    const tempted = prng.nextInt(100) < pulls[step];
    const lesson = memory === null ? NO_LESSON : memory.lessonFor(step);
    if (lesson === WRONG) {
      choices.push(RIGHT);
    } else if (lesson === RIGHT) {
      choices.push(WRONG);
    } else {
      choices.push(tempted ? WRONG : RIGHT);
    }
  }
  return choices;
}

/** The evaluator: the first step done the wrong way, and the way to avoid there. With `error`
 * percent chance it blames a step that was done right instead. Returns [-1, RIGHT] for a pass. */
function evaluate(choices: number[], error: number, prng: Prng): [number, number] {
  let first = -1;
  for (let step = 0; step < choices.length; step++) {
    if (choices[step] === WRONG) {
      first = step;
      break;
    }
  }
  if (first < 0) {
    return [-1, RIGHT];
  }
  if (error > 0 && prng.nextInt(100) < error) {
    const innocent: number[] = [];
    for (let step = 0; step < choices.length; step++) {
      if (choices[step] === RIGHT) {
        innocent.push(step);
      }
    }
    if (innocent.length > 0) {
      return [innocent[prng.nextInt(innocent.length)], RIGHT];
    }
  }
  return [first, WRONG];
}

/** One run of the loop, untraced. Return the attempt that passed, or 0 if none did. */
function episode(pulls: number[], withLessons: boolean, capacity: number, error: number, maxAttempts: number, prng: Prng): number {
  const memory = withLessons ? new Memory(capacity) : null;
  for (let attempt = 1; attempt <= maxAttempts; attempt++) {
    const choices = scriptedAttempt(pulls, memory, prng);
    const [step, avoid] = evaluate(choices, error, prng);
    if (step < 0) {
      return attempt;
    }
    if (memory !== null) {
      memory.learn(step, avoid, 0);
    }
  }
  return 0;
}

function lessonText(names: string[], pitfalls: string[], step: number, avoid: number): string {
  if (avoid === WRONG) {
    return `${names[step]}: avoid "${pitfalls[step]}"`;
  }
  return `${names[step]}: do it another way`;
}

/** The same loop as `episode`, shown attempt by attempt. */
function showEpisode(
  names: string[],
  pitfalls: string[],
  pulls: number[],
  withLessons: boolean,
  capacity: number,
  error: number,
  maxAttempts: number,
  prng: Prng,
  t: Tracer,
): number {
  const attempts = t.table('attempts', [], names);
  const lessons: TracedGrid | null = withLessons ? t.table('lessons', [], ['attempt']) : null;
  const memory = withLessons ? new Memory(capacity) : null;
  for (let attempt = 1; attempt <= maxAttempts; attempt++) {
    t.set('attempt', attempt);
    const choices = scriptedAttempt(pulls, memory, prng);
    const row = attempts.addRow(`attempt ${attempt}`);
    for (let step = 0; step < names.length; step++) {
      attempts.setText(row, step, choices[step] === RIGHT ? 'ok' : 'bad');
      attempts.mark(row, step, choices[step] === RIGHT ? 'done' : 'target');
    }
    const [step, avoid] = evaluate(choices, error, prng);
    if (step < 0) {
      t.note(`Attempt ${attempt} passes: every step is done the right way`);
      return attempt;
    }
    attempts.mark(row, step, 'pivot');
    if (memory === null || lessons === null) {
      continue;
    }
    const lessonRow = lessons.addRow(lessonText(names, pitfalls, step, avoid));
    lessons.set(lessonRow, 0, attempt);
    if (avoid === RIGHT) {
      lessons.mark(lessonRow, 0, 'path');
      t.note(
        `The evaluator blames "${names[step]}", which was done right. The lesson it leaves will push ` +
          'the next attempts into the pitfall there',
      );
    }
    for (const dropped of memory.learn(step, avoid, lessonRow)) {
      lessons.mark(dropped, 0, 'frontier');
    }
    t.set('lessons in memory', memory.steps.length);
  }
  t.note(`None of the ${maxAttempts} attempts passes`);
  return 0;
}

/** Run many episodes both ways, each pair from the same random draws, and chart the share solved
 * within 1, 2, ... attempts. Return how many each way solved in the end. */
function compare(
  pulls: number[],
  capacity: number,
  error: number,
  maxAttempts: number,
  episodes: number,
  prng: Prng,
  chart: TracedPlot,
): [number, number] {
  const solvedLessons = new Array<number>(maxAttempts + 1).fill(0); // solvedLessons[k]: episodes that passed on attempt k
  const solvedBlind = new Array<number>(maxAttempts + 1).fill(0);
  for (let e = 0; e < episodes; e++) {
    const seed = prng.nextInt(1000000000);
    solvedLessons[episode(pulls, true, capacity, error, maxAttempts, new Prng(seed))] += 1;
    solvedBlind[episode(pulls, false, capacity, error, maxAttempts, new Prng(seed))] += 1;
  }
  let withinLessons = 0;
  let withinBlind = 0;
  for (let k = 1; k <= maxAttempts; k++) {
    withinLessons += solvedLessons[k];
    withinBlind += solvedBlind[k];
    chart.add('with lessons', k, (100.0 * withinLessons) / episodes);
    chart.add('blind retries', k, (100.0 * withinBlind) / episodes);
  }
  return [withinLessons, withinBlind];
}

interface Input {
  steps: { name: string; pitfall: string; pull: number }[];
  mode: string;
  capacity: number;
  evaluator_error: number;
  max_attempts: number;
  episodes: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Done right');
  t.legend('target', 'Pitfall');
  t.legend('pivot', 'Blamed by the evaluator');
  t.legend('path', 'Wrong lesson');
  t.legend('frontier', 'No longer in memory');
  const names = input.steps.map((step) => step.name);
  const pitfalls = input.steps.map((step) => step.pitfall);
  const pulls = input.steps.map((step) => step.pull);
  const withLessons = input.mode === 'lessons';
  const capacity = input.capacity;
  const error = input.evaluator_error;
  const maxAttempts = input.max_attempts;
  const episodes = input.episodes;
  showEpisode(names, pitfalls, pulls, withLessons, capacity, error, maxAttempts, new Prng(input.seed), t);
  const chart = t.plot('solved within this many attempts', ['with lessons', 'blind retries'], 'attempts', 'percent of episodes');
  const [lessons, blind] = compare(pulls, capacity, error, maxAttempts, episodes, new Prng(input.seed), chart);
  t.set('solved with lessons', `${lessons} of ${episodes}`);
  t.set('solved by blind retries', `${blind} of ${episodes}`);
  t.note(
    `Over ${episodes} episodes of up to ${maxAttempts} attempts, the loop with lessons solves ${lessons} and ` +
      `blind retries solve ${blind}. Each pair of episodes starts from the same random draws`,
  );
}
