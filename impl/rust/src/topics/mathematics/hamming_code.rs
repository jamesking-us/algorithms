//! Hamming code: four data bits protected by three parity bits, so that any single flipped bit can be
//! found and put right. The parity bits sit at positions 1, 2 and 4; parity bit p covers every position
//! whose number has p in its binary form. The checks that fail on arrival add up to the position of the
//! flipped bit. An eighth bit, the parity of all the others, tells one flipped bit from two.

use algoviz::prelude::*;

const PARITY: [i64; 3] = [1, 2, 4]; // positions of the parity bits: the powers of two
const DATA: [i64; 4] = [3, 5, 6, 7]; // positions of the data bits: all the others
const OVERALL: i64 = 8; // position of the extra parity bit of the extended code
// rows of the codeword table
const BINARY: usize = 0;
const SENT: usize = 1;
const RECEIVED: usize = 2;
const DECODED: usize = 3;

fn position_labels(extended: bool) -> Vec<&'static str> {
    let mut labels = vec!["1 p1", "2 p2", "3 d1", "4 p4", "5 d2", "6 d3", "7 d4"];
    if extended {
        labels.push("8 p8");
    }
    labels
}

fn check_labels(extended: bool) -> Vec<&'static str> {
    let mut labels = vec!["check 1", "check 2", "check 4"];
    if extended {
        labels.push("check all");
    }
    labels
}

/// One codeword on its way from sender to receiver. Positions count from 1; column c is position c + 1.
struct Hamming {
    extended: bool,
    t: Tracer,
    length: i64,
    word: TracedGrid,
    checks: TracedGrid,
}

impl Hamming {
    fn new(extended: bool, t: &Tracer) -> Hamming {
        let mut code = Hamming {
            extended,
            t: t.clone(),
            length: if extended { 8 } else { 7 },
            word: t.table("codeword", &["binary", "sent", "received", "decoded"], &position_labels(extended)),
            checks: t.table("checks", &check_labels(extended), &["fails"]),
        };
        for position in 1..8 {
            let mut digits = String::new();
            for p in [4, 2, 1] {
                digits.push(if position & p != 0 { '1' } else { '0' });
            }
            code.word.set_text(BINARY, position - 1, &digits);
        }
        code
    }

    /// Place the data bits, then set each parity bit so that the positions it covers hold an even number of 1s.
    fn encode(&mut self, data: &[i64]) -> Vec<i64> {
        for k in 0..DATA.len() {
            self.word.set(SENT, DATA[k] - 1, data[k]);
        }
        for p in PARITY {
            let mut covered = Vec::new();
            for position in 1..8 {
                if (position & p) != 0 && position != p {
                    covered.push(position);
                }
            }
            let bit = self.parity(SENT, &covered);
            self.word.set(SENT, p - 1, bit);
        }
        if self.extended {
            let bit = self.parity(SENT, &[1, 2, 3, 4, 5, 6, 7]);
            self.word.set(SENT, OVERALL - 1, bit);
        }
        let mut sent = Vec::new();
        for c in 0..self.length {
            sent.push(self.word.value(SENT, c));
        }
        sent
    }

    /// Copy the codeword to the receiver, flipping the bits at the given positions on the way.
    fn transmit(&mut self, flips: &[i64]) {
        for c in 0..self.length {
            self.word.set(RECEIVED, c, self.word.value(SENT, c));
        }
        for &position in flips {
            self.word.set(RECEIVED, position - 1, 1 - self.word.value(RECEIVED, position - 1));
            self.word.mark(RECEIVED, position - 1, "target");
        }
    }

    /// The data bits the receiver settles on, or nothing if it can tell that it cannot correct the word.
    fn decode(&mut self) -> Option<Vec<i64>> {
        let syndrome = self.syndrome();
        let mut wrong = syndrome; // the position the decoder will flip back; 0 for none
        if self.extended {
            let odd = self.parity(RECEIVED, &[1, 2, 3, 4, 5, 6, 7, 8]);
            self.checks.set(3, 0, odd);
            if odd != 0 {
                self.checks.mark(3, 0, "target");
                if syndrome == 0 {
                    wrong = OVERALL; // the three checks pass: the extra parity bit itself was hit
                }
            } else if syndrome != 0 {
                self.t.note(format!(
                    "The checks point at position {syndrome}, but the parity of all eight bits is even: two bits were flipped. Detected, not corrected"
                ));
                return None;
            }
        }
        if wrong == 0 {
            self.t.note("Every check passes: the word is accepted as it is");
        } else if wrong == OVERALL {
            self.t.note("Only the parity of all eight bits is odd: bit 8 itself was flipped");
        } else {
            let mut failed = Vec::new();
            for p in PARITY {
                if syndrome & p != 0 {
                    failed.push(p.to_string());
                }
            }
            let at = syndrome.to_string();
            if failed.len() == 1 {
                self.t.note(format!("Only check {at} fails: flip bit {at} back"));
            } else {
                let sum = failed.join(" + ");
                self.t.note(format!("The failing checks add up to {sum} = {at}: flip bit {at} back"));
            }
        }
        for c in 0..self.length {
            let bit = self.word.value(RECEIVED, c);
            self.word.set(DECODED, c, if c == wrong - 1 { 1 - bit } else { bit });
        }
        if wrong != 0 {
            self.word.mark(DECODED, wrong - 1, "done");
        }
        let mut data = Vec::new();
        for position in DATA {
            data.push(self.word.value(DECODED, position - 1));
        }
        Some(data)
    }

    /// 1 if an odd number of the given positions hold a 1.
    fn parity(&self, row: usize, positions: &[i64]) -> i64 {
        let mut odd = 0;
        for &position in positions {
            odd ^= self.word.get(row, position - 1);
        }
        odd
    }

    /// Run the three checks on the received word. The numbers of the checks that fail, added up.
    fn syndrome(&mut self) -> i64 {
        let mut total = 0;
        for i in 0..PARITY.len() {
            let p = PARITY[i];
            let mut covered = Vec::new();
            for position in 1..8 {
                if position & p != 0 {
                    covered.push(position);
                }
            }
            let fails = self.parity(RECEIVED, &covered);
            self.checks.set(i, 0, fails);
            if fails != 0 {
                self.checks.mark(i, 0, "target");
                total += p;
            }
        }
        self.t.set("syndrome", total);
        total
    }
}

fn bits(values: &[i64]) -> String {
    let mut text = String::new();
    for v in values {
        text += &v.to_string();
    }
    text
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Flipped, or a failing check");
    t.legend("done", "Corrected");
    let data = input["data"].as_i64_vec();
    let flips = input["flips"].as_i64_vec();
    let mut code = Hamming::new(input["extended"].as_bool(), t);
    t.set("data", bits(&data));
    t.note(
        "Data bits go to positions 3, 5, 6 and 7. Each parity bit makes the positions it covers hold an even number of 1s",
    );
    code.encode(&data);
    if !flips.is_empty() {
        let mut which = format!("bit {}", flips[0]);
        for flip in &flips[1..] {
            which += &format!(" and bit {flip}");
        }
        t.note(format!("In transit, noise flips {which}"));
    } else {
        t.note("The word arrives as it was sent");
    }
    code.transmit(&flips);
    let decoded = code.decode();
    if let Some(decoded) = decoded {
        t.set("decoded data", bits(&decoded));
        if decoded != data {
            t.note(format!(
                "Decoded {}, but {} was sent: with two flips the checks point at a third bit, and the decoder cannot know",
                bits(&decoded),
                bits(&data)
            ));
        }
    }
}
