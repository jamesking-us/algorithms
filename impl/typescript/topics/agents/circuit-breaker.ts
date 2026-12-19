// Circuit breaker: a guard in front of a tool that may be down. While closed it lets calls through and
// counts failures in a row; at a threshold it opens, and calls fail at once without touching the tool;
// after a cool-down it goes half-open and lets a single probe through, which closes it on success and
// opens it again on failure. The tool is a stand-in: a script says in which steps it is down, and a
// failed call costs a fixed timeout.
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

const CLOSED = 0; // the states of the breaker
const OPEN = 1;
const HALF_OPEN = 2;
const STATE_NAMES = ['closed', 'open', 'half-open'];
const TOOL = 0; // the rows of the timeline
const BREAKER = 1;
const CALL = 2;
const FAILURES = 3;

/** A stand-in for calling a remote tool: it fails in every step the script marks as down, and
 * otherwise in `flake` percent of calls. */
function flakyTool(health: number[], step: number, flake: number, prng: Prng): boolean {
  if (health[step] === 0) {
    return false;
  }
  if (flake > 0 && prng.nextInt(100) < flake) {
    return false;
  }
  return true;
}

class Breaker {
  readonly t: Tracer;
  readonly threshold: number; // failures in a row that open the breaker
  readonly cooldown: number; // steps an open breaker waits before it lets a probe through
  state = CLOSED;
  failures = 0; // failures in a row
  openedAt = 0;

  constructor(t: Tracer, threshold: number, cooldown: number) {
    this.t = t;
    this.threshold = threshold;
    this.cooldown = cooldown;
    t.set('breaker', STATE_NAMES[CLOSED]);
  }

  /** May a call go to the tool now? An open breaker turns half-open once the cool-down is over. */
  allows(now: number): boolean {
    if (this.state === OPEN && now - this.openedAt > this.cooldown) {
      this.move(HALF_OPEN);
    }
    return this.state !== OPEN;
  }

  /** Take note of how a call that reached the tool ended. */
  record(succeeded: boolean, now: number): void {
    if (succeeded) {
      this.failures = 0;
      if (this.state === HALF_OPEN) {
        this.move(CLOSED);
      }
      return;
    }
    this.failures += 1;
    if (this.state === HALF_OPEN || this.failures >= this.threshold) {
      this.openedAt = now;
      this.move(OPEN);
    }
  }

  move(state: number): void {
    this.state = state;
    this.t.set('breaker', STATE_NAMES[state]);
  }
}

/** Make one call in every step. Return what happened to each ("ok", "fail", or "fast" for a call the
 * breaker turned away), how many calls reached the tool, how many of those failed, and the time spent
 * waiting for failures. */
function callTool(
  timeline: TracedGrid,
  t: Tracer,
  breaker: Breaker | null,
  health: number[],
  flake: number,
  timeout: number,
  prng: Prng,
): [string[], number, number, number] {
  const outcomes: string[] = [];
  let reached = 0;
  let failed = 0;
  let waited = 0;
  let failures = 0; // in a row, for the run without a breaker
  for (let step = 0; step < health.length; step++) {
    if (breaker !== null) {
      const allowed = breaker.allows(step);
      timeline.setText(BREAKER, step, breaker.state === CLOSED ? 'C' : breaker.state === OPEN ? 'O' : 'H');
      if (breaker.state !== CLOSED) {
        timeline.mark(BREAKER, step, breaker.state === OPEN ? 'frontier' : 'active');
      }
      if (!allowed) {
        outcomes.push('fast');
        timeline.setText(CALL, step, 'fast');
        timeline.mark(CALL, step, 'visited');
        continue;
      }
    }
    const succeeded = flakyTool(health, step, flake, prng);
    reached += 1;
    t.set('calls that reached the tool', reached);
    if (succeeded) {
      failures = 0;
      outcomes.push('ok');
      timeline.setText(CALL, step, 'ok');
      timeline.mark(CALL, step, 'done');
    } else {
      failures += 1;
      failed += 1;
      waited += timeout;
      outcomes.push('fail');
      timeline.setText(CALL, step, 'fail');
      timeline.mark(CALL, step, 'rejected');
      t.set('time spent waiting', waited);
    }
    if (breaker !== null) {
      breaker.record(succeeded, step);
      failures = breaker.failures;
    }
    timeline.set(FAILURES, step, failures);
  }
  return [outcomes, reached, failed, waited];
}

interface Input {
  health: number[];
  threshold: number;
  cooldown: number;
  flake: number;
  timeout: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Tool is down');
  t.legend('frontier', 'Breaker open');
  t.legend('active', 'Half-open: one probe');
  t.legend('done', 'Served');
  t.legend('rejected', 'Failed after a timeout');
  t.legend('visited', 'Turned away at once');
  const health = input.health;
  const steps = health.length;
  const timeline = t.table(
    'calls',
    ['tool up', 'breaker', 'call', 'failures in a row'],
    health.map((_, s) => String(s)),
  );
  for (let step = 0; step < steps; step++) {
    timeline.set(TOOL, step, health[step]);
    if (health[step] === 0) {
      timeline.mark(TOOL, step, 'target');
    }
  }
  const breaker = input.threshold > 0 ? new Breaker(t, input.threshold, input.cooldown) : null;
  t.set('calls that reached the tool', 0);
  t.set('time spent waiting', 0);
  const [, reached, failed, waited] = callTool(timeline, t, breaker, health, input.flake, input.timeout, new Prng(input.seed));
  if (breaker === null) {
    t.note(
      `With no breaker all ${steps} calls reached the tool: ${failed} failed, each after a timeout of ` +
        `${input.timeout}, ${waited} in all`,
    );
  } else {
    t.note(
      `The breaker turned away ${steps - reached} of ${steps} calls at once. ${reached} reached the tool and ` +
        `${failed} of those failed, costing ${waited} in timeouts`,
    );
  }
}
