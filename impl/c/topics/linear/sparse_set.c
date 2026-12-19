// A sparse set: a set of small integers kept in two arrays that need no initialising, with
// constant-time insert, remove, membership test and clear.
#include "algoviz/topic.h"

// Fresh memory holds whatever was there before: stand-in garbage from the generator.
static int *garbage(AvPrng *prng, int universe) {
  int *values = AV_NEW(int, universe);
  for (int k = 0; k < universe; k++) {
    values[k] = av_prng_next_int(prng, universe);
  }
  return values;
}

// A set of integers from 0 to universe - 1.
//
// dense[0..n-1] lists the members in no particular order, and sparse[x] says where x is in
// dense. Neither array is ever cleared: x is a member exactly when the two agree,
// sparse[x] < n and dense[sparse[x]] == x, whatever else the arrays hold.
typedef struct {
  AvTracer *t;
  AvArray *dense;
  AvArray *sparse;
  int n;
} SparseSet;

static SparseSet sparse_set(AvTracer *t, int universe, AvPrng *prng) {
  SparseSet set = {t, NULL, NULL, 0};
  set.dense = av_array(t, "dense", garbage(prng, universe), universe);
  set.sparse = av_array(t, "sparse", garbage(prng, universe), universe);
  av_array_extent(set.dense, set.n, universe);
  av_set(t, "n", av_int(set.n));
  return set;
}

// Where x is in dense, or -1. The cross-check that makes garbage harmless.
static int find(SparseSet *set, int x) {
  av_array_pointer(set->sparse, "x", x);
  int i = av_array_get(set->sparse, x);
  const char *at = av_format("sparse[%d] = %d", x, i);
  if (i >= set->n) {
    av_set(set->t, "check", av_str(av_format("%s, not below n = %d: not a member", at, set->n)));
    return -1;
  }
  av_array_pointer(set->dense, "i", i);
  int member = av_array_get(set->dense, i);
  const char *in = av_format("dense[%d] = ", i);
  if (member != x) {
    av_set(set->t, "check", av_str(av_format("%s < %d, but %s%d, not %d: not a member", at, set->n, in, member, x)));
    return -1;
  }
  av_set(set->t, "check", av_str(av_format("%s < %d and %s%d: a member", at, set->n, in, x)));
  return i;
}

static void done(SparseSet *set) {
  av_array_pointer(set->sparse, "x", -1);
  av_array_pointer(set->dense, "i", -1);
}

static bool contains(SparseSet *set, int x) {
  int found = find(set, x);
  done(set);
  return found != -1;
}

// Add x at the end of dense. Returns false if it was already a member.
static bool insert(SparseSet *set, int x) {
  if (find(set, x) != -1) {
    done(set);
    return false;
  }
  av_array_set(set->dense, set->n, x);
  av_array_set(set->sparse, x, set->n);
  set->n++;
  av_array_extent(set->dense, set->n, av_array_size(set->dense));
  av_set(set->t, "n", av_int(set->n));
  done(set);
  return true;
}

// Move the last member into x's place in dense. Returns false if x was not a member.
static bool remove_member(SparseSet *set, int x) {
  int i = find(set, x);
  if (i == -1) {
    done(set);
    return false;
  }
  int last = av_array_get(set->dense, set->n - 1);
  av_array_set(set->dense, i, last);
  av_array_set(set->sparse, last, i);
  set->n--;
  av_array_extent(set->dense, set->n, av_array_size(set->dense));
  av_set(set->t, "n", av_int(set->n));
  done(set);
  return true;
}

// Empty the set in one step: nothing is erased, n just goes back to 0.
static void clear(SparseSet *set) {
  set->n = 0;
  av_array_extent(set->dense, set->n, av_array_size(set->dense));
  av_set(set->t, "n", av_int(set->n));
  av_set(set->t, "check", av_null());
}

// The members in the order dense holds them: a walk over n entries, not the universe.
static AvInts members(SparseSet *set) {
  AvInts found = {0};
  const char *shown = "";
  for (int i = 0; i < set->n; i++) {
    av_push(&found, av_array_get(set->dense, i));
    shown = av_format("%s%s%d", shown, i > 0 ? " " : "", av_last(&found));
    av_set(set->t, "members", av_str(shown));
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  SparseSet items = sparse_set(t, (int)av_get_int(input, "universe"), &prng);
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "insert") == 0) {
      insert(&items, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "remove") == 0) {
      remove_member(&items, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "contains") == 0) {
      contains(&items, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "clear") == 0) {
      clear(&items);
    } else if (strcmp(name, "members") == 0) {
      members(&items);
    }
  }
}

ALGOVIZ_TOPIC("linear/sparse-set", run);
