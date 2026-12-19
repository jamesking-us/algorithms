//! A quotient filter: a compact table of hash fingerprints that answers "was this word added?"
//! with "definitely not" or "probably yes". Each fingerprint is split into a quotient, which picks
//! a slot, and a remainder, which is stored; three bits per slot say where each remainder belongs.

use algoviz::prelude::*;

const OCCUPIED: i64 = 0; // the rows of the table
const CONTINUATION: i64 = 1;
const SHIFTED: i64 = 2;
const REMAINDER: i64 = 3;

/// A number computed from every letter of the word.
fn hash_of(word: &str) -> i64 {
    let mut h: i64 = 0;
    for &letter in word.as_bytes() {
        h = (h * 31 + letter as i64) & 0x7FFF_FFFF; // keep 31 bits: the same in every language
    }
    h
}

/// The top `bits` bits of the word's hash, multiplied by a constant to mix the letters together.
fn fingerprint_of(word: &str, bits: i64) -> i64 {
    let mixed = hash_of(word) * 2_654_435_761 % 4_294_967_296;
    mixed >> (32 - bits)
}

/// x written in `width` binary digits.
fn binary(x: i64, width: i64) -> String {
    (0..width).rev().map(|k| if ((x >> k) & 1) == 1 { '1' } else { '0' }).collect()
}

/// A set of words kept as fingerprints of q + r bits in 2^q slots.
///
/// The top q bits of a fingerprint, its quotient, name its home slot; the slot stores only
/// the low r bits, its remainder. Remainders with the same quotient sit together in a run, runs
/// sit in order of quotient, and a run is pushed right when the slots it wants are taken. In each
/// slot, `occupied` says some fingerprint has this slot as its home, `continuation` that the
/// remainder here is not the first of its run, and `shifted` that it is not in its home slot.
struct QuotientFilter {
    t: Tracer,
    q: i64,
    r: i64,
    size: i64,
    slots: TracedGrid,
    count: i64,
    marked: Vec<i64>, // cells the last operation marked, as row * size + slot
    walked: bool,     // whether the last operation showed where a cluster and a run start
}

impl QuotientFilter {
    fn new(t: &Tracer, quotient_bits: i64, remainder_bits: i64) -> QuotientFilter {
        let size = 1 << quotient_bits;
        let labels: Vec<String> = (0..size).map(|slot| slot.to_string()).collect();
        let slots = t.table("slots", &["occupied", "continuation", "shifted", "remainder"], &labels);
        t.legend("target", "Home slot");
        t.legend("path", "Run");
        t.legend("done", "Match");
        QuotientFilter {
            t: t.clone(),
            q: quotient_bits,
            r: remainder_bits,
            size,
            slots,
            count: 0,
            marked: Vec::new(),
            walked: false,
        }
    }

    /// The word's quotient and remainder, shown in binary.
    fn split(&self, word: &str) -> (i64, i64) {
        let fingerprint = fingerprint_of(word, self.q + self.r);
        let quotient = fingerprint >> self.r;
        let remainder = fingerprint & ((1 << self.r) - 1);
        self.t.set(
            "fingerprint",
            format!(
                "{word}: {} {}, quotient {quotient}, remainder {remainder}",
                binary(quotient, self.q),
                binary(remainder, self.r)
            ),
        );
        (quotient, remainder)
    }

    /// False means the word was never added. True means it probably was.
    fn might_contain(&mut self, word: &str) -> bool {
        self.clear_marks();
        let (quotient, remainder) = self.split(word);
        self.mark(OCCUPIED, quotient, "target");
        if !self.bit(OCCUPIED, quotient) {
            self.t
                .note(format!("{word}: definitely not added, because no fingerprint has slot {quotient} as its home"));
            return false;
        }
        let mut s = self.run_start(quotient);
        loop {
            self.mark(REMAINDER, s, "path");
            if self.slots.get(REMAINDER, s) == remainder {
                self.mark(REMAINDER, s, "done");
                self.t.note(format!("{word}: probably added, because its run holds remainder {remainder}"));
                return true;
            }
            s = self.next(s);
            if !self.bit(CONTINUATION, s) {
                break;
            }
        }
        self.t.note(format!("{word}: definitely not added, because its run has no remainder {remainder}"));
        false
    }

    /// Store the word's fingerprint. Returns false if it is already there or no slot is free.
    fn add(&mut self, word: &str) -> bool {
        self.clear_marks();
        let (quotient, remainder) = self.split(word);
        self.mark(OCCUPIED, quotient, "target");
        if self.count == self.size {
            self.t.note("Every slot is taken: the filter is full");
            return false;
        }
        if self.is_empty(quotient) {
            self.slots.set(REMAINDER, quotient, remainder);
            self.write_bit(OCCUPIED, quotient, true);
            self.count += 1;
            self.t.note(format!("Slot {quotient} is empty: the remainder goes straight into its home"));
            return true;
        }
        let has_run = self.bit(OCCUPIED, quotient);
        self.write_bit(OCCUPIED, quotient, true); // set first, so the walk below stops at this slot
        let mut s = self.run_start(quotient);
        if has_run {
            self.t
                .note(format!("Slot {quotient} already has a run, starting at slot {s}: the remainder joins its end"));
            // Look along the run for the remainder, and add it after the run's last remainder.
            loop {
                self.mark(REMAINDER, s, "path");
                if self.slots.get(REMAINDER, s) == remainder {
                    self.t.note(format!("Remainder {remainder} is already in the run: nothing to add"));
                    return false;
                }
                s = self.next(s);
                if !self.bit(CONTINUATION, s) {
                    break;
                }
            }
        } else {
            self.t.note(format!(
                "Slot {quotient} gets a new run, at slot {s}: after the runs of the home slots before it"
            ));
        }
        self.insert_at(s, remainder, has_run, s != quotient);
        self.count += 1;
        true
    }

    fn bit(&self, row: i64, slot: i64) -> bool {
        self.slots.get(row, slot) == 1
    }

    /// Set or clear one bit, writing only if it changes. A clear bit is shown empty.
    fn write_bit(&mut self, row: i64, slot: i64, on: bool) {
        if on && self.slots.value(row, slot) == 0 {
            self.slots.set(row, slot, 1);
        } else if !on && self.slots.value(row, slot) == 1 {
            self.slots.clear(row, slot);
        }
    }

    /// A slot holds no remainder exactly when all three of its bits are clear.
    fn is_empty(&self, slot: i64) -> bool {
        !self.bit(OCCUPIED, slot) && !self.bit(CONTINUATION, slot) && !self.bit(SHIFTED, slot)
    }

    fn next(&self, slot: i64) -> i64 {
        (slot + 1) % self.size
    }

    /// The slot where the run of `quotient` starts, or would start. Its occupied bit must be set.
    ///
    /// Walk back to the start of the cluster, the nearest slot whose remainder is not shifted.
    /// From there, runs come in order of quotient: skip one run for each occupied slot passed
    /// on the way forward to the home slot.
    fn run_start(&mut self, quotient: i64) -> i64 {
        let mut b = quotient;
        while self.bit(SHIFTED, b) {
            b = (b + self.size - 1) % self.size;
        }
        self.t.set("cluster start", b);
        let mut s = b;
        while b != quotient {
            s = self.next(s); // skip the rest of the run that starts at s
            while self.bit(CONTINUATION, s) {
                s = self.next(s);
            }
            b = self.next(b); // and go on to the next home slot that has a run
            while !self.bit(OCCUPIED, b) {
                b = self.next(b);
            }
        }
        self.t.set("run start", s);
        self.walked = true;
        s
    }

    /// Put a remainder in slot s, first moving everything from s up to the next empty slot one to the right.
    fn insert_at(&mut self, s: i64, remainder: i64, continuation: bool, shifted: bool) {
        let mut e = s;
        while !self.is_empty(e) {
            e = self.next(e);
        }
        let last = (e + self.size - 1) % self.size;
        if last == s {
            self.t.note(format!("Make room: move the remainder in slot {s} one slot right"));
        } else if e != s {
            self.t.note(format!("Make room: move the remainders in slots {s} to {last} one slot right"));
        }
        let mut j = e;
        while j != s {
            let i = (j + self.size - 1) % self.size;
            let moved = self.slots.get(REMAINDER, i);
            self.slots.set(REMAINDER, j, moved);
            let follows = self.slots.value(CONTINUATION, i) == 1;
            self.write_bit(CONTINUATION, j, follows);
            self.write_bit(SHIFTED, j, true); // one slot further from its home than before
            j = i;
        }
        self.slots.set(REMAINDER, s, remainder);
        self.write_bit(CONTINUATION, s, continuation);
        self.write_bit(SHIFTED, s, shifted);
    }

    fn mark(&mut self, row: i64, slot: i64, state: &str) {
        self.slots.mark(row, slot, state);
        let cell = row * self.size + slot;
        if !self.marked.contains(&cell) {
            self.marked.push(cell);
        }
    }

    /// Clear what the last operation marked and showed.
    fn clear_marks(&mut self) {
        for &cell in &self.marked {
            self.slots.mark(cell / self.size, cell % self.size, "idle");
        }
        self.marked.clear();
        if self.walked {
            self.t.set("cluster start", Json::Null);
            self.t.set("run start", Json::Null);
            self.walked = false;
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let quotient_bits = input["quotient_bits"].as_i64();
    let remainder_bits = input["remainder_bits"].as_i64();
    let mut words = QuotientFilter::new(t, quotient_bits, remainder_bits);
    let mut added: Vec<String> = Vec::new();
    let width = quotient_bits + remainder_bits;
    for operation in input["operations"].as_array() {
        let word = operation[1].as_str();
        match operation[0].as_str() {
            "add" => {
                words.add(word);
                added.push(word.to_string());
            }
            "query" => {
                if words.might_contain(word)
                    && !added.iter().any(|other| other == word)
                    && let Some(other) =
                        added.iter().find(|other| fingerprint_of(other, width) == fingerprint_of(word, width))
                {
                    t.note(format!("A false positive: {word} was never added, but {other} has the same fingerprint"));
                }
            }
            _ => {}
        }
    }
}
