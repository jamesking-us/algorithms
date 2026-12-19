//! Arithmetic coding: narrow an interval once per symbol, in proportion to its probability; the bits name a point inside it.
//!
//! This is the integer coder of Witten, Neal and Cleary with 8-bit code values. Whenever the
//! interval lies in one half of the code values, the leading bit of every number in it is
//! known: that bit is sent and the interval is doubled, so it never gets too narrow to split.

use algoviz::prelude::*;

const BITS: i64 = 8;
const WHOLE: i64 = 1 << BITS; // code values run from 0 to 255
const HALF: i64 = WHOLE / 2;
const QUARTER: i64 = WHOLE / 4;
const FROM: usize = 0; // the rows of the model: each symbol owns the counts from..to-1 of the total
const TO: usize = 1;
const LINE: f64 = 3.0; // heights in the picture of the number line
const SPLIT: f64 = 2.0;
const LABELS: f64 = 1.3;

/// A table of where each symbol's share of the counts starts and ends.
fn build_model(symbols: &str, counts: &[i64], t: &Tracer) -> TracedGrid {
    let labels: Vec<String> = symbols.chars().map(|ch| ch.to_string()).collect();
    let mut model = t.table("model", &["from", "to"], &labels);
    let mut below = 0;
    for column in 0..symbols.len() {
        model.set(FROM, column, below);
        below += counts[column];
        model.set(TO, column, below);
    }
    model
}

/// The interval of code values low..high that every number still possible lies in, drawn on a number line.
struct Interval<'a> {
    symbols: Vec<u8>,
    model: &'a TracedGrid,
    total: i64,
    low: i64,
    high: i64,
    t: Tracer,
    line: TracedPlane,
}

impl<'a> Interval<'a> {
    fn new(alphabet: &str, table: &'a TracedGrid, t: &Tracer) -> Interval<'a> {
        let symbols = alphabet.as_bytes().to_vec();
        let total = table.value(TO, symbols.len() - 1);
        let spec = Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(WHOLE)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(4)),
            ("x_label", Json::from("code value")),
        ]);
        let line = t.plane("number line", &spec);
        let mut interval = Interval { symbols, model: table, total, low: 0, high: WHOLE - 1, t: t.clone(), line };
        let guides = [("quarter", QUARTER), ("half", HALF), ("three quarters", HALF + QUARTER)];
        for (name, x) in guides {
            interval.line.path(name, &[(x as f64, 0.0), (x as f64, 4.0)], false, "rejected");
            interval.line.add_with(x, 0.4, x.to_string().as_str(), "dot");
        }
        interval.reset();
        interval
    }

    /// Start again from the whole range of code values.
    fn reset(&mut self) {
        self.low = 0;
        self.high = WHOLE - 1;
        self.show();
    }

    /// Draw the interval as a bar from low to high + 1, and show its ends.
    fn show(&self) {
        let left = self.low as f64;
        let right = (self.high + 1) as f64;
        self.line.path(
            "interval",
            &[(left, LINE - 0.2), (right, LINE - 0.2), (right, LINE + 0.2), (left, LINE + 0.2)],
            true,
            "active",
        );
        self.t.set("interval", format!("{}..{}", self.low, self.high));
    }

    /// Where the given number of counts ends within the interval, rounded down.
    fn boundary(&self, count: i64) -> i64 {
        self.low + (self.high - self.low + 1) * count / self.total
    }

    /// Keep the part of the interval that belongs to the symbol in the given column of the model.
    fn narrow(&mut self, column: usize) {
        // Show how the interval divides among the symbols, each in proportion to its count.
        let mut comb = vec![(self.low as f64, SPLIT + 0.4)];
        let mut labels = Vec::new();
        for k in 0..self.symbols.len() {
            let left = self.boundary(self.model.value(FROM, k)) as f64;
            let right = self.boundary(self.model.value(TO, k)) as f64;
            comb.extend([(left, SPLIT), (right, SPLIT), (right, SPLIT + 0.4), (right, SPLIT)]);
            let label = (self.symbols[k] as char).to_string();
            labels.push(self.line.add_with((left + right) / 2.0, LABELS, label.as_str(), "dot"));
        }
        self.line.path("split", &comb, false, None);
        self.line.mark(labels[column], "path");
        let start = self.model.get(FROM, column);
        let end = self.model.get(TO, column);
        let new_high = self.boundary(end) - 1;
        self.low = self.boundary(start);
        self.high = new_high;
        self.show();
        self.line.path("split", &[], false, None);
        self.line.remove_all(&labels);
    }
}

/// Send a bit, then the bits that were pending, each the opposite of it.
fn send(bit: i64, pending: &mut usize, bits: &mut TracedText, t: &Tracer) {
    bits.append(&format!("{bit}{}", (1 - bit).to_string().repeat(*pending)));
    if *pending > 0 {
        *pending = 0;
        t.set("pending", *pending);
    }
}

/// Narrow the interval for each symbol of the message; send a bit each time it falls in one half.
fn encode(message: &TracedText, interval: &mut Interval, bits: &mut TracedText, t: &Tracer) -> String {
    let mut pending = 0; // bits whose value is not known yet: each will be the opposite of the next bit sent
    for i in 0..message.size() {
        let ch = message.get(i) as u8;
        let column = interval.symbols.iter().position(|&c| c == ch).unwrap();
        interval.narrow(column);
        message.mark(i, "done");
        loop {
            if interval.high < HALF {
                send(0, &mut pending, bits, t); // every number in the interval starts with 0
            } else if interval.low >= HALF {
                send(1, &mut pending, bits, t); // every number in the interval starts with 1
                interval.low -= HALF;
                interval.high -= HALF;
            } else if interval.low >= QUARTER && interval.high < HALF + QUARTER {
                // Astride the middle, and narrow: the first bit is not known yet, but the
                // second will be its opposite. Zoom in on the middle half and remember that.
                pending += 1;
                t.set("pending", pending);
                interval.low -= QUARTER;
                interval.high -= QUARTER;
            } else {
                break;
            }
            interval.low *= 2;
            interval.high = 2 * interval.high + 1;
            interval.show();
        }
    }
    // Two more bits pick a quarter that lies inside the interval, whatever bits come after them.
    pending += 1;
    send(if interval.low < QUARTER { 0 } else { 1 }, &mut pending, bits, t);
    bits.as_str().to_string()
}

/// The next bit to read; past the end, the bits are taken to be 0.
fn next_bit(bits: &TracedText, position: &mut usize) -> i64 {
    let mut bit = 0;
    if *position < bits.size() {
        bit = bits.get(*position) as i64 - '0' as i64;
    }
    *position += 1;
    bit
}

/// Follow the encoder's intervals, choosing at each step the symbol whose part contains the received value.
fn decode(bits: &TracedText, interval: &mut Interval, decoded: &mut TracedText, t: &Tracer) -> String {
    let mut position = 0; // the next bit to read
    let mut value = 0;
    for _ in 0..BITS {
        value = 2 * value + next_bit(bits, &mut position);
    }
    let point = interval.line.add_with(value, LINE, "value", "diamond");
    let end = *interval.symbols.last().unwrap();
    loop {
        // Which share of the counts does the value fall in? The same rounding as the encoder's.
        let scaled = ((value - interval.low + 1) * interval.total - 1) / (interval.high - interval.low + 1);
        t.set("scaled", scaled);
        let mut column = 0;
        while interval.model.get(TO, column) <= scaled {
            column += 1;
        }
        interval.narrow(column);
        decoded.append(&(interval.symbols[column] as char).to_string());
        if interval.symbols[column] == end {
            break;
        }
        loop {
            if interval.high < HALF {
                // the lower half: nothing to take away before doubling
            } else if interval.low >= HALF {
                interval.low -= HALF;
                interval.high -= HALF;
                value -= HALF;
            } else if interval.low >= QUARTER && interval.high < HALF + QUARTER {
                interval.low -= QUARTER;
                interval.high -= QUARTER;
                value -= QUARTER;
            } else {
                break;
            }
            interval.low *= 2;
            interval.high = 2 * interval.high + 1;
            value = 2 * value + next_bit(bits, &mut position);
            interval.show();
            interval.line.move_to(point, value, LINE);
        }
    }
    t.set("scaled", Json::Null);
    t.note(format!("{} marks the end of the message: the decoder stops", end as char));
    decoded.as_str().to_string()
}

pub fn run(input: &Json, t: &Tracer) {
    let symbols = input["symbols"].as_str(); // the last one marks the end of the message
    t.legend("done", "Encoded");
    t.legend("path", "Chosen symbol");
    let model = build_model(symbols, &input["counts"].as_i64_vec(), t);
    let message = t.text("message", input["message"].as_str());
    let mut bits = t.text("bits", "");
    let mut interval = Interval::new(symbols, &model, t);
    encode(&message, &mut interval, &mut bits, t);
    t.note(format!("{} symbols became {} bits", message.size(), bits.size()));
    interval.reset();
    let mut decoded = t.text("decoded", "");
    decode(&bits, &mut interval, &mut decoded, t);
}
