//! A Bloom filter: a few bits per key answer "was this key added?" with "definitely not"
//! or "probably yes", without storing the keys.

use algoviz::prelude::*;

const MULTIPLIERS: [i64; 3] = [31, 37, 41]; // one hash function for each multiplier

/// A number computed from every letter of the word. Each multiplier gives a different function.
fn hash_of(word: &str, multiplier: i64) -> i64 {
    let mut h: i64 = 0;
    for &letter in word.as_bytes() {
        // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
        h = (h * multiplier + letter as i64) & 0x7fff_ffff;
    }
    h
}

/// A set of words that can be added to and asked about, but never listed or removed from.
struct BloomFilter {
    t: Tracer,
    bits: TracedArray,
}

impl BloomFilter {
    fn new(t: &Tracer, size: usize) -> BloomFilter {
        BloomFilter { t: t.clone(), bits: t.array("bits", vec![0; size]) }
    }

    /// The three bits that belong to a word: one from each hash function.
    fn positions(&self, word: &str) -> [usize; 3] {
        MULTIPLIERS.map(|multiplier| (hash_of(word, multiplier) % self.bits.size() as i64) as usize)
    }

    /// Set the word's three bits.
    fn add(&mut self, word: &str) {
        for position in self.locate(word) {
            self.bits.set(position, 1);
        }
    }

    /// False means the word was never added. True means it probably was.
    fn might_contain(&self, word: &str) -> bool {
        for position in self.locate(word) {
            if self.bits.get(position) == 0 {
                self.t.note(format!("{word}: definitely not added, because bit {position} is 0"));
                return false;
            }
        }
        self.t.note(format!("{word}: probably added, because all three bits are 1"));
        true
    }

    /// Hash the word three ways and point at its three bits.
    fn locate(&self, word: &str) -> [usize; 3] {
        let place = self.positions(word);
        self.t.set("hash", format!("{word}: bits {}, {}, {}", place[0], place[1], place[2]));
        for (k, &position) in place.iter().enumerate() {
            self.bits.pointer(&format!("h{}", k + 1), position);
        }
        place
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut words = BloomFilter::new(t, input["bits"].as_usize());
    for operation in input["operations"].as_array() {
        let word = operation[1].as_str();
        match operation[0].as_str() {
            "add" => words.add(word),
            "query" => {
                words.might_contain(word);
            }
            _ => {}
        }
    }
}
