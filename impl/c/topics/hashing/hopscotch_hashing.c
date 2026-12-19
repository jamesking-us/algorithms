// Hopscotch hashing: open addressing in which every key lies within H buckets of its home.
// An insert finds a free bucket further on and hops it back, key by key, into that range.
#include "algoviz/topic.h"

// A set of non-negative integers, one key to a bucket, each within `reach` buckets of its home.
//
// Each bucket also shows its key's distance from home, which is always less than `reach`.
typedef struct {
  AvTracer *t;
  int reach;  // H, the size of a neighbourhood
  AvBuckets *table;
  int count;
} HopscotchHashSet;

// The hash function: the first bucket of the key's neighbourhood.
static int home(const HopscotchHashSet *set, int key) { return key % av_buckets_count(set->table); }

static int show_home(HopscotchHashSet *set, int key) {
  int n = av_buckets_count(set->table);
  int start = home(set, key);
  int last = (start + set->reach - 1) % n;
  av_set(set->t, "hash", av_str(av_format("%d mod %d = %d: neighbourhood %d to %d", key, n, start, start, last)));
  return start;
}

// The bucket holding the key, or -1. Looks in the key's neighbourhood and nowhere else.
static int find(HopscotchHashSet *set, int key) {
  int start = show_home(set, key);
  for (int distance = 0; distance < set->reach; distance++) {
    int bucket = (start + distance) % av_buckets_count(set->table);
    av_buckets_probe(set->table, bucket);
    if (av_buckets_size(set->table, bucket) == 1 && av_buckets_key(set->table, bucket, 0) == key) {
      return bucket;
    }
  }
  return -1;
}

// Move a key from one of the H - 1 buckets before `free` into it, the furthest that may go.
//
// A key may move only if it stays within reach of its own home. Returns how far back the
// free bucket went, or 0 if no key could move.
static int hop_back(HopscotchHashSet *set, int free) {
  int n = av_buckets_count(set->table);
  for (int back = set->reach - 1; back > 0; back--) {
    int bucket = (free - back + n) % n;
    av_buckets_probe(set->table, bucket);
    int resident = av_buckets_key(set->table, bucket, 0);
    int moved = av_buckets_value(set->table, bucket, 0) + back;  // its distance from home after the move
    if (moved < set->reach) {
      av_notef(set->t, "Key %d moves from bucket %d to %d, %d from its home", resident, bucket, free, moved);
      av_buckets_remove(set->table, bucket, 0);
      av_buckets_put_value(set->table, free, resident, moved);
      return back;
    }
  }
  return 0;
}

static bool contains(HopscotchHashSet *set, int key) { return find(set, key) != -1; }

// Add a key. Returns false if it was already there or no free bucket can be brought near.
static bool add(HopscotchHashSet *set, int key) {
  if (find(set, key) != -1) {
    return false;
  }
  int n = av_buckets_count(set->table);
  if (set->count == n) {
    av_note(set->t, "The table is full");
    return false;
  }
  int start = home(set, key);
  // Linear probing for the nearest free bucket, which may lie outside the neighbourhood.
  int distance = 0;
  int free = start;
  av_buckets_probe(set->table, free);
  while (av_buckets_size(set->table, free) == 1) {
    distance++;
    free = (start + distance) % n;
    av_buckets_probe(set->table, free);
  }
  while (distance >= set->reach) {
    av_notef(set->t, "Bucket %d is free but %d from home: bring it nearer", free, distance);
    int hop = hop_back(set, free);
    if (hop == 0) {
      av_notef(set->t, "No key before bucket %d may move into it: the table would have to grow", free);
      return false;
    }
    free = (free - hop + n) % n;
    distance -= hop;
  }
  av_buckets_put_value(set->table, free, key, distance);
  set->count++;
  return true;
}

// Remove a key. Nothing else moves, and no tombstone is needed.
static bool remove_key(HopscotchHashSet *set, int key) {
  int bucket = find(set, key);
  if (bucket == -1) {
    return false;
  }
  av_buckets_remove(set->table, bucket, 0);
  set->count--;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  HopscotchHashSet keys = {t, (int)av_get_int(input, "reach"), NULL, 0};
  keys.table = av_buckets(t, "table", (int)av_get_int(input, "buckets"));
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

ALGOVIZ_TOPIC("hashing/hopscotch-hashing", run);
