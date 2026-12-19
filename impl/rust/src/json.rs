//! A small JSON value, reader and writer: enough for topic inputs and trace events.
//!
//! Objects keep their keys in insertion order, so events are written with their fields in the
//! order the tracer gives them. Integers and reals are kept apart: an input's `3` reads back as
//! `Json::Int(3)` and `3.0` or `1e2` as `Json::Real`; `as_i64` and `as_f64` accept either.

use std::fmt::{self, Write as _};
use std::ops::Index;

#[derive(Clone, Debug, PartialEq, Default)]
pub enum Json {
    #[default]
    Null,
    Bool(bool),
    Int(i64),
    Real(f64),
    Str(String),
    Array(Vec<Json>),
    Object(Vec<(String, Json)>),
}

static NULL: Json = Json::Null;

impl Json {
    /// Parse a whole JSON text.
    pub fn parse(text: &str) -> Result<Json, String> {
        let mut parser = Parser {
            text: text.as_bytes(),
            pos: 0,
        };
        let value = parser.value()?;
        parser.skip_space();
        if parser.pos != parser.text.len() {
            return Err(parser.error("unexpected trailing text"));
        }
        Ok(value)
    }

    /// An object from (key, value) pairs, in this order.
    pub fn object<K: Into<String>>(fields: Vec<(K, Json)>) -> Json {
        Json::Object(fields.into_iter().map(|(k, v)| (k.into(), v)).collect())
    }

    pub fn is_null(&self) -> bool {
        matches!(self, Json::Null)
    }

    pub fn is_number(&self) -> bool {
        matches!(self, Json::Int(_) | Json::Real(_))
    }

    #[track_caller]
    pub fn as_bool(&self) -> bool {
        match self {
            Json::Bool(b) => *b,
            other => other.mismatch("a boolean"),
        }
    }

    /// An integer. A real is truncated toward zero, as `int(x)` does in Python.
    #[track_caller]
    pub fn as_i64(&self) -> i64 {
        match self {
            Json::Int(i) => *i,
            Json::Real(d) => *d as i64,
            other => other.mismatch("an integer"),
        }
    }

    /// A non-negative integer, for sizes, counts and indices.
    #[track_caller]
    pub fn as_usize(&self) -> usize {
        let value = self.as_i64();
        if value < 0 {
            panic!("JSON value {value} is negative where a size or index was expected");
        }
        value as usize
    }

    /// An integer as the unsigned 64 bits of a Prng seed.
    #[track_caller]
    pub fn as_u64(&self) -> u64 {
        self.as_i64() as u64
    }

    #[track_caller]
    pub fn as_f64(&self) -> f64 {
        match self {
            Json::Int(i) => *i as f64,
            Json::Real(d) => *d,
            other => other.mismatch("a number"),
        }
    }

    #[track_caller]
    pub fn as_str(&self) -> &str {
        match self {
            Json::Str(s) => s,
            other => other.mismatch("a string"),
        }
    }

    #[track_caller]
    pub fn as_array(&self) -> &[Json] {
        match self {
            Json::Array(items) => items,
            other => other.mismatch("an array"),
        }
    }

    #[track_caller]
    pub fn as_object(&self) -> &[(String, Json)] {
        match self {
            Json::Object(fields) => fields,
            other => other.mismatch("an object"),
        }
    }

    /// The elements of an array of integers.
    #[track_caller]
    pub fn as_i64_vec(&self) -> Vec<i64> {
        self.as_array().iter().map(Json::as_i64).collect()
    }

    /// The elements of an array of numbers.
    #[track_caller]
    pub fn as_f64_vec(&self) -> Vec<f64> {
        self.as_array().iter().map(Json::as_f64).collect()
    }

    /// The elements of an array of strings.
    #[track_caller]
    pub fn as_string_vec(&self) -> Vec<String> {
        self.as_array().iter().map(|item| item.as_str().to_string()).collect()
    }

    /// The number of elements of an array or members of an object.
    #[track_caller]
    pub fn len(&self) -> usize {
        match self {
            Json::Array(items) => items.len(),
            Json::Object(fields) => fields.len(),
            other => other.mismatch("an array or an object"),
        }
    }

    #[track_caller]
    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    /// A member of an object, or `None` if the key is absent.
    #[track_caller]
    pub fn get(&self, key: &str) -> Option<&Json> {
        self.as_object().iter().find(|(k, _)| k == key).map(|(_, v)| v)
    }

    /// Whether an object has the key with a value other than null.
    #[track_caller]
    pub fn contains(&self, key: &str) -> bool {
        !self[key].is_null()
    }

    /// The JSON text of the value, on one line.
    pub fn dump(&self) -> String {
        let mut out = String::new();
        self.write(&mut out);
        out
    }

    /// Append the JSON text of the value to `out`.
    pub fn write(&self, out: &mut String) {
        match self {
            Json::Null => out.push_str("null"),
            Json::Bool(b) => out.push_str(if *b { "true" } else { "false" }),
            Json::Int(i) => {
                let _ = write!(out, "{i}");
            }
            Json::Real(d) => write_real(out, *d),
            Json::Str(s) => write_string(out, s),
            Json::Array(items) => {
                out.push('[');
                for (k, item) in items.iter().enumerate() {
                    if k > 0 {
                        out.push(',');
                    }
                    item.write(out);
                }
                out.push(']');
            }
            Json::Object(fields) => {
                out.push('{');
                for (k, (key, value)) in fields.iter().enumerate() {
                    if k > 0 {
                        out.push(',');
                    }
                    write_string(out, key);
                    out.push(':');
                    value.write(out);
                }
                out.push('}');
            }
        }
    }

    #[track_caller]
    fn mismatch(&self, wanted: &str) -> ! {
        let mut shown = self.dump();
        if shown.len() > 60 {
            let mut cut = 57;
            while !shown.is_char_boundary(cut) {
                cut -= 1;
            }
            shown.truncate(cut);
            shown.push_str("...");
        }
        panic!("JSON value {shown} is not {wanted}")
    }
}

/// The shortest text that reads back as the same double: `0.1`, `2.5`, `3.0`, `1e-7`, `1e16`.
/// Integral values keep a `.0`, as in Python. NaN and infinity are not JSON, and a trace must not
/// contain them.
pub(crate) fn write_real(out: &mut String, d: f64) {
    if !d.is_finite() {
        panic!("a trace can only hold finite numbers, not {d}");
    }
    // Debug, unlike Display, switches to exponent notation for very large and very small
    // magnitudes, so 1e300 is five characters rather than three hundred.
    let _ = write!(out, "{d:?}");
}

/// A string with `"`, `\` and control characters escaped. Other characters, including non-ASCII
/// ones such as `→` or `∞`, are written as they are, in UTF-8.
pub(crate) fn write_string(out: &mut String, s: &str) {
    out.push('"');
    for c in s.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            c if (c as u32) < 0x20 => {
                let _ = write!(out, "\\u{:04x}", c as u32);
            }
            c => out.push(c),
        }
    }
    out.push('"');
}

impl fmt::Display for Json {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.dump())
    }
}

/// `value["key"]`: the member of an object, or null if it is absent.
impl Index<&str> for Json {
    type Output = Json;
    #[track_caller]
    fn index(&self, key: &str) -> &Json {
        self.get(key).unwrap_or(&NULL)
    }
}

/// `value[i]`: element `i` of an array.
impl Index<usize> for Json {
    type Output = Json;
    #[track_caller]
    fn index(&self, i: usize) -> &Json {
        let items = self.as_array();
        match items.get(i) {
            Some(item) => item,
            None => panic!("JSON array of {} elements has no element {i}", items.len()),
        }
    }
}

// -- conversions, so that values can be passed to `Tracer::set` and friends directly ----------

impl From<bool> for Json {
    fn from(b: bool) -> Json {
        Json::Bool(b)
    }
}

macro_rules! from_integer {
    ($($t:ty),*) => {$(
        impl From<$t> for Json {
            fn from(i: $t) -> Json {
                Json::Int(i as i64)
            }
        }
    )*};
}
from_integer!(i8, i16, i32, i64, isize, u8, u16, u32, u64, usize);

impl From<f64> for Json {
    fn from(d: f64) -> Json {
        Json::Real(d)
    }
}

impl From<f32> for Json {
    fn from(d: f32) -> Json {
        Json::Real(d as f64)
    }
}

impl From<&str> for Json {
    fn from(s: &str) -> Json {
        Json::Str(s.to_string())
    }
}

impl From<String> for Json {
    fn from(s: String) -> Json {
        Json::Str(s)
    }
}

impl From<&String> for Json {
    fn from(s: &String) -> Json {
        Json::Str(s.clone())
    }
}

impl From<char> for Json {
    fn from(c: char) -> Json {
        Json::Str(c.to_string())
    }
}

impl From<&Json> for Json {
    fn from(value: &Json) -> Json {
        value.clone()
    }
}

/// `None` is null.
impl<T: Into<Json>> From<Option<T>> for Json {
    fn from(value: Option<T>) -> Json {
        value.map_or(Json::Null, Into::into)
    }
}

impl<T: Into<Json>> From<Vec<T>> for Json {
    fn from(items: Vec<T>) -> Json {
        Json::Array(items.into_iter().map(Into::into).collect())
    }
}

impl<T: Into<Json> + Clone> From<&[T]> for Json {
    fn from(items: &[T]) -> Json {
        Json::Array(items.iter().cloned().map(Into::into).collect())
    }
}

impl<T: Into<Json> + Clone> From<&Vec<T>> for Json {
    fn from(items: &Vec<T>) -> Json {
        Json::from(items.as_slice())
    }
}

impl<T: Into<Json>, const N: usize> From<[T; N]> for Json {
    fn from(items: [T; N]) -> Json {
        Json::Array(items.into_iter().map(Into::into).collect())
    }
}

// -- the reader --------------------------------------------------------------------------------

struct Parser<'a> {
    text: &'a [u8],
    pos: usize,
}

impl Parser<'_> {
    fn error(&self, why: &str) -> String {
        format!("JSON parse error at offset {}: {why}", self.pos)
    }

    fn skip_space(&mut self) {
        while self.pos < self.text.len() && matches!(self.text[self.pos], b' ' | b'\n' | b'\t' | b'\r') {
            self.pos += 1;
        }
    }

    fn peek(&mut self) -> Result<u8, String> {
        self.skip_space();
        self.text
            .get(self.pos)
            .copied()
            .ok_or_else(|| self.error("unexpected end"))
    }

    fn take(&mut self, c: u8) -> Result<bool, String> {
        if self.peek()? == c {
            self.pos += 1;
            Ok(true)
        } else {
            Ok(false)
        }
    }

    fn word(&mut self, word: &str, value: Json) -> Result<Json, String> {
        if self.text[self.pos..].starts_with(word.as_bytes()) {
            self.pos += word.len();
            Ok(value)
        } else {
            Err(self.error("unexpected token"))
        }
    }

    fn value(&mut self) -> Result<Json, String> {
        match self.peek()? {
            b'{' => self.object(),
            b'[' => self.array(),
            b'"' => Ok(Json::Str(self.string()?)),
            b't' => self.word("true", Json::Bool(true)),
            b'f' => self.word("false", Json::Bool(false)),
            b'n' => self.word("null", Json::Null),
            _ => self.number(),
        }
    }

    fn object(&mut self) -> Result<Json, String> {
        let mut fields = Vec::new();
        self.pos += 1;
        if self.take(b'}')? {
            return Ok(Json::Object(fields));
        }
        loop {
            if self.peek()? != b'"' {
                return Err(self.error("expected a key"));
            }
            let key = self.string()?;
            if !self.take(b':')? {
                return Err(self.error("expected ':'"));
            }
            let value = self.value()?;
            fields.push((key, value));
            if !self.take(b',')? {
                break;
            }
        }
        if !self.take(b'}')? {
            return Err(self.error("expected '}'"));
        }
        Ok(Json::Object(fields))
    }

    fn array(&mut self) -> Result<Json, String> {
        let mut items = Vec::new();
        self.pos += 1;
        if self.take(b']')? {
            return Ok(Json::Array(items));
        }
        loop {
            items.push(self.value()?);
            if !self.take(b',')? {
                break;
            }
        }
        if !self.take(b']')? {
            return Err(self.error("expected ']'"));
        }
        Ok(Json::Array(items))
    }

    fn hex4(&mut self) -> Result<u32, String> {
        let digits = self
            .text
            .get(self.pos..self.pos + 4)
            .ok_or_else(|| self.error("bad \\u escape"))?;
        let digits = std::str::from_utf8(digits).map_err(|_| self.error("bad \\u escape"))?;
        let code = u32::from_str_radix(digits, 16).map_err(|_| self.error("bad \\u escape"))?;
        self.pos += 4;
        Ok(code)
    }

    fn string(&mut self) -> Result<String, String> {
        let mut out: Vec<u8> = Vec::new();
        self.pos += 1;
        loop {
            let c = *self
                .text
                .get(self.pos)
                .ok_or_else(|| self.error("unterminated string"))?;
            self.pos += 1;
            if c == b'"' {
                break;
            }
            if c != b'\\' {
                out.push(c);
                continue;
            }
            let e = *self
                .text
                .get(self.pos)
                .ok_or_else(|| self.error("unterminated escape"))?;
            self.pos += 1;
            match e {
                b'n' => out.push(b'\n'),
                b't' => out.push(b'\t'),
                b'r' => out.push(b'\r'),
                b'b' => out.push(0x08),
                b'f' => out.push(0x0c),
                b'u' => {
                    let mut code = self.hex4()?;
                    if (0xD800..0xDC00).contains(&code) && self.text[self.pos..].starts_with(b"\\u") {
                        // A surrogate pair: two escapes for one character beyond the first 65536.
                        self.pos += 2;
                        let low = self.hex4()?;
                        code = 0x10000 + ((code - 0xD800) << 10) + (low.wrapping_sub(0xDC00) & 0x3FF);
                    }
                    let c = char::from_u32(code).unwrap_or('\u{FFFD}');
                    let mut buf = [0u8; 4];
                    out.extend_from_slice(c.encode_utf8(&mut buf).as_bytes());
                }
                other => out.push(other), // \" \\ \/
            }
        }
        String::from_utf8(out).map_err(|_| self.error("a string is not UTF-8"))
    }

    fn number(&mut self) -> Result<Json, String> {
        let start = self.pos;
        let mut integral = true;
        while let Some(&c) = self.text.get(self.pos) {
            match c {
                b'.' | b'e' | b'E' => integral = false,
                b'-' | b'+' | b'0'..=b'9' => {}
                _ => break,
            }
            self.pos += 1;
        }
        if start == self.pos {
            return Err(self.error("unexpected character"));
        }
        let text = std::str::from_utf8(&self.text[start..self.pos]).map_err(|_| self.error("bad number"))?;
        if integral && let Ok(i) = text.parse::<i64>() {
            return Ok(Json::Int(i));
        }
        // Rust's parser rounds correctly, as every other language's does.
        text.parse::<f64>()
            .map(Json::Real)
            .map_err(|_| self.error("bad number"))
    }
}
