//! HyperLogLog: estimate how many different items a stream holds from a few small registers,
//! each remembering the longest run of leading zeros seen among the hashes sent to it.

use std::collections::HashSet;

use algoviz::prelude::*;

const HASH_BITS: i64 = 16; // every item is hashed to this many bits

/// A 16-bit hash of a non-negative integer, scrambled so that every bit looks like a coin toss.
fn hash_of(item: i64) -> i64 {
    let mut h = (item as u32).wrapping_add(0x9E37_79B9); // wrapping arithmetic keeps 32 bits
    h ^= h >> 16;
    h = h.wrapping_mul(0x85EB_CA6B);
    h ^= h >> 13;
    h = h.wrapping_mul(0xC2B2_AE35);
    h ^= h >> 16;
    (h >> 16) as i64 // the top 16 of the 32 bits
}

/// A number written in binary with exactly `width` digits.
fn bits(value: i64, width: i64) -> String {
    (0..width).rev().map(|k| if ((value >> k) & 1) == 1 { '1' } else { '0' }).collect()
}

/// The constant that corrects the bias of the harmonic mean for m registers.
fn alpha(m: usize) -> f64 {
    match m {
        16 => 0.673,
        32 => 0.697,
        64 => 0.709,
        _ => 0.7213 / (1.0 + 1.079 / m as f64),
    }
}

/// A counter of distinct items with 2^index_bits registers, for index_bits from 4 to 8.
struct HyperLogLog {
    t: Tracer,
    index_bits: i64,
    rest_bits: i64,
    registers: TracedArray,
}

impl HyperLogLog {
    fn new(t: &Tracer, index_bits: i64) -> HyperLogLog {
        HyperLogLog {
            t: t.clone(),
            index_bits,
            rest_bits: HASH_BITS - index_bits,
            registers: t.array("registers", vec![0; 1 << index_bits]),
        }
    }

    /// Which register an item is sent to: the first index_bits bits of its hash.
    fn register_of(&self, item: i64) -> i64 {
        hash_of(item) >> self.rest_bits
    }

    /// Where the first 1 is among the remaining bits of the hash, counting from 1.
    ///
    /// A hash whose remaining bits are all 0 gets one more than their number.
    fn rank_of(&self, item: i64) -> i64 {
        let rest = hash_of(item) & ((1 << self.rest_bits) - 1);
        let mut rank = 1;
        let mut probe = 1 << (self.rest_bits - 1);
        while probe > 0 && (rest & probe) == 0 {
            rank += 1;
            probe >>= 1;
        }
        rank
    }

    /// Whether adding the item would change a register. Untraced.
    fn raises(&self, item: i64) -> bool {
        self.rank_of(item) > self.registers.peek(self.register_of(item))
    }

    /// Take one item of the stream into account.
    fn add(&mut self, item: i64) {
        let h = hash_of(item);
        let reg = self.register_of(item);
        let rank = self.rank_of(item);
        let rest = h & ((1 << self.rest_bits) - 1);
        self.t.set("hash", format!("{item}: {} | {}", bits(reg, self.index_bits), bits(rest, self.rest_bits)));
        self.registers.pointer("register", reg);
        self.t.set("rank", rank);
        if rank > self.registers.get(reg) {
            self.registers.set(reg, rank); // a register keeps the largest rank it has seen
        }
    }

    /// About how many different items have been added.
    fn estimate(&self) -> i64 {
        let m = self.registers.size();
        let mut total = 0.0; // the sum of 2^-register over all registers
        let mut zeros = 0;
        for j in 0..m {
            let value = self.registers.peek(j);
            total += 1.0 / (1i64 << value) as f64;
            if value == 0 {
                zeros += 1;
            }
        }
        let raw = (alpha(m) * m as f64 * m as f64 / total) as i64;
        self.t.set("zero registers", zeros);
        self.t.set("raw estimate", raw);
        let mut estimate = raw;
        if raw <= (5 * m / 2) as i64 && zeros > 0 {
            // Few items and registers still untouched: counting the untouched ones is more accurate.
            estimate = (m as f64 * fmath::log(m as f64 / zeros as f64)) as i64;
            self.t.note(format!(
                "The raw estimate {raw} is small and {zeros} of the {m} registers are still zero: use {m} × ln({m}/{zeros}) instead"
            ));
        }
        self.t.set("estimate", estimate);
        estimate
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut counter = HyperLogLog::new(t, input["index_bits"].as_i64());
    let shown = input["shown"].as_i64(); // this many items are shown in full; after that, only those that raise a register
    let mut seen: HashSet<i64> = HashSet::new(); // the exact answer, which costs the memory the registers save
    let mut added = 0;
    for stream in input["streams"].as_array() {
        for entry in stream.as_array() {
            let item = entry.as_i64();
            if added == shown {
                t.note("From here on, only the items that raise a register are shown");
            }
            let quiet = added >= shown && !counter.raises(item);
            if quiet {
                t.pause();
            }
            counter.add(item);
            if quiet {
                t.resume();
            }
            seen.insert(item);
            added += 1;
        }
        let estimate = counter.estimate();
        t.note(format!(
            "After {added} items the estimate is {estimate} distinct items. The true count is {}",
            seen.len()
        ));
    }
}
