//! Circuit breaker: a guard in front of a tool that may be down. While closed it lets calls through and
//! counts failures in a row; at a threshold it opens, and calls fail at once without touching the tool;
//! after a cool-down it goes half-open and lets a single probe through, which closes it on success and
//! opens it again on failure. The tool is a stand-in: a script says in which steps it is down, and a
//! failed call costs a fixed timeout.

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq, Eq)]
enum State {
    Closed,
    Open,
    HalfOpen,
}

const TOOL: usize = 0; // the rows of the timeline
const BREAKER: usize = 1;
const CALL: usize = 2;
const FAILURES: usize = 3;

fn name_of(state: State) -> &'static str {
    match state {
        State::Closed => "closed",
        State::Open => "open",
        State::HalfOpen => "half-open",
    }
}

/// A stand-in for calling a remote tool: it fails in every step the script marks as down, and otherwise
/// in `flake` percent of calls.
fn flaky_tool(health: &[i64], step: usize, flake: i64, prng: &mut Prng) -> bool {
    if health[step] == 0 {
        return false;
    }
    if flake > 0 && prng.next_int(100i64) < flake {
        return false;
    }
    true
}

struct Breaker {
    t: Tracer,
    threshold: i64,
    cooldown: i64,
    state: State,
    failures: i64, // in a row
    opened_at: i64,
}

impl Breaker {
    /// `threshold` failures in a row open the breaker; an open breaker waits `cooldown` steps before it
    /// lets a probe through.
    fn new(t: &Tracer, threshold: i64, cooldown: i64) -> Breaker {
        t.set("breaker", name_of(State::Closed));
        Breaker { t: t.clone(), threshold, cooldown, state: State::Closed, failures: 0, opened_at: 0 }
    }

    /// May a call go to the tool now? An open breaker turns half-open once the cool-down is over.
    fn allows(&mut self, now: i64) -> bool {
        if self.state == State::Open && now - self.opened_at > self.cooldown {
            self.move_to(State::HalfOpen);
        }
        self.state != State::Open
    }

    /// Take note of how a call that reached the tool ended.
    fn record(&mut self, succeeded: bool, now: i64) {
        if succeeded {
            self.failures = 0;
            if self.state == State::HalfOpen {
                self.move_to(State::Closed);
            }
            return;
        }
        self.failures += 1;
        if self.state == State::HalfOpen || self.failures >= self.threshold {
            self.opened_at = now;
            self.move_to(State::Open);
        }
    }

    fn move_to(&mut self, state: State) {
        self.state = state;
        self.t.set("breaker", name_of(state));
    }
}

#[allow(dead_code)]
struct Calls {
    outcomes: Vec<&'static str>, // "ok", "fail", or "fast" for a call the breaker turned away
    reached: i64,                // calls that reached the tool
    failed: i64,                 // how many of those failed
    waited: i64,                 // time spent waiting for failures
}

/// Make one call in every step, through the breaker if there is one.
fn call_tool(
    timeline: &mut TracedGrid,
    t: &Tracer,
    mut breaker: Option<&mut Breaker>,
    health: &[i64],
    flake: i64,
    timeout: i64,
    prng: &mut Prng,
) -> Calls {
    let mut calls = Calls { outcomes: Vec::new(), reached: 0, failed: 0, waited: 0 };
    let mut failures = 0; // in a row, for the run without a breaker
    for step in 0..health.len() {
        if let Some(breaker) = breaker.as_deref_mut() {
            let allowed = breaker.allows(step as i64);
            let state = breaker.state;
            timeline.set_text(
                BREAKER,
                step,
                match state {
                    State::Closed => "C",
                    State::Open => "O",
                    State::HalfOpen => "H",
                },
            );
            if state != State::Closed {
                timeline.mark(BREAKER, step, if state == State::Open { "frontier" } else { "active" });
            }
            if !allowed {
                calls.outcomes.push("fast");
                timeline.set_text(CALL, step, "fast");
                timeline.mark(CALL, step, "visited");
                continue;
            }
        }
        let succeeded = flaky_tool(health, step, flake, prng);
        calls.reached += 1;
        t.set("calls that reached the tool", calls.reached);
        if succeeded {
            failures = 0;
            calls.outcomes.push("ok");
            timeline.set_text(CALL, step, "ok");
            timeline.mark(CALL, step, "done");
        } else {
            failures += 1;
            calls.failed += 1;
            calls.waited += timeout;
            calls.outcomes.push("fail");
            timeline.set_text(CALL, step, "fail");
            timeline.mark(CALL, step, "rejected");
            t.set("time spent waiting", calls.waited);
        }
        if let Some(breaker) = breaker.as_deref_mut() {
            breaker.record(succeeded, step as i64);
            failures = breaker.failures;
        }
        timeline.set(FAILURES, step, failures);
    }
    calls
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Tool is down");
    t.legend("frontier", "Breaker open");
    t.legend("active", "Half-open: one probe");
    t.legend("done", "Served");
    t.legend("rejected", "Failed after a timeout");
    t.legend("visited", "Turned away at once");
    let health = input["health"].as_i64_vec();
    let steps = health.len() as i64;
    let threshold = input["threshold"].as_i64();
    let timeout = input["timeout"].as_i64();
    let columns: Vec<String> = (0..steps).map(|step| step.to_string()).collect();
    let mut timeline = t.table("calls", &["tool up", "breaker", "call", "failures in a row"], &columns);
    for (step, &up) in health.iter().enumerate() {
        timeline.set(TOOL, step, up);
        if up == 0 {
            timeline.mark(TOOL, step, "target");
        }
    }
    let mut prng = Prng::new(input["seed"].as_u64());
    if threshold == 0 {
        t.set("calls that reached the tool", 0);
        t.set("time spent waiting", 0);
        let calls = call_tool(&mut timeline, t, None, &health, input["flake"].as_i64(), timeout, &mut prng);
        t.note(format!(
            "With no breaker all {steps} calls reached the tool: {} failed, each after a timeout of {timeout}, {} in all",
            calls.failed, calls.waited
        ));
        return;
    }
    let mut breaker = Breaker::new(t, threshold, input["cooldown"].as_i64());
    t.set("calls that reached the tool", 0);
    t.set("time spent waiting", 0);
    let calls = call_tool(&mut timeline, t, Some(&mut breaker), &health, input["flake"].as_i64(), timeout, &mut prng);
    t.note(format!(
        "The breaker turned away {} of {steps} calls at once. {} reached the tool and {} of those failed, costing {} \
         in timeouts",
        steps - calls.reached,
        calls.reached,
        calls.failed,
        calls.waited
    ));
}
