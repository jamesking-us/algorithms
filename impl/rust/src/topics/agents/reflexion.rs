//! Reflexion: an agent attempts a task, an evaluator names what went wrong, a short lesson about it is
//! written to a memory, and the next attempt is made with the lessons in front of it. Blind retries make
//! the same attempts with no memory. The loop, the memory and its limit are the real mechanism; the agent
//! is a stand-in that falls into each pitfall of the task with a given chance unless a lesson forbids it,
//! and the evaluator is code that reports the first step that went wrong.

use algoviz::prelude::*;

const RIGHT: i64 = 0; // the two ways to do a step
const WRONG: i64 = 1;

/// The lessons kept between attempts, oldest first. A lesson says which way of doing one step to avoid.
/// A new lesson about a step replaces the old one, and when there are more than `capacity` lessons (0
/// for no limit) the oldest is dropped.
struct Memory {
    capacity: usize,
    steps: Vec<usize>, // the step each lesson is about
    avoid: Vec<i64>,   // the way it says to avoid
    rows: Vec<usize>,  // where each lesson is shown
}

impl Memory {
    fn new(capacity: usize) -> Memory {
        Memory { capacity, steps: Vec::new(), avoid: Vec::new(), rows: Vec::new() }
    }

    fn size(&self) -> usize {
        self.steps.len()
    }

    /// Which way the memory says to avoid at this step, or None.
    fn lesson_for(&self, step: usize) -> Option<i64> {
        (0..self.steps.len()).find(|&k| self.steps[k] == step).map(|k| self.avoid[k])
    }

    /// Add a lesson. Return the rows of the lessons that had to go to make room for it.
    fn learn(&mut self, step: usize, avoid: i64, row: usize) -> Vec<usize> {
        let mut dropped = Vec::new();
        if let Some(k) = (0..self.steps.len()).find(|&k| self.steps[k] == step) {
            dropped.push(self.rows[k]);
            self.forget(k);
        }
        self.steps.push(step);
        self.avoid.push(avoid);
        self.rows.push(row);
        if self.capacity > 0 && self.size() > self.capacity {
            dropped.push(self.rows[0]);
            self.forget(0);
        }
        dropped
    }

    fn forget(&mut self, k: usize) {
        self.steps.remove(k);
        self.avoid.remove(k);
        self.rows.remove(k);
    }
}

/// The stand-in for the agent: at every step it takes the wrong way with the step's chance, unless a
/// lesson rules one of the two ways out, in which case it takes the other.
fn scripted_attempt(pulls: &[i64], memory: Option<&Memory>, prng: &mut Prng) -> Vec<i64> {
    let mut choices = Vec::new();
    for (step, &pull) in pulls.iter().enumerate() {
        let tempted = prng.next_int(100i64) < pull;
        let lesson = memory.and_then(|memory| memory.lesson_for(step));
        if lesson == Some(WRONG) {
            choices.push(RIGHT);
        } else if lesson == Some(RIGHT) {
            choices.push(WRONG);
        } else {
            choices.push(if tempted { WRONG } else { RIGHT });
        }
    }
    choices
}

struct Verdict {
    step: Option<usize>, // the step blamed, or None for a pass
    avoid: i64,          // the way to avoid there
}

/// The evaluator: the first step done the wrong way, and the way to avoid there. With `error` percent
/// chance it blames a step that was done right instead.
fn evaluate(choices: &[i64], error: i64, prng: &mut Prng) -> Verdict {
    let Some(first) = choices.iter().position(|&choice| choice == WRONG) else {
        return Verdict { step: None, avoid: RIGHT };
    };
    if error > 0 && prng.next_int(100i64) < error {
        let innocent: Vec<usize> = (0..choices.len()).filter(|&step| choices[step] == RIGHT).collect();
        if !innocent.is_empty() {
            let pick = prng.next_int(innocent.len());
            return Verdict { step: Some(innocent[pick]), avoid: RIGHT };
        }
    }
    Verdict { step: Some(first), avoid: WRONG }
}

/// How the loop is run.
#[derive(Clone, Copy)]
struct Settings {
    with_lessons: bool,
    capacity: usize,
    error: i64,
    max_attempts: usize,
}

/// One run of the loop, untraced. Return the attempt that passed, or 0 if none did.
fn episode(pulls: &[i64], s: Settings, prng: &mut Prng) -> usize {
    let mut memory = Memory::new(s.capacity);
    for attempt in 1..=s.max_attempts {
        let choices = scripted_attempt(pulls, if s.with_lessons { Some(&memory) } else { None }, prng);
        let v = evaluate(&choices, s.error, prng);
        let Some(step) = v.step else {
            return attempt;
        };
        if s.with_lessons {
            memory.learn(step, v.avoid, 0);
        }
    }
    0
}

fn lesson_text(names: &[String], pitfalls: &[String], step: usize, avoid: i64) -> String {
    if avoid == WRONG {
        return format!("{}: avoid \"{}\"", names[step], pitfalls[step]);
    }
    format!("{}: do it another way", names[step])
}

/// The task's steps, as the input gives them.
struct Steps {
    names: Vec<String>,
    pitfalls: Vec<String>,
    pulls: Vec<i64>,
}

/// The same loop as `episode`, shown attempt by attempt.
fn show_episode(task: &Steps, s: Settings, prng: &mut Prng, t: &Tracer) -> usize {
    let names = &task.names;
    let mut attempts = t.table("attempts", NO_LABELS, names);
    let mut lessons = if s.with_lessons { Some(t.table("lessons", NO_LABELS, &["attempt"])) } else { None };
    let mut memory = Memory::new(s.capacity);
    for attempt in 1..=s.max_attempts {
        t.set("attempt", attempt);
        let choices = scripted_attempt(&task.pulls, if s.with_lessons { Some(&memory) } else { None }, prng);
        let row = attempts.add_labelled_row(&format!("attempt {attempt}"));
        for step in 0..names.len() {
            let right = choices[step] == RIGHT;
            attempts.set_text(row, step, if right { "ok" } else { "bad" });
            attempts.mark(row, step, if right { "done" } else { "target" });
        }
        let v = evaluate(&choices, s.error, prng);
        let Some(step) = v.step else {
            t.note(format!("Attempt {attempt} passes: every step is done the right way"));
            return attempt;
        };
        attempts.mark(row, step, "pivot");
        let Some(lessons) = lessons.as_mut() else {
            continue;
        };
        let lesson_row = lessons.add_labelled_row(&lesson_text(names, &task.pitfalls, step, v.avoid));
        lessons.set(lesson_row, 0, attempt);
        if v.avoid == RIGHT {
            lessons.mark(lesson_row, 0, "path");
            t.note(format!(
                "The evaluator blames \"{}\", which was done right. The lesson it leaves will push the next attempts \
                 into the pitfall there",
                names[step]
            ));
        }
        for dropped in memory.learn(step, v.avoid, lesson_row) {
            lessons.mark(dropped, 0, "frontier");
        }
        t.set("lessons in memory", memory.size());
    }
    t.note(format!("None of the {} attempts passes", s.max_attempts));
    0
}

struct Solved {
    lessons: i64, // episodes the loop with lessons solved in the end
    blind: i64,
}

/// Run many episodes both ways, each pair from the same random draws, and chart the share solved
/// within 1, 2, ... attempts.
fn compare(pulls: &[i64], s: Settings, episodes: i64, prng: &mut Prng, chart: &TracedPlot) -> Solved {
    // solved_lessons[k]: episodes that passed on attempt k
    let mut solved_lessons = vec![0i64; s.max_attempts + 1];
    let mut solved_blind = vec![0i64; s.max_attempts + 1];
    for _e in 0..episodes {
        let seed = prng.next_int(1000000000i64);
        let mut first = Prng::new(seed as u64);
        solved_lessons[episode(pulls, Settings { with_lessons: true, ..s }, &mut first)] += 1;
        let mut second = Prng::new(seed as u64);
        solved_blind[episode(pulls, Settings { with_lessons: false, ..s }, &mut second)] += 1;
    }
    let mut within_lessons = 0;
    let mut within_blind = 0;
    for k in 1..=s.max_attempts {
        within_lessons += solved_lessons[k];
        within_blind += solved_blind[k];
        chart.add("with lessons", k, 100.0 * within_lessons as f64 / episodes as f64);
        chart.add("blind retries", k, 100.0 * within_blind as f64 / episodes as f64);
    }
    Solved { lessons: within_lessons, blind: within_blind }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Done right");
    t.legend("target", "Pitfall");
    t.legend("pivot", "Blamed by the evaluator");
    t.legend("path", "Wrong lesson");
    t.legend("frontier", "No longer in memory");
    let mut task = Steps { names: Vec::new(), pitfalls: Vec::new(), pulls: Vec::new() };
    for step in input["steps"].as_array() {
        task.names.push(step["name"].as_str().to_string());
        task.pitfalls.push(step["pitfall"].as_str().to_string());
        task.pulls.push(step["pull"].as_i64());
    }
    let settings = Settings {
        with_lessons: input["mode"].as_str() == "lessons",
        capacity: input["capacity"].as_usize(),
        error: input["evaluator_error"].as_i64(),
        max_attempts: input["max_attempts"].as_usize(),
    };
    let max_attempts = settings.max_attempts;
    let episodes = input["episodes"].as_i64();
    let mut shown = Prng::new(input["seed"].as_u64());
    show_episode(&task, settings, &mut shown, t);
    let chart = t.plot(
        "solved within this many attempts",
        &["with lessons", "blind retries"],
        "attempts",
        "percent of episodes",
    );
    let mut many = Prng::new(input["seed"].as_u64());
    let solved = compare(&task.pulls, settings, episodes, &mut many, &chart);
    t.set("solved with lessons", format!("{} of {episodes}", solved.lessons));
    t.set("solved by blind retries", format!("{} of {episodes}", solved.blind));
    t.note(format!(
        "Over {episodes} episodes of up to {max_attempts} attempts, the loop with lessons solves {} and blind retries \
         solve {}. Each pair of episodes starts from the same random draws",
        solved.lessons, solved.blind
    ));
}
