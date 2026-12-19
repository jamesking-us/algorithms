// Two-phase commit: a coordinator makes every participant of a distributed transaction commit, or
// every one abort. In the first phase it asks each to prepare; a participant that can commit writes
// "prepared" to its log and votes yes, and from then on may not decide alone. In the second phase the
// coordinator commits if every vote was yes, aborts if any was no or never came, writes the decision
// to its own log, and tells everyone.
import type { GraphSpec, TracedGraph, TracedText, Tracer } from '#algoviz';

const COORDINATOR = 0; // node 0 of the graph; the participants are nodes 1 .. n

/** Append a record to a log, which is forced to disk before anything else happens. */
function write(log: TracedText, record: string): void {
  log.append(log.size() === 0 ? record : ' ' + record);
}

/** Run one transaction and return the outcome, "commit" or "abort". votes[p] is how participant
 * p + 1 answers the prepare request: "yes", "no", or "silent" (it has crashed). crash is when the
 * coordinator crashes: "none", "before-decision" or "after-decision"; it is down for `downtime` ticks. */
function twoPhaseCommit(
  g: TracedGraph,
  votes: string[],
  timeout: number,
  crash: string,
  downtime: number,
  t: Tracer,
): string {
  const n = g.size() - 1;
  const logs: TracedText[] = [];
  for (let node = 0; node <= n; node++) {
    logs.push(t.text(`${g.label(node)} log`, ''));
  }
  let time = 0;
  t.set('time', time);

  // Phase 1: prepare. Every participant must say whether it can commit.
  write(logs[COORDINATOR], 'prepare');
  g.markNode(COORDINATOR, 'active');
  for (let p = 1; p <= n; p++) {
    g.labelEdge(COORDINATOR, p, 'prepare');
  }
  time += 1;
  t.set('time', time);
  for (let p = 1; p <= n; p++) {
    const vote = votes[p - 1];
    if (vote === 'silent') {
      g.markNode(p, 'pivot'); // crashed: the request is never answered
    } else if (vote === 'yes') {
      write(logs[p], 'prepared'); // promise to commit if told to, even after a crash
      g.markNode(p, 'frontier');
      g.labelEdge(COORDINATOR, p, 'yes');
    } else {
      write(logs[p], 'abort'); // a no vote may abort at once
      g.markNode(p, 'rejected');
      g.labelEdge(COORDINATOR, p, 'no');
    }
  }

  time += 1;
  t.set('time', time);
  let allYes = true;
  for (let p = 1; p <= n; p++) {
    if (votes[p - 1] === 'silent') {
      allYes = false;
    } else {
      g.inspect(p, COORDINATOR);
      if (votes[p - 1] === 'no') {
        allYes = false;
      }
    }
  }
  const missing: string[] = [];
  for (let p = 1; p <= n; p++) {
    if (votes[p - 1] === 'silent') {
      missing.push(g.label(p));
    }
  }
  if (missing.length > 0) {
    time += timeout - 1;
    t.set('time', time);
    t.note(`No vote from ${missing.join(', ')} after ${timeout} ticks: the coordinator times out and aborts`);
  }
  let decision = allYes ? 'commit' : 'abort';

  // Phase 2: the decision. Writing it to the coordinator's log is the point of no return.
  if (crash === 'before-decision') {
    time = coordinatorDown(g, votes, time, downtime, t);
    decision = 'abort'; // nothing in the log: presume abort
    t.note("The coordinator's log has no decision, so it aborts: no one can have committed yet");
  }
  write(logs[COORDINATOR], decision);
  t.note(`The coordinator logs ${decision}: from now on the outcome is fixed, whatever fails`);
  if (crash === 'after-decision') {
    time = coordinatorDown(g, votes, time, downtime, t);
    t.note(`The coordinator's log says ${decision}: it sends the decision again`);
  }
  time += 1;
  t.set('time', time);
  for (let p = 1; p <= n; p++) {
    if (votes[p - 1] === 'silent') {
      continue; // it will ask the coordinator when it restarts
    }
    g.labelEdge(COORDINATOR, p, decision);
    if (votes[p - 1] === 'yes') {
      write(logs[p], decision);
      g.markNode(p, decision === 'commit' ? 'done' : 'rejected');
    }
  }

  time += 1;
  t.set('time', time);
  for (let p = 1; p <= n; p++) {
    if (votes[p - 1] !== 'silent') {
      g.labelEdge(COORDINATOR, p, 'ack');
      g.inspect(p, COORDINATOR);
    }
  }
  write(logs[COORDINATOR], 'end'); // every live participant knows: the record can be forgotten
  g.markNode(COORDINATOR, decision === 'commit' ? 'done' : 'rejected');
  return decision;
}

/** The coordinator crashes and restarts `downtime` ticks later. Return the time it restarts. */
function coordinatorDown(g: TracedGraph, votes: string[], time: number, downtime: number, t: Tracer): number {
  g.markNode(COORDINATOR, 'pivot');
  const waiting: string[] = [];
  for (let p = 1; p < g.size(); p++) {
    if (votes[p - 1] === 'yes') {
      waiting.push(g.label(p));
    }
  }
  if (waiting.length > 0) {
    t.note(
      `The coordinator is down. ${waiting.join(', ')} voted yes, so they may neither commit nor abort ` +
        'on their own: they block, holding their locks',
    );
  }
  time += downtime;
  t.set('time', time);
  g.markNode(COORDINATOR, 'active');
  return time;
}

export function run(
  input: { graph: GraphSpec; votes: string[]; timeout: number; crash: string; downtime: number },
  t: Tracer,
): void {
  t.legend('active', 'Coordinating');
  t.legend('frontier', 'Prepared');
  t.legend('done', 'Committed');
  t.legend('rejected', 'Aborted');
  t.legend('pivot', 'Down');
  const g = t.graph('network', input.graph);
  twoPhaseCommit(g, input.votes, input.timeout, input.crash, input.downtime, t);
}
