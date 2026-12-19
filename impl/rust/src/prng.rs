//! SplitMix64, as specified in spec/trace-v1.md. The only source of randomness a topic may use.

use crate::Int;

#[derive(Clone, Debug)]
pub struct Prng {
    state: u64,
}

impl Prng {
    pub fn new(seed: u64) -> Prng {
        Prng { state: seed }
    }

    pub fn next_u64(&mut self) -> u64 {
        self.state = self.state.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = self.state;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        z ^ (z >> 31)
    }

    /// An integer in `[0, bound)`, of the same type as `bound`: `next_int(n)` with `n: usize`
    /// gives a `usize` ready to index with. `bound` must be at least 1.
    #[track_caller]
    pub fn next_int<I: Int>(&mut self, bound: I) -> I {
        let bound = bound.to_i64();
        assert!(bound >= 1, "next_int needs a bound of at least 1, not {bound}");
        I::from_i64((self.next_u64() % bound as u64) as i64)
    }

    /// A double in `[0, 1)`.
    pub fn next_double(&mut self) -> f64 {
        (self.next_u64() >> 11) as f64 * (1.0 / 9007199254740992.0)
    }

    /// Approximately standard normal: the sum of twelve uniform numbers, minus six.
    pub fn next_gaussian(&mut self) -> f64 {
        let mut total = 0.0;
        for _ in 0..12 {
            total += self.next_double();
        }
        total - 6.0
    }

    /// Fisher-Yates, from the end: for i = n-1 down to 1, swap item i with item next_int(i + 1).
    pub fn shuffle<T>(&mut self, items: &mut [T]) {
        for i in (1..items.len()).rev() {
            let j = self.next_int(i + 1);
            items.swap(i, j);
        }
    }
}
