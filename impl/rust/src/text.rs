//! Strings drawn as rows of character tiles, and pegs holding discs.

use std::panic::Location;

use crate::num::index;
use crate::tracer::{Where, fields};
use crate::{Int, Json, Tracer};

/// A string of printable ASCII characters, drawn as a row of tiles. Positions count bytes, which
/// for ASCII are characters, as in every other language.
pub struct TracedText {
    t: Tracer,
    id: String,
    s: String,
}

impl TracedText {
    pub(crate) fn new(t: &Tracer, id: &str, text: String, at: Where) -> TracedText {
        t.emit("text.new", fields!["id" => id, "text" => text.as_str()], at);
        TracedText {
            t: t.clone(),
            id: id.to_string(),
            s: text,
        }
    }

    pub fn size(&self) -> usize {
        self.s.len()
    }

    /// Character i, recorded as a read.
    #[track_caller]
    pub fn get(&self, i: impl Int) -> char {
        self.t.emit(
            "text.get",
            fields!["id" => &self.id, "i" => i.to_i64()],
            Location::caller(),
        );
        self.s.as_bytes()[index(i)] as char
    }

    /// Character i, untraced.
    pub fn peek(&self, i: impl Int) -> char {
        self.s.as_bytes()[index(i)] as char
    }

    /// The whole string, untraced.
    pub fn as_str(&self) -> &str {
        &self.s
    }

    /// Is character i the same as character j of `other`? `other` may be this text.
    #[track_caller]
    pub fn equal(&self, i: impl Int, other: &TracedText, j: impl Int) -> bool {
        self.t.emit(
            "text.compare",
            fields!["id" => &self.id, "i" => i.to_i64(), "other" => &other.id, "j" => j.to_i64()],
            Location::caller(),
        );
        self.s.as_bytes()[index(i)] == other.s.as_bytes()[index(j)]
    }

    /// Draw this text under another, with its first character below position `offset`.
    #[track_caller]
    pub fn align(&self, under: &TracedText, offset: impl Int) {
        self.t.emit(
            "text.align",
            fields!["id" => &self.id, "under" => &under.id, "offset" => offset.to_i64()],
            Location::caller(),
        );
    }

    /// Add characters at the end.
    #[track_caller]
    pub fn append(&mut self, text: &str) {
        self.s.push_str(text);
        self.t.emit(
            "text.append",
            fields!["id" => &self.id, "text" => text],
            Location::caller(),
        );
    }

    /// Remove `count` characters starting at `i` and put `text` in their place.
    #[track_caller]
    pub fn splice(&mut self, i: impl Int, count: impl Int, text: &str) {
        let start = index(i).min(self.s.len());
        let end = (start + index(count)).min(self.s.len());
        self.s.replace_range(start..end, text);
        self.t.emit(
            "text.splice",
            fields!["id" => &self.id, "i" => i.to_i64(), "count" => count.to_i64(), "text" => text],
            Location::caller(),
        );
    }

    /// Replace character `i`.
    #[track_caller]
    pub fn set(&mut self, i: impl Int, c: char) {
        self.splice(i, 1, c.encode_utf8(&mut [0u8; 4]));
    }

    /// Insert characters before position `i`.
    #[track_caller]
    pub fn insert(&mut self, i: impl Int, text: &str) {
        self.splice(i, 0, text);
    }

    /// Remove `count` characters starting at `i`.
    #[track_caller]
    pub fn remove(&mut self, i: impl Int, count: impl Int) {
        self.splice(i, count, "");
    }

    /// Remove every character.
    #[track_caller]
    pub fn clear(&mut self) {
        let n = self.s.len();
        self.splice(0, n, "");
    }

    #[track_caller]
    pub fn mark(&self, i: impl Int, state: &str) {
        self.t.emit(
            "text.mark",
            fields!["id" => &self.id, "i" => i.to_i64(), "state" => state],
            Location::caller(),
        );
    }

    /// Highlight the inclusive range lo..hi. lo > hi removes it.
    #[track_caller]
    pub fn range(&self, name: &str, lo: impl Int, hi: impl Int) {
        self.t.emit(
            "text.range",
            fields!["id" => &self.id, "name" => name, "lo" => lo.to_i64(), "hi" => hi.to_i64()],
            Location::caller(),
        );
    }

    /// Show a named index pointer. -1 removes it.
    #[track_caller]
    pub fn pointer(&self, name: &str, i: impl Int) {
        self.t.emit(
            "text.pointer",
            fields!["id" => &self.id, "name" => name, "i" => i.to_i64()],
            Location::caller(),
        );
    }
}

/// Pegs holding discs of different sizes, as in the Tower of Hanoi.
pub struct TracedPegs {
    t: Tracer,
    id: String,
    p: Vec<Vec<i64>>,
}

impl TracedPegs {
    pub(crate) fn new(t: &Tracer, id: &str, names: Json, discs: i64, at: Where) -> TracedPegs {
        let mut p = vec![Vec::new(); names.len()];
        if let Some(first) = p.first_mut() {
            first.extend((1..=discs).rev());
        }
        t.emit("pegs.new", fields!["id" => id, "pegs" => names, "discs" => discs], at);
        TracedPegs {
            t: t.clone(),
            id: id.to_string(),
            p,
        }
    }

    /// The number of pegs.
    pub fn count(&self) -> usize {
        self.p.len()
    }

    /// The number of discs on a peg.
    pub fn height(&self, peg: impl Int) -> usize {
        self.p[index(peg)].len()
    }

    /// The size of the top disc on a peg, or 0 if the peg is empty.
    pub fn top(&self, peg: impl Int) -> i64 {
        self.p[index(peg)].last().copied().unwrap_or(0)
    }

    /// Move the top disc of one peg to the top of another (`move` is a Rust keyword). A disc may
    /// not go on a smaller one.
    #[track_caller]
    pub fn move_disc(&mut self, source: impl Int, target: impl Int) {
        let (from, to) = (index(source), index(target));
        let Some(&disc) = self.p[from].last() else {
            panic!("there is no disc to move");
        };
        if self.p[to].last().is_some_and(|&top| top < disc) {
            panic!("a disc may not go on a smaller one");
        }
        self.p[from].pop();
        self.p[to].push(disc);
        self.t.emit(
            "pegs.move",
            fields!["id" => &self.id, "from" => source.to_i64(), "to" => target.to_i64()],
            Location::caller(),
        );
    }
}
