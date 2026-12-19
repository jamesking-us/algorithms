//! Parsing streamed tool arguments: the JSON object of a tool call arrives in fragments that cut it
//! anywhere, even inside a string escape or a number. An incremental parser reads one character at a time,
//! keeping a state and a stack of the containers still open, so that after every fragment it can say which
//! top-level fields are complete and usable, which is still arriving, and, if the stream stops or breaks,
//! exactly where.

use algoviz::prelude::*;

const STATUS: usize = 0; // the columns of the fields table
const CHARS: usize = 1;

#[derive(Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
enum State {
    Start,
    FirstKey,
    Key,
    Colon,
    Value,
    FirstItem,
    AfterValue,
    String,
    Escape,
    Unicode,
    Literal,
    Minus,
    Zero,
    Integer,
    Point,
    Fraction,
    Exponent,
    ExponentSign,
    ExponentDigits,
    End,
}

fn one_of(ch: u8, set: &str) -> bool {
    set.as_bytes().contains(&ch)
}

fn in_number(state: State) -> bool {
    state >= State::Minus && state <= State::ExponentDigits
}

/// The states in which a number may stop.
fn ended_number(state: State) -> bool {
    matches!(state, State::Zero | State::Integer | State::Fraction | State::ExponentDigits)
}

/// A JSON parser that can be fed one character at a time. Its whole memory is the state, the stack of
/// open containers and a few counters, so it can stop after any character and go on with the next.
struct StreamParser {
    stack: TracedSymbolStack, // "{" or "[" for every container still open, innermost on top
    fields: TracedGrid,
    names: Vec<String>,  // the top-level fields: the rows of the table
    values: Vec<String>, // each complete value's text, "" until then
    state: State,
    text: String,  // everything received so far
    error: String, // what was expected where the input went wrong
    is_key: bool,  // the string being read is a key, not a value
    key_start: usize,
    literal: String,      // the rest of true, false or null still to come
    hex_left: i64,        // hexadecimal digits of a unicode escape still to come
    key_row: usize,       // the row of the top-level key read last
    field: Option<usize>, // the row of the field whose value is arriving, none between values
    value_start: usize,
    number_start: usize,
}

impl StreamParser {
    fn new(stack: TracedSymbolStack, fields: TracedGrid, names: Vec<String>) -> StreamParser {
        let values = vec![String::new(); names.len()];
        StreamParser {
            stack,
            fields,
            names,
            values,
            state: State::Start,
            text: String::new(),
            error: String::new(),
            is_key: false,
            key_start: 0,
            literal: String::new(),
            hex_left: 0,
            key_row: 0,
            field: None,
            value_start: 0,
            number_start: 0,
        }
    }

    /// Consume one character. False if no JSON object can continue this way.
    fn feed(&mut self, ch: u8) -> bool {
        let pos = self.text.len();
        self.text.push(ch as char);
        if in_number(self.state) {
            if self.number(ch) {
                return true;
            }
            if !ended_number(self.state) {
                return self.fail("a digit");
            }
            self.end_value(pos); // the number ended before this character, which is still to be dealt with
        }
        let state = self.state;
        if state == State::String {
            if ch == b'"' {
                if self.is_key {
                    self.end_key(pos);
                } else {
                    self.end_value(pos + 1);
                }
            } else if ch == b'\\' {
                self.state = State::Escape;
            } else if ch < b' ' {
                return self.fail("no control character inside a string");
            }
            return true;
        }
        if state == State::Escape {
            if ch == b'u' {
                self.state = State::Unicode;
                self.hex_left = 4;
            } else if one_of(ch, "\"\\/bfnrt") {
                self.state = State::String;
            } else {
                return self.fail("one of \" \\ / b f n r t u after a backslash");
            }
            return true;
        }
        if state == State::Unicode {
            if !one_of(ch, "0123456789abcdefABCDEF") {
                return self.fail("a hexadecimal digit");
            }
            self.hex_left -= 1;
            if self.hex_left == 0 {
                self.state = State::String;
            }
            return true;
        }
        if state == State::Literal {
            let first = self.literal.as_bytes()[0];
            if ch != first {
                let expected = format!("\"{}\"", first as char);
                return self.fail(&expected);
            }
            self.literal.remove(0);
            if self.literal.is_empty() {
                self.end_value(pos + 1);
            }
            return true;
        }
        if one_of(ch, " \t\n\r") {
            return true; // between tokens, white space means nothing
        }
        match state {
            State::Start => {
                if ch != b'{' {
                    return self.fail("{ to open the arguments");
                }
                self.stack.push("{");
                self.state = State::FirstKey;
            }
            State::FirstKey | State::Key => {
                if ch == b'"' {
                    self.is_key = true;
                    self.key_start = pos + 1;
                    self.state = State::String;
                } else if ch == b'}' && state == State::FirstKey {
                    self.close(pos);
                } else {
                    let expected =
                        format!("a key in double quotes{}", if state == State::FirstKey { " or }" } else { "" });
                    return self.fail(&expected);
                }
            }
            State::Colon => {
                if ch != b':' {
                    return self.fail(":");
                }
                self.state = State::Value;
            }
            State::Value | State::FirstItem => {
                if ch == b']' && state == State::FirstItem {
                    self.close(pos);
                } else {
                    return self.begin_value(ch, pos);
                }
            }
            State::AfterValue => {
                let in_object = self.stack.top() == "{";
                if ch == b',' {
                    self.state = if in_object { State::Key } else { State::Value };
                } else if (ch == b'}' && in_object) || (ch == b']' && !in_object) {
                    self.close(pos);
                } else {
                    return self.fail(if in_object { ", or }" } else { ", or ]" });
                }
            }
            _ => {
                // State::End
                return self.fail("nothing after the closing }");
            }
        }
        true
    }

    fn begin_value(&mut self, ch: u8, pos: usize) -> bool {
        if self.stack.size() == 1 {
            // directly inside the arguments object: a field's value starts here
            let field = self.key_row;
            self.field = Some(field);
            self.value_start = pos;
            self.values[field] = String::new();
            self.fields.set_text(field, STATUS, "part");
            self.fields.mark(field, STATUS, "active");
        }
        if ch == b'"' {
            self.is_key = false;
            self.state = State::String;
        } else if ch == b'{' {
            self.stack.push("{");
            self.state = State::FirstKey;
        } else if ch == b'[' {
            self.stack.push("[");
            self.state = State::FirstItem;
        } else if ch == b'-' || ch.is_ascii_digit() {
            self.number_start = pos;
            self.state = if ch == b'-' {
                State::Minus
            } else if ch == b'0' {
                State::Zero
            } else {
                State::Integer
            };
        } else if ch == b't' {
            self.state = State::Literal;
            self.literal = "rue".to_string();
        } else if ch == b'f' {
            self.state = State::Literal;
            self.literal = "alse".to_string();
        } else if ch == b'n' {
            self.state = State::Literal;
            self.literal = "ull".to_string();
        } else {
            return self.fail("a value");
        }
        true
    }

    /// Take the next character of a number if it can be one. A number is an optional minus, then 0 or
    /// digits that do not start with 0, then optionally a point and digits, then optionally an exponent.
    fn number(&mut self, ch: u8) -> bool {
        let state = self.state;
        let digit = ch.is_ascii_digit();
        if state == State::Minus {
            if !digit {
                return false;
            }
            self.state = if ch == b'0' { State::Zero } else { State::Integer };
        } else if state == State::Zero || state == State::Integer || state == State::Fraction {
            if digit && state != State::Zero {
                return true;
            }
            if ch == b'.' && state != State::Fraction {
                self.state = State::Point;
            } else if ch == b'e' || ch == b'E' {
                self.state = State::Exponent;
            } else {
                return false;
            }
        } else if state == State::Point {
            if !digit {
                return false;
            }
            self.state = State::Fraction;
        } else if state == State::Exponent && (ch == b'+' || ch == b'-') {
            self.state = State::ExponentSign;
        } else {
            // after the e, after its sign, or among the exponent's digits
            if !digit {
                return false;
            }
            self.state = State::ExponentDigits;
        }
        true
    }

    fn end_key(&mut self, pos: usize) {
        self.state = State::Colon;
        if self.stack.size() != 1 {
            return;
        }
        let name = self.text[self.key_start..pos].to_string();
        let mut found = None;
        for (row, known) in self.names.iter().enumerate() {
            if *known == name {
                found = Some(row);
            }
        }
        self.key_row = match found {
            Some(row) => row,
            None => {
                // a field nobody announced
                let row = self.fields.add_labelled_row(&name);
                self.names.push(name);
                self.values.push(String::new());
                row
            }
        };
    }

    /// A value is complete; `end` is the position just after its last character.
    fn end_value(&mut self, end: usize) {
        self.state = State::AfterValue;
        if self.stack.size() == 1 {
            let field = self.field.expect("a value outside a field");
            self.values[field] = self.text[self.value_start..end].to_string();
            self.fields.set_text(field, STATUS, "done");
            self.fields.mark(field, STATUS, "done");
            self.fields.set(field, CHARS, end - self.value_start);
            self.field = None;
        }
    }

    fn close(&mut self, pos: usize) {
        self.stack.pop();
        if self.stack.is_empty() {
            self.state = State::End;
        } else {
            self.end_value(pos + 1);
        }
    }

    fn fail(&mut self, expected: &str) -> bool {
        self.error = expected.to_string();
        false
    }
}

#[allow(dead_code)]
struct Parsed {
    outcome: &'static str, // "complete", "cut off" or "malformed"
    names: Vec<String>,
    values: Vec<String>, // "" for a field that is not complete
    bad: Option<usize>,  // the position of the character that was rejected, if one was
}

/// Feed the fragments to a parser and report how it ended.
fn parse_stream(fragments: &[String], names: &[String], t: &Tracer) -> Parsed {
    let mut width = 1;
    for fragment in fragments {
        width = width.max(fragment.len());
    }
    let columns: Vec<String> = (0..width).map(|c| (c + 1).to_string()).collect();
    let mut stream = t.table("stream", NO_LABELS, &columns);
    let stack = t.symbol_stack("open containers");
    let mut fields = t.table("fields", names, &["status", "chars"]);
    for row in 0..names.len() {
        fields.set_text(row, STATUS, "-");
    }
    let mut parser = StreamParser::new(stack, fields, names.to_vec());
    let mut warned = false;
    for (k, fragment) in fragments.iter().enumerate() {
        let row = stream.add_labelled_row(&format!("fragment {}", k + 1));
        for (c, &ch) in fragment.as_bytes().iter().enumerate() {
            stream.set_text(row, c, &(ch as char).to_string());
        }
        for (c, &ch) in fragment.as_bytes().iter().enumerate() {
            if !parser.feed(ch) {
                stream.mark(row, c, "rejected");
                let bad = parser.text.len() - 1;
                if let Some(field) = parser.field {
                    parser.fields.set_text(field, STATUS, "bad");
                    parser.fields.mark(field, STATUS, "rejected");
                }
                t.note(format!(
                    "Malformed at character {}: \"{}\" where the parser expected {}. The call is rejected",
                    bad + 1,
                    ch as char,
                    parser.error
                ));
                return Parsed {
                    outcome: "malformed",
                    names: parser.names.clone(),
                    values: parser.values.clone(),
                    bad: Some(bad),
                };
            }
            stream.mark(row, c, "visited");
        }
        let complete = parser.values.iter().filter(|value| !value.is_empty()).count();
        t.set("complete fields", complete);
        if let Some(field) = parser.field {
            let chars = parser.text.len() - parser.value_start;
            parser.fields.set(field, CHARS, chars);
        }
        if ended_number(parser.state) && k + 1 < fragments.len() && !warned {
            warned = true;
            t.note(format!(
                "The fragment ends with the number {}, but more digits may follow: a number is complete only when \
                 the character after it arrives",
                &parser.text[parser.number_start..]
            ));
        }
    }
    if parser.state == State::End {
        t.note("The closing } arrived: every field is complete and the call can run");
        return Parsed { outcome: "complete", names: parser.names.clone(), values: parser.values.clone(), bad: None };
    }
    if let Some(field) = parser.field {
        parser.fields.set_text(field, STATUS, "cut");
        parser.fields.mark(field, STATUS, "rejected");
    }
    let mut usable = String::new();
    for (row, name) in parser.names.iter().enumerate() {
        if parser.values[row].is_empty() {
            continue;
        }
        if !usable.is_empty() {
            usable += ", ";
        }
        usable += name;
    }
    let cut = match parser.field {
        Some(field) => format!("\"{}\" was cut short and must be discarded", parser.names[field]),
        None => "it ends between fields".to_string(),
    };
    let open = parser.stack.size();
    t.note(format!(
        "The stream stopped with {open}{} open: {cut}. Complete: {}",
        if open == 1 { " container" } else { " containers" },
        if usable.is_empty() { "nothing" } else { usable.as_str() }
    ));
    Parsed { outcome: "cut off", names: parser.names.clone(), values: parser.values.clone(), bad: None }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Read");
    t.legend("active", "Arriving");
    t.legend("done", "Complete");
    t.legend("rejected", "Rejected");
    parse_stream(&input["fragments"].as_string_vec(), &input["fields"].as_string_vec(), t);
}
