// Perfect hashing (FKS): a static set of n keys in O(n) space with lookups that read two
// places. A first hash splits the keys into n buckets; a bucket of b keys gets its own table of
// b^2 slots and its own hash, drawn at random until no two of its keys collide.
#include "algoviz/topic.h"

enum { PRIME = 101 };  // keys must be smaller than this
static const char *const columns[] = {"keys", "slots", "a", "b", "tries"};

// A member of the universal family: ((a * key + b) mod 101) mod size.
static int universal(int a, int b, int key, int size) { return (a * key + b) % PRIME % size; }

static const char *formula(int a, int b, const char *x, int size) {
  return av_format("((%d*%s + %d) mod %d) mod %d", a, x, b, PRIME, size);
}

// The two parameters of a hash function of the family.
typedef struct {
  int a;
  int b;
} Hash;

// A set of distinct keys below 101, fixed when it is built.
typedef struct {
  AvTracer *t;
  AvPrng prng;
  AvBuckets *first;
  Hash hash;  // a and b of the first-level hash
  AvGrid *params;
  AvInts starts;  // where each bucket's table begins in the second level
  AvInts sizes;
  AvStrs labels;
  AvBuckets *second;
} PerfectHashSet;

// A random member of the universal family: 1 <= a < 101, 0 <= b < 101.
static Hash draw(PerfectHashSet *set) {
  int a = 1 + av_prng_next_int(&set->prng, PRIME - 1);
  int b = av_prng_next_int(&set->prng, PRIME);
  return (Hash){a, b};
}

// Hash every key into one of n chains, again until the squares of their lengths sum to at most 4n.
static Hash first_level(PerfectHashSet *set, const int *keys, int n) {
  while (true) {
    Hash h = draw(set);
    av_set(set->t, "h", av_str(formula(h.a, h.b, "x", n)));
    for (int k = 0; k < n; k++) {
      av_buckets_put(set->first, universal(h.a, h.b, keys[k], n), keys[k]);
    }
    int space = 0;
    for (int j = 0; j < n; j++) {
      space += av_buckets_size(set->first, j) * av_buckets_size(set->first, j);
    }
    av_set(set->t, "second-level slots", av_str(av_format("sum of squares = %d, at most %d", space, 4 * n)));
    if (space <= 4 * n) {
      return h;
    }
    av_notef(set->t, "The buckets are too uneven: %d slots would be more than %d. Draw another first hash", space, 4 * n);
    av_buckets_resize(set->first, n);
  }
}

// Where each bucket's table begins in the second level, and its labels: "j.s" for slot s of bucket j.
static int layout(PerfectHashSet *set) {
  for (int j = 0; j < av_buckets_count(set->first); j++) {
    int size = av_buckets_size(set->first, j) * av_buckets_size(set->first, j);
    av_push(&set->starts, set->labels.len);
    av_push(&set->sizes, size);
    for (int s = 0; s < size; s++) {
      av_push(&set->labels, av_format("%d.%d", j, s));
    }
  }
  return set->labels.len;
}

// Give bucket j a table of b^2 slots and draw hashes until its keys land in different slots.
static void second_level(PerfectHashSet *set, int j) {
  int count = av_buckets_size(set->first, j);
  int size = set->sizes.items[j];
  int start = set->starts.items[j];
  av_grid_set(set->params, j, 0, count);
  av_grid_set(set->params, j, 1, size);
  if (count == 0) {
    return;
  }
  int tries = 0;
  AvInts placed = {0};
  while (true) {
    tries++;
    Hash h = draw(set);
    av_grid_set(set->params, j, 2, h.a);
    av_grid_set(set->params, j, 3, h.b);
    av_grid_set(set->params, j, 4, tries);
    av_set(set->t, "h", av_str(formula(h.a, h.b, "x", size)));
    placed.len = 0;
    for (int i = 0; i < count; i++) {
      int key = av_buckets_key(set->first, j, i);
      int slot = start + universal(h.a, h.b, key, size);
      av_buckets_probe(set->second, slot);
      if (av_buckets_size(set->second, slot) == 1) {
        av_notef(set->t, "%d collides with %d in slot %d.%d: empty this table and draw again", key,
                 av_buckets_peek_key(set->second, slot, 0), j, slot - start);
        for (int k = 0; k < placed.len; k++) {
          av_buckets_remove(set->second, placed.items[k], 0);
        }
        break;
      }
      av_buckets_put(set->second, slot, key);
      av_push(&placed, slot);
    }
    if (placed.len == count) {
      return;
    }
  }
}

static PerfectHashSet *perfect_hash_set(AvTracer *t, const int *keys, int n, uint64_t seed) {
  PerfectHashSet *set = AV_NEW(PerfectHashSet, 1);
  set->t = t;
  set->prng = av_prng(seed);
  set->first = av_buckets(t, "first level", n);
  set->hash = first_level(set, keys, n);
  const char **names = AV_NEW(const char *, n);
  for (int j = 0; j < n; j++) {
    names[j] = av_format("%d", j);
  }
  set->params = av_table(t, "second-level hashes", names, n, columns, 5);
  int slots = layout(set);
  set->second = av_labelled_buckets(t, "second level", slots, set->labels.items);
  for (int j = 0; j < av_buckets_count(set->first); j++) {
    second_level(set, j);
  }
  return set;
}

// Two reads: the key's row of parameters, then one slot of the second level.
static bool contains(PerfectHashSet *set, int key) {
  int n = av_buckets_count(set->first);
  int j = universal(set->hash.a, set->hash.b, key, n);
  av_set(set->t, "h", av_str(av_format("%s = %d", formula(set->hash.a, set->hash.b, av_format("%d", key), n), j)));
  int size = set->sizes.items[j];
  if (size == 0) {
    av_grid_get(set->params, j, 1);
    av_notef(set->t, "Bucket %d has no keys, so %d is not in the set", j, key);
    return false;
  }
  int a = av_grid_get(set->params, j, 2);
  int b = av_grid_get(set->params, j, 3);
  int slot = universal(a, b, key, size);
  av_set(set->t, "h", av_str(av_format("%s = %d", formula(a, b, av_format("%d", key), size), slot)));
  int at = set->starts.items[j] + slot;
  av_buckets_probe(set->second, at);
  if (av_buckets_size(set->second, at) == 1 && av_buckets_key(set->second, at, 0) == key) {
    return true;
  }
  av_notef(set->t, "%d is not in the set: slot %d.%d is the only place it could be", key, j, slot);
  return false;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *keys = av_get(input, "keys");
  PerfectHashSet *set = perfect_hash_set(t, av_as_ints(keys), av_len(keys), (uint64_t)av_get_int(input, "seed"));
  const AvJson *lookups = av_get(input, "lookups");
  for (int k = 0; k < av_len(lookups); k++) {
    contains(set, (int)av_at_int(lookups, k));
  }
}

ALGOVIZ_TOPIC("hashing/perfect-hashing", run);
