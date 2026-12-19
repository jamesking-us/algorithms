//! A fixed-length array of integers.

use std::panic::Location;

use crate::num::index;
use crate::tracer::{Where, fields};
use crate::{Int, Json, Tracer};

pub struct TracedArray {
    t: Tracer,
    id: String,
    a: Vec<i64>,
}

impl TracedArray {
    pub(crate) fn new(
        t: &Tracer,
        id: &str,
        values: Vec<i64>,
        layout: Option<&str>,
        labels: Option<Vec<String>>,
        at: Where,
    ) -> TracedArray {
        let mut fields = fields!["id" => id, "values" => values.as_slice()];
        if let Some(labels) = labels {
            if labels.len() != values.len() {
                panic!("an array needs exactly one label per element");
            }
            fields.push(("labels", Json::from(labels)));
        } else if let Some(layout) = layout {
            fields.push(("layout", Json::from(layout)));
        }
        t.emit("array.new", fields, at);
        TracedArray {
            t: t.clone(),
            id: id.to_string(),
            a: values,
        }
    }

    pub fn size(&self) -> usize {
        self.a.len()
    }

    /// Element i, recorded as a read.
    #[track_caller]
    pub fn get(&self, i: impl Int) -> i64 {
        self.t.emit(
            "array.get",
            fields!["id" => &self.id, "i" => i.to_i64()],
            Location::caller(),
        );
        self.a[index(i)]
    }

    #[track_caller]
    pub fn set(&mut self, i: impl Int, value: impl Int) {
        self.a[index(i)] = value.to_i64();
        self.t.emit(
            "array.set",
            fields!["id" => &self.id, "i" => i.to_i64(), "value" => value.to_i64()],
            Location::caller(),
        );
    }

    /// Is a[i] < a[j]? Recorded as a comparison.
    #[track_caller]
    pub fn less(&self, i: impl Int, j: impl Int) -> bool {
        self.t.emit(
            "array.compare",
            fields!["id" => &self.id, "i" => i.to_i64(), "j" => j.to_i64()],
            Location::caller(),
        );
        self.a[index(i)] < self.a[index(j)]
    }

    #[track_caller]
    pub fn swap(&mut self, i: impl Int, j: impl Int) {
        self.a.swap(index(i), index(j));
        self.t.emit(
            "array.swap",
            fields!["id" => &self.id, "i" => i.to_i64(), "j" => j.to_i64()],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn mark(&self, i: impl Int, state: &str) {
        self.t.emit(
            "array.mark",
            fields!["id" => &self.id, "i" => i.to_i64(), "state" => state],
            Location::caller(),
        );
    }

    /// Highlight the inclusive range lo..hi. lo > hi removes it.
    #[track_caller]
    pub fn range(&self, name: &str, lo: impl Int, hi: impl Int) {
        self.t.emit(
            "array.range",
            fields!["id" => &self.id, "name" => name, "lo" => lo.to_i64(), "hi" => hi.to_i64()],
            Location::caller(),
        );
    }

    /// Show a named index pointer. -1 removes it.
    #[track_caller]
    pub fn pointer(&self, name: &str, i: impl Int) {
        self.t.emit(
            "array.pointer",
            fields!["id" => &self.id, "name" => name, "i" => i.to_i64()],
            Location::caller(),
        );
    }

    /// Say how much of the array is in use: slots from `size` on are empty, and slots from
    /// `capacity` on do not exist.
    #[track_caller]
    pub fn extent(&self, size: impl Int, capacity: impl Int) {
        self.t.emit(
            "array.extent",
            fields!["id" => &self.id, "size" => size.to_i64(), "capacity" => capacity.to_i64()],
            Location::caller(),
        );
    }

    /// Element i, untraced.
    pub fn peek(&self, i: impl Int) -> i64 {
        self.a[index(i)]
    }

    /// The current contents, untraced.
    pub fn values(&self) -> &[i64] {
        &self.a
    }

    /// A copy of the current contents, untraced.
    pub fn to_vec(&self) -> Vec<i64> {
        self.a.clone()
    }
}
