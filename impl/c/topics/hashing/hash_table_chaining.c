// A hash table with separate chaining: each bucket holds a list of the keys that hash to it.
#include "algoviz/topic.h"

static const double max_load = 1.0;  // grow when there are more keys than buckets

// A set of non-negative integers.
typedef struct {
  AvTracer *t;
  AvBuckets *table;
  int count;
} ChainedHashSet;

// The hash function: which bucket a key belongs in.
static int bucket_of(const ChainedHashSet *set, int key) { return key % av_buckets_count(set->table); }

// Where the key is in the bucket's chain, or -1. Compares one entry at a time.
static int position(ChainedHashSet *set, int bucket, int key) {
  for (int i = 0; i < av_buckets_size(set->table, bucket); i++) {
    if (av_buckets_key(set->table, bucket, i) == key) {
      return i;
    }
  }
  return -1;
}

// Hash the key and go to its bucket.
static int find_bucket(ChainedHashSet *set, int key) {
  int bucket = bucket_of(set, key);
  av_set(set->t, "hash", av_str(av_format("%d mod %d = %d", key, av_buckets_count(set->table), bucket)));
  av_buckets_probe(set->table, bucket);
  return bucket;
}

// Every key, bucket by bucket, untraced.
static AvInts to_vector(const ChainedHashSet *set) {
  AvInts keys = {0};
  for (int bucket = 0; bucket < av_buckets_count(set->table); bucket++) {
    for (int i = 0; i < av_buckets_size(set->table, bucket); i++) {
      av_push(&keys, av_buckets_peek_key(set->table, bucket, i));
    }
  }
  return keys;
}

// Double the number of buckets and put every key in its new bucket.
static void grow(ChainedHashSet *set) {
  AvInts keys = to_vector(set);
  av_note(set->t, "Too full: double the buckets and rehash every key");
  av_buckets_resize(set->table, 2 * av_buckets_count(set->table));
  for (int k = 0; k < keys.len; k++) {
    av_buckets_put(set->table, bucket_of(set, keys.items[k]), keys.items[k]);
  }
}

static bool contains(ChainedHashSet *set, int key) {
  int bucket = find_bucket(set, key);
  return position(set, bucket, key) != -1;
}

// Add a key. Returns false if it was already there.
static bool add(ChainedHashSet *set, int key) {
  int bucket = find_bucket(set, key);
  if (position(set, bucket, key) != -1) {
    return false;
  }
  av_buckets_put(set->table, bucket, key);
  set->count++;
  if (set->count > max_load * av_buckets_count(set->table)) {
    grow(set);
  }
  return true;
}

// Remove a key. Returns false if it was not there.
static bool remove_key(ChainedHashSet *set, int key) {
  int bucket = find_bucket(set, key);
  int i = position(set, bucket, key);
  if (i == -1) {
    return false;
  }
  av_buckets_remove(set->table, bucket, i);
  set->count--;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  ChainedHashSet keys = {t, av_buckets(t, "table", (int)av_get_int(input, "buckets")), 0};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int key = (int)av_at_int(operation, 1);
    if (strcmp(name, "add") == 0) {
      add(&keys, key);
    } else if (strcmp(name, "contains") == 0) {
      contains(&keys, key);
    } else if (strcmp(name, "remove") == 0) {
      remove_key(&keys, key);
    }
  }
}

ALGOVIZ_TOPIC("hashing/hash-table-chaining", run);
