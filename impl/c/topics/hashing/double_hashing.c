// Double hashing: open addressing in which a second hash function chooses each key's step,
// so keys that collide in their first bucket go on to different buckets.
#include "algoviz/topic.h"

// A set of non-negative integers in a table whose number of buckets is prime.
//
// Key k is tried in buckets h1, h1 + h2, h1 + 2*h2, ... (mod m), with h1 = k mod m and
// h2 = 1 + k mod (m - 1). The step h2 is never 0 and, m being prime, shares no factor with
// m, so the sequence visits every bucket before it repeats.
typedef struct {
  AvTracer *t;
  AvBuckets *table;
  bool *tombstone;  // buckets a key was removed from
  int count;
} DoubleHashingSet;

// The bucket holding the key (or -1), and the bucket a new key should go in (or -1).
typedef struct {
  int found;
  int free;
} Search;

// The first hash: the bucket a key is tried in first.
static int home(const DoubleHashingSet *set, int key) { return key % av_buckets_count(set->table); }

// The second hash: how far apart the buckets a key tries are. From 1 to m - 1.
static int step(const DoubleHashingSet *set, int key) { return 1 + key % (av_buckets_count(set->table) - 1); }

// Probe the key's sequence of buckets. A new key goes in the first tombstone passed,
// otherwise in the empty bucket that ended the search; if there is neither, nowhere.
static Search search(DoubleHashingSet *set, int key) {
  int m = av_buckets_count(set->table);
  int first = home(set, key);
  int jump = step(set, key);
  av_set(set->t, "h1", av_str(av_format("%d mod %d = %d", key, m, first)));
  av_set(set->t, "h2", av_str(av_format("1 + %d mod %d = %d", key, m - 1, jump)));
  int bucket = first;
  int free = -1;
  const char *sequence = "";
  for (int i = 0; i < m; i++) {
    av_buckets_probe(set->table, bucket);
    sequence = av_format("%s%s%d", sequence, i > 0 ? ", " : "", bucket);
    av_set(set->t, "probe", av_str(av_format("(%d + %d × %d) mod %d = %d", first, i, jump, m, bucket)));
    av_set(set->t, "sequence", av_str(sequence));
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
    bucket = (bucket + jump) % m;
  }
  av_notef(set->t, "All %d buckets probed: there is no empty bucket to stop at", m);
  return (Search){-1, free};
}

static bool contains(DoubleHashingSet *set, int key) {
  Search result = search(set, key);
  return result.found != -1;
}

// Add a key. Returns false if it was already there or the table is full.
static bool add(DoubleHashingSet *set, int key) {
  Search result = search(set, key);
  if (result.found != -1) {
    return false;
  }
  if (result.free == -1) {
    av_notef(set->t, "No bucket is free: %d cannot be added", key);
    return false;
  }
  if (set->tombstone[result.free]) {
    set->tombstone[result.free] = false;
    av_buckets_mark(set->table, result.free, "idle");  // reuse the tombstone
  }
  av_buckets_put(set->table, result.free, key);
  set->count++;
  return true;
}

// Remove a key, leaving a tombstone. Returns false if it was not there.
static bool remove_key(DoubleHashingSet *set, int key) {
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
  DoubleHashingSet keys = {t, av_buckets(t, "table", buckets), AV_NEW(bool, buckets), 0};
  av_legend(t, "rejected", "Tombstone");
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

ALGOVIZ_TOPIC("hashing/double-hashing", run);
