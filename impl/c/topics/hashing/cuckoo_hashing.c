// Cuckoo hashing: two tables and two hash functions. Every key is in one of its two homes,
// so a lookup reads at most two buckets; an insert makes room by pushing a key to its other home.
#include "algoviz/topic.h"

enum { MAX_MOVES = 6 };  // placements one insert may make before the tables are rebuilt

// A set of non-negative integers in two tables of the same size, one key to a bucket.
typedef struct {
  AvTracer *t;
  AvBuckets *tables[2];
  int count;
} CuckooHashSet;

// The number of buckets in each table.
static int buckets(const CuckooHashSet *set) { return av_buckets_count(set->tables[0]); }

// The two hash functions: a key's home in the first table (0) and in the second (1).
static int home(const CuckooHashSet *set, int which, int key) {
  if (which == 0) {
    return key % buckets(set);
  }
  return (key / buckets(set)) % buckets(set);
}

// Put both hash values of a key in the variables panel.
static void show_homes(CuckooHashSet *set, int key) {
  int n = buckets(set);
  av_set(set->t, "h1", av_str(av_format("%d mod %d = %d", key, n, home(set, 0, key))));
  av_set(set->t, "h2", av_str(av_format("(%d div %d) mod %d = %d", key, n, n, home(set, 1, key))));
}

// Which table holds the key, or -1. Reads the key's two homes and nothing else.
static int find(CuckooHashSet *set, int key) {
  show_homes(set, key);
  for (int which = 0; which < 2; which++) {
    int bucket = home(set, which, key);
    av_buckets_probe(set->tables[which], bucket);
    if (av_buckets_size(set->tables[which], bucket) == 1 && av_buckets_key(set->tables[which], bucket, 0) == key) {
      return which;
    }
  }
  return -1;
}

// Every key: the first table bucket by bucket, then the second. Untraced.
static AvInts to_vector(const CuckooHashSet *set) {
  AvInts keys = {0};
  for (int which = 0; which < 2; which++) {
    const AvBuckets *table = set->tables[which];
    for (int bucket = 0; bucket < av_buckets_count(table); bucket++) {
      if (av_buckets_size(table, bucket) == 1) {
        av_push(&keys, av_buckets_peek_key(table, bucket, 0));
      }
    }
  }
  return keys;
}

// Put a key in its home in the first table, pushing out whatever is there.
//
// The key pushed out goes to its home in the other table, and so on. Returns -1 once a
// key lands in an empty bucket, or the key left without a bucket after MAX_MOVES placements.
static int place(CuckooHashSet *set, int key) {
  int carried = key;
  int which = 0;
  for (int move = 0; move < MAX_MOVES; move++) {
    AvBuckets *table = set->tables[which];
    int bucket = home(set, which, carried);
    av_buckets_probe(table, bucket);
    if (av_buckets_size(table, bucket) == 0) {
      av_buckets_put(table, bucket, carried);
      return -1;
    }
    int evicted = av_buckets_key(table, bucket, 0);
    av_buckets_remove(table, bucket, 0);
    av_buckets_put(table, bucket, carried);
    carried = evicted;
    which = 1 - which;
    const char *name = which == 0 ? "first" : "second";
    av_notef(set->t, "%d is pushed out and goes to its home in the %s table", carried, name);
    show_homes(set, carried);
  }
  return carried;
}

// Double both tables and place every key again, until every key has a bucket.
static void rebuild(CuckooHashSet *set, int homeless) {
  AvInts keys = to_vector(set);
  av_push(&keys, homeless);
  while (true) {
    av_notef(set->t, "%d placements and %d still has no bucket: grow both tables to %d buckets and place every key again",
             MAX_MOVES, homeless, 2 * buckets(set));
    int size = 2 * buckets(set);
    av_buckets_resize(set->tables[0], size);
    av_buckets_resize(set->tables[1], size);
    homeless = -1;
    for (int k = 0; k < keys.len; k++) {
      show_homes(set, keys.items[k]);
      homeless = place(set, keys.items[k]);
      if (homeless != -1) {
        break;
      }
    }
    if (homeless == -1) {
      return;
    }
  }
}

static bool contains(CuckooHashSet *set, int key) { return find(set, key) != -1; }

// Add a key. Returns false if it was already there.
static bool add(CuckooHashSet *set, int key) {
  if (find(set, key) != -1) {
    return false;
  }
  int homeless = place(set, key);
  if (homeless != -1) {
    rebuild(set, homeless);
  }
  set->count++;
  return true;
}

// Remove a key. Returns false if it was not there.
static bool remove_key(CuckooHashSet *set, int key) {
  int which = find(set, key);
  if (which == -1) {
    return false;
  }
  av_buckets_remove(set->tables[which], home(set, which, key), 0);
  set->count--;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  int size = (int)av_get_int(input, "buckets");
  CuckooHashSet keys = {t, {NULL, NULL}, 0};
  keys.tables[0] = av_buckets(t, "first table", size);
  keys.tables[1] = av_buckets(t, "second table", size);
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

ALGOVIZ_TOPIC("hashing/cuckoo-hashing", run);
