// A hash table with open addressing: every key lives in the bucket array itself, and a
// collision is resolved by trying the next bucket (linear probing).
#include "algoviz/topic.h"

static const double max_load = 0.5;  // grow when more than half the buckets hold a key or a tombstone

// A set of non-negative integers.
typedef struct {
  AvTracer *t;
  AvBuckets *table;
  bool *tombstone;  // buckets a key was removed from
  int count;        // keys
  int used;         // keys and tombstones
} LinearProbingHashSet;

// The bucket holding the key (or -1), and the bucket a new key should go in.
typedef struct {
  int found;
  int free;
} Search;

// The hash function: the bucket a key is tried in first, its home.
static int bucket_of(const LinearProbingHashSet *set, int key) { return key % av_buckets_count(set->table); }

// Probe bucket after bucket from the key's home. A new key goes in the first tombstone
// passed, otherwise in the empty bucket that ended the search.
static Search search(LinearProbingHashSet *set, int key) {
  int bucket = bucket_of(set, key);
  av_set(set->t, "hash", av_str(av_format("%d mod %d = %d", key, av_buckets_count(set->table), bucket)));
  int free = -1;
  while (true) {
    av_buckets_probe(set->table, bucket);
    if (av_buckets_size(set->table, bucket) == 1) {
      if (av_buckets_key(set->table, bucket, 0) == key) {
        return (Search){bucket, free};
      }
    } else if (set->tombstone[bucket]) {
      av_note(set->t, "A tombstone: a key was removed here, so the search goes on");
      if (free == -1) {
        free = bucket;
      }
    } else {
      return (Search){-1, free != -1 ? free : bucket};  // an empty bucket ends the search
    }
    bucket = (bucket + 1) % av_buckets_count(set->table);
  }
}

// Every key, bucket by bucket, untraced.
static AvInts to_vector(const LinearProbingHashSet *set) {
  AvInts keys = {0};
  for (int bucket = 0; bucket < av_buckets_count(set->table); bucket++) {
    if (av_buckets_size(set->table, bucket) == 1) {
      av_push(&keys, av_buckets_peek_key(set->table, bucket, 0));
    }
  }
  return keys;
}

// Double the number of buckets and put every key back. Tombstones are not kept.
static void grow(LinearProbingHashSet *set) {
  AvInts keys = to_vector(set);
  av_note(set->t, "More than half used: double the buckets and rehash every key");
  av_buckets_resize(set->table, 2 * av_buckets_count(set->table));
  set->tombstone = AV_NEW(bool, av_buckets_count(set->table));
  set->used = keys.len;
  for (int k = 0; k < keys.len; k++) {
    int bucket = bucket_of(set, keys.items[k]);
    while (av_buckets_size(set->table, bucket) == 1) {
      bucket = (bucket + 1) % av_buckets_count(set->table);
    }
    av_buckets_put(set->table, bucket, keys.items[k]);
  }
}

static bool contains(LinearProbingHashSet *set, int key) {
  Search result = search(set, key);
  return result.found != -1;
}

// Add a key. Returns false if it was already there.
static bool add(LinearProbingHashSet *set, int key) {
  Search result = search(set, key);
  if (result.found != -1) {
    return false;
  }
  if (set->tombstone[result.free]) {
    set->tombstone[result.free] = false;
    av_buckets_mark(set->table, result.free, "idle");  // reuse the tombstone
  } else {
    set->used++;
  }
  av_buckets_put(set->table, result.free, key);
  set->count++;
  if (set->used > max_load * av_buckets_count(set->table)) {
    grow(set);
  }
  return true;
}

// Remove a key, leaving a tombstone. Returns false if it was not there.
static bool remove_key(LinearProbingHashSet *set, int key) {
  Search result = search(set, key);
  if (result.found == -1) {
    return false;
  }
  av_buckets_remove(set->table, result.found, 0);
  av_buckets_mark(set->table, result.found, "rejected");
  set->tombstone[result.found] = true;
  set->count--;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  int buckets = (int)av_get_int(input, "buckets");
  LinearProbingHashSet keys = {t, av_buckets(t, "table", buckets), AV_NEW(bool, buckets), 0, 0};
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

ALGOVIZ_TOPIC("hashing/hash-table-open-addressing", run);
