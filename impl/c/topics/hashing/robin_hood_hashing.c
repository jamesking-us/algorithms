// Robin Hood hashing: open addressing where a key far from its home takes the bucket of a
// key that is closer to its own, so that no key ends up much further away than the rest.
#include "algoviz/topic.h"

// A set of non-negative integers in a fixed number of buckets.
//
// Each bucket holds at most one key, and with it the key's distance from its home
// bucket: how many buckets past the one its hash names it had to go.
typedef struct {
  AvTracer *t;
  AvBuckets *table;
  int count;
} RobinHoodHashSet;

// The hash function: the bucket a key is tried in first.
static int home(const RobinHoodHashSet *set, int key) { return key % av_buckets_count(set->table); }

// The bucket holding the key, or -1. Stops as soon as the key could not be further on.
static int find(RobinHoodHashSet *set, int key) {
  int bucket = home(set, key);
  av_set(set->t, "hash", av_str(av_format("%d mod %d = %d", key, av_buckets_count(set->table), bucket)));
  int distance = 0;
  while (distance < av_buckets_count(set->table)) {
    av_buckets_probe(set->table, bucket);
    if (av_buckets_size(set->table, bucket) == 0) {
      return -1;
    }
    if (av_buckets_key(set->table, bucket, 0) == key) {
      return bucket;
    }
    if (av_buckets_value(set->table, bucket, 0) < distance) {
      av_notef(set->t, "%d is nearer its home than %d would be here, so %d cannot be further on",
               av_buckets_peek_key(set->table, bucket, 0), key, key);
      return -1;
    }
    bucket = (bucket + 1) % av_buckets_count(set->table);
    distance++;
  }
  return -1;
}

static bool contains(RobinHoodHashSet *set, int key) { return find(set, key) != -1; }

// Add a key. Returns false if it was already there or the table is full.
static bool add(RobinHoodHashSet *set, int key) {
  if (set->count == av_buckets_count(set->table)) {
    av_note(set->t, "The table is full");
    return false;
  }
  int bucket = home(set, key);
  av_set(set->t, "hash", av_str(av_format("%d mod %d = %d", key, av_buckets_count(set->table), bucket)));
  int carried = key;
  int distance = 0;
  while (true) {
    av_buckets_probe(set->table, bucket);
    if (av_buckets_size(set->table, bucket) == 0) {
      av_buckets_put_value(set->table, bucket, carried, distance);
      set->count++;
      return true;
    }
    int resident = av_buckets_key(set->table, bucket, 0);
    if (resident == carried) {
      return false;
    }
    int resident_distance = av_buckets_value(set->table, bucket, 0);
    if (resident_distance < distance) {
      // Take from the rich and give to the poor: the key further from home gets the bucket.
      av_notef(set->t, "%d is %d from home and %d is %d: %d takes the bucket and %d moves on", resident,
               resident_distance, carried, distance, carried, resident);
      av_buckets_remove(set->table, bucket, 0);
      av_buckets_put_value(set->table, bucket, carried, distance);
      carried = resident;
      distance = resident_distance;
    }
    bucket = (bucket + 1) % av_buckets_count(set->table);
    distance++;
  }
}

// Remove a key and close the gap by moving the keys after it one bucket back.
static bool remove_key(RobinHoodHashSet *set, int key) {
  int bucket = find(set, key);
  if (bucket == -1) {
    return false;
  }
  av_buckets_remove(set->table, bucket, 0);
  set->count--;
  int following = (bucket + 1) % av_buckets_count(set->table);
  while (av_buckets_size(set->table, following) == 1 && av_buckets_value(set->table, following, 0) > 0) {
    int moved = av_buckets_peek_key(set->table, following, 0);
    int distance = av_buckets_value(set->table, following, 0);
    av_buckets_remove(set->table, following, 0);
    av_buckets_put_value(set->table, bucket, moved, distance - 1);
    bucket = following;
    following = (bucket + 1) % av_buckets_count(set->table);
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  RobinHoodHashSet keys = {t, av_buckets(t, "table", (int)av_get_int(input, "buckets")), 0};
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

ALGOVIZ_TOPIC("hashing/robin-hood-hashing", run);
