//! The storage of a hash table: numbered buckets, each a list of (key, value) entries.

use std::panic::Location;

use crate::num::index;
use crate::tracer::{Where, fields};
use crate::{Int, Json, Tracer};

#[derive(Clone, Copy)]
struct Entry {
    key: i64,
    value: i64,
}

pub struct TracedBuckets {
    t: Tracer,
    id: String,
    b: Vec<Vec<Entry>>,
}

impl TracedBuckets {
    pub(crate) fn new(t: &Tracer, id: &str, count: usize, labels: Option<Json>, at: Where) -> TracedBuckets {
        let mut fields = fields!["id" => id, "count" => count];
        if let Some(labels) = labels {
            fields.push(("labels", labels));
        }
        t.emit("buckets.new", fields, at);
        TracedBuckets {
            t: t.clone(),
            id: id.to_string(),
            b: vec![Vec::new(); count],
        }
    }

    /// The number of buckets.
    pub fn count(&self) -> usize {
        self.b.len()
    }

    /// The number of entries in a bucket.
    pub fn size(&self, bucket: impl Int) -> usize {
        self.b[index(bucket)].len()
    }

    /// Record that the bucket is being examined.
    #[track_caller]
    pub fn probe(&self, bucket: impl Int) {
        self.t.emit(
            "buckets.probe",
            fields!["id" => &self.id, "bucket" => bucket.to_i64()],
            Location::caller(),
        );
    }

    /// The key of entry i in the bucket, recorded as a read.
    #[track_caller]
    pub fn key(&self, bucket: impl Int, i: impl Int) -> i64 {
        self.t.emit(
            "buckets.read",
            fields!["id" => &self.id, "bucket" => bucket.to_i64(), "i" => i.to_i64()],
            Location::caller(),
        );
        self.b[index(bucket)][index(i)].key
    }

    /// The key of entry i in the bucket, untraced.
    pub fn peek_key(&self, bucket: impl Int, i: impl Int) -> i64 {
        self.b[index(bucket)][index(i)].key
    }

    /// The value of entry i in the bucket, untraced.
    pub fn value(&self, bucket: impl Int, i: impl Int) -> i64 {
        self.b[index(bucket)][index(i)].value
    }

    /// Add an entry with only a key at the end of the bucket.
    #[track_caller]
    pub fn put(&mut self, bucket: impl Int, key: impl Int) {
        self.add(
            index(bucket),
            key.to_i64(),
            0,
            Json::Null,
            Json::Null,
            Location::caller(),
        );
    }

    /// Add a (key, value) entry at the end of the bucket.
    #[track_caller]
    pub fn put_value(&mut self, bucket: impl Int, key: impl Int, value: impl Int) {
        let value = value.to_i64();
        self.add(
            index(bucket),
            key.to_i64(),
            value,
            Json::from(value),
            Json::Null,
            Location::caller(),
        );
    }

    /// Add an entry that shows `label` in place of its key.
    #[track_caller]
    pub fn put_labelled(&mut self, bucket: impl Int, key: impl Int, label: &str) {
        self.add(
            index(bucket),
            key.to_i64(),
            0,
            Json::Null,
            Json::from(label),
            Location::caller(),
        );
    }

    /// Add a (key, value) entry that shows `label` in place of its key.
    #[track_caller]
    pub fn put_value_labelled(&mut self, bucket: impl Int, key: impl Int, value: impl Int, label: &str) {
        let value = value.to_i64();
        self.add(
            index(bucket),
            key.to_i64(),
            value,
            Json::from(value),
            Json::from(label),
            Location::caller(),
        );
    }

    fn add(&mut self, bucket: usize, key: i64, value: i64, shown: Json, label: Json, at: Where) {
        self.b[bucket].push(Entry { key, value });
        self.t.emit(
            "buckets.put",
            fields!["id" => &self.id, "bucket" => bucket, "key" => key, "value" => shown, "label" => label],
            at,
        );
    }

    #[track_caller]
    pub fn set_value(&mut self, bucket: impl Int, i: impl Int, value: impl Int) {
        self.b[index(bucket)][index(i)].value = value.to_i64();
        self.t.emit(
            "buckets.value",
            fields!["id" => &self.id, "bucket" => bucket.to_i64(), "i" => i.to_i64(), "value" => value.to_i64()],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn remove(&mut self, bucket: impl Int, i: impl Int) {
        self.b[index(bucket)].remove(index(i));
        self.t.emit(
            "buckets.remove",
            fields!["id" => &self.id, "bucket" => bucket.to_i64(), "i" => i.to_i64()],
            Location::caller(),
        );
    }

    /// A persistent mark on the bucket (`rejected` for a tombstone).
    #[track_caller]
    pub fn mark(&self, bucket: impl Int, state: &str) {
        self.t.emit(
            "buckets.mark",
            fields!["id" => &self.id, "bucket" => bucket.to_i64(), "state" => state],
            Location::caller(),
        );
    }

    /// Replace the table with `count` empty buckets. Save the entries first.
    #[track_caller]
    pub fn resize(&mut self, count: impl Int) {
        self.b = vec![Vec::new(); index(count)];
        self.t.emit(
            "buckets.resize",
            fields!["id" => &self.id, "count" => count.to_i64()],
            Location::caller(),
        );
    }
}
