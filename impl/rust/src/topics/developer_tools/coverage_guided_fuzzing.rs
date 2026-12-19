//! Coverage-guided fuzzing: feed a program inputs made by small random changes to earlier inputs, and
//! watch which branches each run reaches. An input that reaches a branch no earlier input reached is kept
//! in the corpus and mutated further, so the fuzzer climbs through nested checks one at a time instead of
//! having to guess them all at once. The target is a stand-in for a parser: a chain of checks on the bytes
//! of its input, with a bug behind the last one.

use algoviz::prelude::*;

const SHOWN: i64 = 5; // how many runs are shown in full before the trace skips to the ones that find something

/// One check of the program under test: the bytes from `at` on must equal `text`.
struct Check {
    at: usize,
    text: String,
}

/// The program under test. Each check compares some bytes of the input with a constant and is only
/// reached if the one before it passed. Return how many passed; all of them means the bug.
fn checks_passed(data: &str, checks: &[Check]) -> usize {
    let mut passed = 0;
    for check in checks {
        let end = (check.at + check.text.len()).min(data.len());
        if data.get(check.at..end) != Some(check.text.as_str()) {
            break;
        }
        passed += 1;
    }
    passed
}

/// Change the input in one place: one byte to a random value or, if there is a dictionary, half of the
/// time a whole dictionary word written over the bytes at a random position.
fn mutate(trial: &mut TracedText, alphabet: &[u8], dictionary: &[String], prng: &mut Prng) {
    let at;
    if !dictionary.is_empty() && prng.next_int(2) == 1 {
        let word = &dictionary[prng.next_int(dictionary.len())];
        let length = word.len();
        at = prng.next_int(trial.size() - length + 1);
        trial.splice(at, length, word);
    } else {
        at = prng.next_int(trial.size());
        let value = alphabet[prng.next_int(alphabet.len())];
        trial.set(at, value as char);
    }
    trial.mark(at, "active");
}

/// Add an input to the table of the corpus: its bytes, with those that pass a check marked, and the run
/// that made it.
fn show_in_corpus(kept: &mut TracedGrid, data: &str, checks: &[Check], execution: i64, passed: usize) {
    let size = data.len();
    let row = kept.add_labelled_row(&(kept.rows() + 1).to_string());
    for (i, &ch) in data.as_bytes().iter().enumerate() {
        kept.set_text(row, i, &(ch as char).to_string());
    }
    kept.set(row, size, execution);
    for check in &checks[..passed] {
        for i in check.at..check.at + check.text.len() {
            kept.mark(row, i, "done");
        }
    }
}

struct Outcome {
    runs: i64,      // how many runs were made
    deepest: usize, // the deepest check passed
    corpus: Vec<String>,
}

/// What the fuzzer is given.
struct Setup<'a> {
    checks: &'a [Check],
    alphabet: &'a str,
    dictionary: &'a [String],
    guided: bool,
    budget: i64,
}

/// The traced structures it draws on.
struct Views<'a> {
    trial: &'a mut TracedText,
    coverage: &'a mut TracedGrid,
    kept: &'a mut TracedGrid,
}

/// Run the program on up to `budget` mutated inputs, stopping at the bug. Without guidance the corpus
/// never grows.
fn fuzz(first: &str, setup: &Setup, prng: &mut Prng, views: Views, t: &Tracer) -> Outcome {
    let Setup { checks, alphabet, dictionary, guided, budget } = *setup;
    let Views { trial, coverage, kept } = views;
    let size = first.len();
    let bug = checks.len();
    let mut corpus = vec![first.to_string()];
    let mut deepest = checks_passed(first, checks);
    show_in_corpus(kept, first, checks, 0, deepest);
    for branch in 0..=deepest {
        coverage.set(0, branch, 0);
        coverage.mark(0, branch, "done");
    }
    for execution in 1..=budget {
        if deepest == bug {
            return Outcome { runs: execution - 1, deepest, corpus };
        }
        let skipping = execution > SHOWN;
        if execution == SHOWN + 1 {
            t.note(
                "Most runs reach nothing new and are thrown away. From here on only the runs that reach a new branch \
                 are shown",
            );
        }
        if skipping {
            t.pause();
        }
        let parent = corpus[prng.next_int(corpus.len())].clone();
        trial.splice(0, size, &parent);
        mutate(trial, alphabet.as_bytes(), dictionary, prng);
        let child = trial.as_str().to_string();
        let passed = checks_passed(&child, checks);
        t.set("checks this run passed", passed);
        if passed > deepest {
            // this run reached a branch that no run before it did
            if skipping {
                t.resume();
                trial.splice(0, size, &child); // show what the skipped steps arrived at
                t.set("checks this run passed", passed);
            }
            t.set("runs", execution);
            for branch in deepest + 1..=passed {
                coverage.set(0, branch, execution);
                coverage.mark(0, branch, "done");
            }
            deepest = passed;
            if guided {
                corpus.push(child.clone());
                show_in_corpus(kept, &child, checks, execution, passed);
            }
        }
        t.resume();
    }
    t.set("runs", budget);
    Outcome { runs: budget, deepest, corpus }
}

/// A check as a column heading: "[0]=c" for one byte, "[1..3]=afe" for several.
fn describe(check: &Check) -> String {
    if check.text.len() == 1 {
        return format!("[{}]={}", check.at, check.text);
    }
    format!("[{}..{}]={}", check.at, check.at + check.text.len() - 1, check.text)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Check passed");
    t.legend("active", "Mutated");
    let first = input["first_input"].as_str();
    let mut checks = Vec::new();
    for check in input["checks"].as_array() {
        checks.push(Check { at: check["at"].as_usize(), text: check["text"].as_str().to_string() });
    }
    let dictionary = input["dictionary"].as_string_vec();
    let guided = input["guided"].as_bool();
    let budget = input["budget"].as_i64();
    let mut trial = t.text("input", first);
    let mut branches = vec!["start".to_string()];
    for check in &checks {
        branches.push(describe(check));
    }
    let mut coverage = t.table("coverage", &["first reached by run"], &branches);
    let mut columns: Vec<String> = (0..first.len()).map(|i| format!("byte {i}")).collect();
    columns.push("made by run".to_string());
    let mut kept = t.table("corpus", NO_LABELS, &columns);
    let mut prng = Prng::new(input["seed"].as_u64());
    let found = fuzz(
        first,
        &Setup { checks: &checks, alphabet: input["alphabet"].as_str(), dictionary: &dictionary, guided, budget },
        &mut prng,
        Views { trial: &mut trial, coverage: &mut coverage, kept: &mut kept },
        t,
    );
    let deepest = found.deepest;
    if deepest == checks.len() {
        t.note(format!(
            "Run {} passes every check and reaches the bug. The corpus holds {} input{}",
            found.runs,
            found.corpus.len(),
            if found.corpus.len() > 1 { "s" } else { "" }
        ));
    } else if !guided {
        t.note(format!(
            "{budget} runs, and check {} never passed. Without coverage feedback every run starts again from the \
             first input, so a byte that was right is never kept",
            deepest + 1
        ));
    } else if checks[deepest].text.len() > 1 {
        t.note(format!(
            "{budget} runs, and check {} never passed. It compares {} bytes at once: getting one of them right \
             reaches no new branch, so nothing is kept to build on",
            deepest + 1,
            checks[deepest].text.len()
        ));
    } else {
        t.note(format!("The budget of {budget} runs is spent before check {} passed", deepest + 1));
    }
}
