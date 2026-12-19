//! Gap buffer: the text of an editor in one array with a gap of free slots at the cursor. Typing
//! fills the gap, deleting widens it, and moving the cursor carries characters across it.

use algoviz::prelude::*;

/// A one-character label for a character code.
fn label(code: i64) -> String {
    (code as u8 as char).to_string()
}

/// Characters in slots[0..gap_start-1] come before the cursor, those in slots[gap_end..] after it.
///
/// The slots between are the gap, free for typing. Each slot holds one character, stored as its
/// character code and shown as the character.
struct GapBuffer {
    t: Tracer,
    slots: TracedBuckets,
    gap_start: usize, // the cursor: the first free slot
    gap_end: usize,   // one past the last free slot
}

impl GapBuffer {
    fn new(t: &Tracer, capacity: usize, text: &str) -> GapBuffer {
        let mut buffer =
            GapBuffer { t: t.clone(), slots: t.buckets("buffer", capacity), gap_start: text.len(), gap_end: capacity };
        for (i, &ch) in text.as_bytes().iter().enumerate() {
            buffer.slots.put_labelled(i, ch, &label(ch as i64));
        }
        for i in buffer.gap_start..buffer.gap_end {
            buffer.slots.mark(i, "frontier");
        }
        buffer.show();
        buffer
    }

    /// Type one character at the cursor: it fills the first slot of the gap.
    fn insert(&mut self, ch: u8) {
        if self.gap_start == self.gap_end {
            self.grow();
        }
        self.slots.put_labelled(self.gap_start, ch, &label(ch as i64));
        self.slots.mark(self.gap_start, "idle");
        self.gap_start += 1;
    }

    /// Delete the character before the cursor: its slot joins the gap. Nothing is moved.
    fn backspace(&mut self) {
        if self.gap_start == 0 {
            return;
        }
        self.gap_start -= 1;
        self.slots.remove(self.gap_start, 0);
        self.slots.mark(self.gap_start, "frontier");
    }

    /// Put the cursor before character `position`, carrying each character it passes across the gap.
    fn move_to(&mut self, position: usize) {
        while self.gap_start > position {
            // Left: the character before the gap moves to the far end of the gap.
            self.gap_start -= 1;
            self.gap_end -= 1;
            let code = self.slots.peek_key(self.gap_start, 0);
            self.slots.remove(self.gap_start, 0);
            self.slots.put_labelled(self.gap_end, code, &label(code));
            self.slots.mark(self.gap_end, "idle");
            self.slots.mark(self.gap_start, "frontier");
        }
        while self.gap_start < position {
            // Right: the character after the gap moves to its near end.
            let code = self.slots.peek_key(self.gap_end, 0);
            self.slots.remove(self.gap_end, 0);
            self.slots.put_labelled(self.gap_start, code, &label(code));
            self.slots.mark(self.gap_start, "idle");
            self.slots.mark(self.gap_end, "frontier");
            self.gap_start += 1;
            self.gap_end += 1;
        }
    }

    /// The number of characters in the text.
    fn length(&self) -> usize {
        self.slots.count() - (self.gap_end - self.gap_start)
    }

    /// The text, untraced.
    fn to_text(&self) -> String {
        let mut text = String::new();
        for i in (0..self.gap_start).chain(self.gap_end..self.slots.count()) {
            text.push(self.slots.peek_key(i, 0) as u8 as char);
        }
        text
    }

    /// Show the text with a bar at the cursor, and where the gap is.
    fn show(&self) {
        let text = self.to_text();
        let cursor = self.gap_start;
        self.t.set("text", format!("{}|{}", &text[..cursor], &text[cursor..]));
        let gap = if self.gap_start < self.gap_end {
            format!("{}..{}", self.gap_start, self.gap_end - 1)
        } else {
            "none".to_string()
        };
        self.t.set("gap", gap);
    }

    /// The gap is used up: move to an array twice the size, with the new gap at the cursor.
    fn grow(&mut self) {
        let mut capacity = self.slots.count();
        let before: Vec<i64> = (0..self.gap_start).map(|i| self.slots.peek_key(i, 0)).collect();
        let after: Vec<i64> = (self.gap_end..capacity).map(|i| self.slots.peek_key(i, 0)).collect();
        self.t.note(format!("The gap is used up: copy the text into {} slots", 2 * capacity));
        capacity *= 2;
        self.slots.resize(capacity);
        for (i, &code) in before.iter().enumerate() {
            self.slots.put_labelled(i, code, &label(code));
        }
        self.gap_end = capacity - after.len();
        for (i, &code) in after.iter().enumerate() {
            self.slots.put_labelled(self.gap_end + i, code, &label(code));
        }
        for i in self.gap_start..self.gap_end {
            self.slots.mark(i, "frontier");
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Gap");
    let mut buffer = GapBuffer::new(t, input["capacity"].as_usize(), input["text"].as_str());
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "insert" => {
                for &ch in operation[1].as_str().as_bytes() {
                    buffer.insert(ch);
                }
            }
            "backspace" => {
                let count = operation[1].as_i64();
                for _ in 0..count {
                    buffer.backspace();
                }
            }
            "move" => {
                let position = operation[1].as_usize().min(buffer.length());
                buffer.move_to(position);
            }
            _ => {}
        }
        buffer.show();
    }
}
