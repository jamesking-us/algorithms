//! Regular expressions by backtracking: try one way to match, and when it fails, go back and try the next.

use algoviz::prelude::*;

/// Matches a whole text against an expression of characters, `.` and the repetitions `*`, `+` and `?`.
///
/// A repetition applies to the single character or `.` before it. Repetitions are greedy:
/// they try to take as many characters as they can, and give them back one at a time.
struct Matcher<'a> {
    regex: &'a TracedText,
    text: &'a TracedText,
    t: &'a Tracer,
    calls: i64,
}

impl<'a> Matcher<'a> {
    fn new(regex: &'a TracedText, text: &'a TracedText, t: &'a Tracer) -> Matcher<'a> {
        Matcher { regex, text, t, calls: 0 }
    }

    fn matches(&mut self) -> bool {
        let found = self.match_here(0, 0);
        self.regex.pointer("r", -1);
        self.text.pointer("i", -1);
        if found {
            self.text.range("match", 0, self.text.size() as i64 - 1);
            self.t.note(format!("It matches, after {} calls", self.calls));
        } else {
            self.t.note(format!("Every choice has been tried, in {} calls: no match", self.calls));
        }
        found
    }

    /// Does the character or `.` at regex[r] match text[i]?
    fn one(&self, r: i64, i: i64) -> bool {
        if i >= self.text.size() as i64 {
            return false;
        }
        if self.regex.peek(r) == '.' {
            return true;
        }
        self.regex.equal(r, self.text, i)
    }

    /// Does regex[r:] match all of text[i:]? Tries each choice in turn, most greedy first.
    fn match_here(&mut self, r: i64, i: i64) -> bool {
        self.calls += 1;
        self.t.enter("match", &[("r", r.into()), ("i", i.into())]);
        self.t.set("calls", self.calls);
        self.regex.pointer("r", r);
        self.text.pointer("i", i);
        let found = self.attempt(r, i);
        self.t.exit();
        found
    }

    fn attempt(&mut self, r: i64, i: i64) -> bool {
        let size = self.regex.size() as i64;
        if r == size {
            return i == self.text.size() as i64; // the expression is used up: the text must be too
        }
        let op = if r + 1 < size { self.regex.peek(r + 1) } else { '\0' };
        if op != '?' && op != '*' && op != '+' {
            // a single character or `.`
            return self.one(r, i) && self.match_here(r + 1, i + 1);
        }
        // A repetition: the range named after it shows the characters it has taken.
        let piece = format!("{}{op} at {r}", self.regex.peek(r));
        if op == '?' {
            // take one, or else take none
            if self.one(r, i) {
                self.text.range(&piece, i, i);
                if self.match_here(r + 2, i + 1) {
                    return true;
                }
                self.text.range(&piece, i, i - 1);
            }
            return self.match_here(r + 2, i);
        }
        // * and +: take as many as possible, then give them back one at a time.
        let fewest = if op == '+' { 1 } else { 0 };
        let mut most = 0;
        while self.one(r, i + most) {
            most += 1;
        }
        let mut taken = most;
        while taken >= fewest {
            self.text.range(&piece, i, i + taken - 1); // empty, and so not shown, when nothing is taken
            if self.match_here(r + 2, i + taken) {
                return true;
            }
            taken -= 1;
        }
        if fewest > 0 {
            self.text.range(&piece, i, i - 1); // + never tries taking none, so its range is still showing
        }
        false
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let regex = t.text("regex", input["regex"].as_str());
    let text = t.text("text", input["text"].as_str());
    Matcher::new(&regex, &text, t).matches();
}
