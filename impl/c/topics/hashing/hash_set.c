// What a hash set is for: asking "have I seen this value before?" without searching a list.
#include "algoviz/topic.h"

// A set of non-negative integers: a hash table with separate chaining.
typedef struct {
  AvTracer *t;
  AvBuckets *table;
  int count;
} IntHashSet;

// Hash the key and go to its bucket.
static int find_bucket(IntHashSet *set, int key) {
  int bucket = key % av_buckets_count(set->table);
  av_set(set->t, "hash", av_str(av_format("%d mod %d = %d", key, av_buckets_count(set->table), bucket)));
  av_buckets_probe(set->table, bucket);
  return bucket;
}

// Where the key is in the bucket's chain, or -1.
static int position(IntHashSet *set, int bucket, int key) {
  for (int i = 0; i < av_buckets_size(set->table, bucket); i++) {
    if (av_buckets_key(set->table, bucket, i) == key) {
      return i;
    }
  }
  return -1;
}

// Add a key. Returns false if it was already there.
static bool add(IntHashSet *set, int key) {
  int bucket = find_bucket(set, key);
  if (position(set, bucket, key) != -1) {
    return false;
  }
  av_buckets_put(set->table, bucket, key);
  set->count++;
  return true;
}

// Remove a key. Returns false if it was not there.
static bool remove_key(IntHashSet *set, int key) {
  int bucket = find_bucket(set, key);
  int i = position(set, bucket, key);
  if (i == -1) {
    return false;
  }
  av_buckets_remove(set->table, bucket, i);
  set->count--;
  return true;
}

// Copy the values of `a` to `result`, keeping only the first occurrence of each.
static void unique(AvArray *a, IntHashSet *seen, AvList *result) {
  for (int i = 0; i < av_array_size(a); i++) {
    av_array_pointer(a, "i", i);
    int value = av_array_get(a, i);
    if (add(seen, value)) {
      av_list_append(result, value);
      av_array_mark(a, i, "path");
    } else {
      av_array_mark(a, i, "rejected");  // seen before
    }
  }
  av_array_pointer(a, "i", -1);
}

// Put the values found in both `a` and `b` in `result`, each one once, in the order of `b`.
static void intersection(AvArray *a, AvArray *b, IntHashSet *seen, AvList *result) {
  for (int i = 0; i < av_array_size(a); i++) {
    av_array_pointer(a, "i", i);
    int value = av_array_get(a, i);
    add(seen, value);
  }
  av_array_pointer(a, "i", -1);
  for (int j = 0; j < av_array_size(b); j++) {
    av_array_pointer(b, "j", j);
    int value = av_array_get(b, j);
    if (remove_key(seen, value)) {  // taken out, so a repeat in b is not reported again
      av_list_append(result, value);
      av_array_mark(b, j, "path");
    } else {
      av_array_mark(b, j, "rejected");
    }
  }
  av_array_pointer(b, "j", -1);
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "a"));
  const char *task = av_get_str(input, "task");
  if (strcmp(task, "unique") == 0) {
    IntHashSet seen = {t, av_buckets(t, "set", (int)av_get_int(input, "buckets")), 0};
    AvList *result = av_list(t, "result", NULL);
    unique(a, &seen, result);
  } else if (strcmp(task, "intersection") == 0) {
    AvArray *b = av_array_json(t, "b", av_get(input, "b"));
    IntHashSet seen = {t, av_buckets(t, "set", (int)av_get_int(input, "buckets")), 0};
    AvList *result = av_list(t, "result", NULL);
    intersection(a, b, &seen, result);
  }
}

ALGOVIZ_TOPIC("hashing/hash-set", run);
