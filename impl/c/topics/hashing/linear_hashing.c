// Linear hashing: a hash table that grows one bucket at a time. Each overflow splits the
// bucket at the split pointer, which sweeps the table in order, whichever bucket overflowed.
#include "algoviz/topic.h"

// A set of non-negative integers in buckets of `capacity` keys, plus overflow chains.
//
// The table starts with `initial` buckets and may grow to `room`. In round `level` the
// hash is key mod (initial * 2^level); buckets before the split pointer have already been
// split this round, and their keys are placed by the next round's hash instead.
typedef struct {
  AvTracer *t;
  int initial;
  int capacity;
  int level;
  int split;  // the next bucket to split
  AvBuckets *table;
} LinearHashTable;

// The number of buckets in use.
static int buckets(const LinearHashTable *table) { return (table->initial << table->level) + table->split; }

static void show(LinearHashTable *table) {
  av_set(table->t, "level", av_int(table->level));
  av_set(table->t, "split pointer", av_int(table->split));
  av_set(table->t, "buckets in use", av_int(buckets(table)));
}

static LinearHashTable linear_hash_table(AvTracer *t, int initial, int capacity, int room) {
  LinearHashTable table = {t, initial, capacity, 0, 0, av_buckets(t, "table", room)};
  av_legend(t, "pivot", "Next to split");
  av_buckets_mark(table.table, 0, "pivot");
  show(&table);
  return table;
}

// The key's bucket: by this round's hash, or the next round's if that bucket is already split.
static int address(LinearHashTable *table, int key) {
  int size = table->initial << table->level;
  int bucket = key % size;
  if (bucket < table->split) {
    bucket = key % (2 * size);
    av_set(table->t, "hash",
           av_str(av_format("%d mod %d = %d, already split: %d mod %d = %d", key, size, key % size, key, 2 * size,
                            bucket)));
  } else {
    av_set(table->t, "hash", av_str(av_format("%d mod %d = %d", key, size, bucket)));
  }
  return bucket;
}

static bool find(LinearHashTable *table, int bucket, int key) {
  av_buckets_probe(table->table, bucket);
  for (int i = 0; i < av_buckets_size(table->table, bucket); i++) {
    if (av_buckets_key(table->table, bucket, i) == key) {
      return true;
    }
  }
  return false;
}

// Split the bucket at the split pointer into itself and one new bucket at the end.
static void split_next(LinearHashTable *table) {
  int size = table->initial << table->level;
  if (size + table->split == av_buckets_count(table->table)) {
    av_note(table->t, "There is no room for another bucket, so the table does not grow");
    return;
  }
  int old = table->split;
  int fresh = old + size;
  av_notef(table->t, "Split bucket %d, the one at the split pointer: its keys are rehashed mod %d, into %d or %d", old,
           2 * size, old, fresh);
  av_buckets_probe(table->table, old);
  int i = 0;
  while (i < av_buckets_size(table->table, old)) {
    int key = av_buckets_key(table->table, old, i);
    if (key % (2 * size) == fresh) {
      av_buckets_remove(table->table, old, i);
      av_buckets_put(table->table, fresh, key);
    } else {
      i++;
    }
  }
  av_buckets_mark(table->table, old, "idle");
  table->split++;
  if (table->split == size) {
    table->level++;
    table->split = 0;
    av_notef(table->t, "Every bucket of the round is split: the table has %d buckets and the pointer goes back to 0",
             2 * size);
  }
  av_buckets_mark(table->table, table->split, "pivot");
  show(table);
}

static bool contains(LinearHashTable *table, int key) { return find(table, address(table, key), key); }

// Add a key. Returns false if it was already there. An overflow triggers one split.
static bool add(LinearHashTable *table, int key) {
  int bucket = address(table, key);
  if (find(table, bucket, key)) {
    return false;
  }
  bool overflow = av_buckets_size(table->table, bucket) >= table->capacity;
  av_buckets_put(table->table, bucket, key);
  if (overflow) {
    av_notef(table->t, "Bucket %d holds more than %d keys: %d goes on its overflow chain", bucket, table->capacity, key);
    split_next(table);
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  LinearHashTable table = linear_hash_table(t, (int)av_get_int(input, "buckets"), (int)av_get_int(input, "capacity"),
                                            (int)av_get_int(input, "room"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int key = (int)av_at_int(operation, 1);
    if (strcmp(name, "add") == 0) {
      add(&table, key);
    } else if (strcmp(name, "contains") == 0) {
      contains(&table, key);
    }
  }
}

ALGOVIZ_TOPIC("hashing/linear-hashing", run);
