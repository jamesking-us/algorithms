// Log-structured merge tree: writes go to a small table in memory (the memtable). When it is full
// it is written out, sorted, as a new run (an SSTable) in level 0. When a level has too much in it,
// its runs are merged into the level below, keeping only the newest version of each key. A lookup
// searches the memtable, then the runs from newest to oldest, and stops at the first match.
#include "algoviz/topic.h"

enum { FILES = 5 };   // slots for sorted runs: enough for two runs in level 0, the levels below, and a merge's output
enum { LEVELS = 3 };  // level 2 is the bottom

// A key and its value; no value is a tombstone, which records that the key was deleted.
typedef struct {
  int key;
  bool has_value;
  int value;
} Entry;
typedef AV_VEC(Entry) Entries;

typedef struct {
  AvTracer *t;
  int capacity;  // entries the memtable holds before it is flushed
  int l0_runs;   // runs level 0 may hold before it is merged into level 1
  int l1_size;   // entries level 1 may hold before it is merged into level 2
  AvBuckets *tables;
  Entries entries[1 + FILES];  // what each table holds, in the order shown
  AvInts levels[LEVELS];       // the tables of each level, newest first
  AvInts unused;
} LsmTree;

static LsmTree *new_tree(AvTracer *t, int capacity, int l0_runs, int l1_size) {
  LsmTree *tree = AV_NEW(LsmTree, 1);
  tree->t = t;
  tree->capacity = capacity;
  tree->l0_runs = l0_runs;
  tree->l1_size = l1_size;
  const char *names[1 + FILES] = {"mem"};
  for (int k = 1; k <= FILES; k++) {
    names[k] = av_format("sst %d", k);
  }
  tree->tables = av_labelled_buckets(t, "tables", 1 + FILES, names);
  for (int k = 1; k <= FILES; k++) {
    av_push(&tree->unused, k);
  }
  return tree;
}

// Which tables make up each level, newest first: what a lookup reads to know where to search.
static void show_levels(LsmTree *tree) {
  const char *shown = "";
  for (int level = 0; level < LEVELS; level++) {
    const char *runs = "";
    for (int k = 0; k < tree->levels[level].len; k++) {
      runs = av_format("%s%ssst %d", runs, runs[0] == '\0' ? "" : ", ", tree->levels[level].items[k]);
    }
    shown = av_format("%s%sL%d: %s", shown, level == 0 ? "" : "  ", level, runs[0] == '\0' ? "-" : runs);
  }
  av_set(tree->t, "levels", av_str(shown));
}

static void add(LsmTree *tree, int table, Entry entry) {
  if (entry.has_value) {
    av_buckets_put_value(tree->tables, table, entry.key, entry.value);
  } else {
    av_buckets_put_label(tree->tables, table, entry.key, av_format("%d: del", entry.key));
  }
  av_push(&tree->entries[table], entry);
}

static Entry take(LsmTree *tree, int table, int i) {
  av_buckets_remove(tree->tables, table, i);
  const Entry entry = tree->entries[table].items[i];
  av_remove(&tree->entries[table], i);
  return entry;
}

static bool any_left(const LsmTree *tree, const AvInts *inputs) {
  for (int j = 0; j < inputs->len; j++) {
    if (tree->entries[inputs->items[j]].len > 0) return true;
  }
  return false;
}

// A k-way merge of sorted runs, newest first. For a key in several runs only the newest
// version is kept. At the bottom level nothing older remains, so tombstones go too.
static void merge(LsmTree *tree, const AvInts *inputs, int out, bool bottom) {
  bool *has_head = AV_NEW(bool, inputs->len);
  int *heads = AV_NEW(int, inputs->len);
  while (any_left(tree, inputs)) {
    int best = -1;
    for (int j = 0; j < inputs->len; j++) {
      const int run = inputs->items[j];
      if (tree->entries[run].len == 0) {
        has_head[j] = false;
        continue;
      }
      const int key = av_buckets_key(tree->tables, run, 0);
      has_head[j] = true;
      heads[j] = key;
      if (best < 0 || key < heads[best]) {
        best = j;  // on a tie the earlier, newer run wins
      }
    }
    const Entry entry = take(tree, inputs->items[best], 0);
    for (int j = best + 1; j < inputs->len; j++) {
      if (has_head[j] && heads[j] == entry.key) {
        take(tree, inputs->items[j], 0);  // an older version of the same key: superseded
      }
    }
    if (entry.has_value || !bottom) {
      add(tree, out, entry);
    } else {
      av_notef(tree->t, "The tombstone for %d has nothing older below it left to hide: drop it", entry.key);
    }
  }
}

static int compare_ints(const void *a, const void *b) {
  const int x = *(const int *)a;
  const int y = *(const int *)b;
  return (x > y) - (x < y);
}

// Merge every run of `level` with the run of the level below into one new run there.
static void compact(LsmTree *tree, int level) {
  AvInts inputs = av_ints_copy(&tree->levels[level]);  // newest first
  for (int k = 0; k < tree->levels[level + 1].len; k++) av_push(&inputs, tree->levels[level + 1].items[k]);
  bool bottom = true;
  for (int deeper = level + 2; deeper < LEVELS; deeper++) {
    bottom = bottom && tree->levels[deeper].len == 0;
  }
  const int out = tree->unused.items[0];
  av_remove(&tree->unused, 0);
  av_enter_with(tree->t, "compact", {"level", av_int(level)});
  merge(tree, &inputs, out, bottom);
  av_exit(tree->t);
  for (int k = 0; k < inputs.len; k++) av_push(&tree->unused, inputs.items[k]);
  av_sort(tree->unused.items, tree->unused.len, sizeof tree->unused.items[0], compare_ints);
  tree->levels[level].len = 0;
  tree->levels[level + 1].len = 0;
  av_push(&tree->levels[level + 1], out);
  show_levels(tree);
  const int size = tree->entries[out].len;
  if (level + 1 == 1 && size > tree->l1_size) {
    av_notef(tree->t, "Level 1 holds %d entries, more than %d: merge it into level 2", size, tree->l1_size);
    compact(tree, 1);
  }
}

// Write the full memtable out, in key order, as the newest run of level 0.
static void flush(LsmTree *tree) {
  av_note(tree->t, "The memtable is full: write it out in key order as a new run in level 0");
  if (tree->levels[0].len == tree->l0_runs) {
    av_notef(tree->t, "Level 0 already holds %d runs: first merge them into level 1", tree->l0_runs);
    compact(tree, 0);
  }
  const int run = tree->unused.items[0];
  av_remove(&tree->unused, 0);
  const Entries *memtable = &tree->entries[0];
  while (memtable->len > 0) {
    int smallest = 0;
    for (int i = 1; i < memtable->len; i++) {
      if (memtable->items[i].key < memtable->items[smallest].key) {
        smallest = i;
      }
    }
    const Entry entry = take(tree, 0, smallest);
    add(tree, run, entry);
  }
  av_insert(&tree->levels[0], 0, run);
  show_levels(tree);
}

// Put a key, or with no value delete it, by writing to the memtable.
static void write_entry(LsmTree *tree, int key, bool has_value, int value) {
  Entries *memtable = &tree->entries[0];
  for (int i = 0; i < memtable->len; i++) {
    if (av_buckets_key(tree->tables, 0, i) == key) {
      if (has_value && memtable->items[i].has_value) {
        av_buckets_set_value(tree->tables, 0, i, value);
        memtable->items[i].value = value;
        return;
      }
      av_buckets_remove(tree->tables, 0, i);  // a tombstone replaces a value, or a value a tombstone
      av_remove(memtable, i);
      break;
    }
  }
  add(tree, 0, (Entry){key, has_value, value});
  if (tree->entries[0].len == tree->capacity) {
    flush(tree);
  }
}

// The first match is the newest version: report it and search no further.
static void answer(LsmTree *tree, int key, Entry entry, const char *where) {
  if (!entry.has_value) {
    av_set(tree->t, "result", av_str(av_format("deleted, in %s", where)));
    av_notef(tree->t, "A tombstone for %d in %s: the key is deleted, whatever older runs hold", key, where);
  } else {
    av_set(tree->t, "result", av_str(av_format("%d, in %s", entry.value, where)));
  }
}

// The newest value of a key, or nothing if it was deleted or never written.
static void get(LsmTree *tree, int key) {
  av_set(tree->t, "looking up", av_int(key));
  av_set(tree->t, "runs searched", av_int(0));
  const Entries *memtable = &tree->entries[0];
  for (int i = 0; i < memtable->len; i++) {
    if (av_buckets_key(tree->tables, 0, i) == key) {
      answer(tree, key, memtable->items[i], "memtable");
      return;
    }
  }
  int searched = 0;
  for (int level = 0; level < LEVELS; level++) {
    for (int k = 0; k < tree->levels[level].len; k++) {
      const int run = tree->levels[level].items[k];
      av_buckets_probe(tree->tables, run);
      searched++;
      av_set(tree->t, "runs searched", av_int(searched));
      int lo = 0;
      int hi = tree->entries[run].len - 1;
      while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const int found = av_buckets_key(tree->tables, run, mid);
        if (found == key) {
          answer(tree, key, tree->entries[run].items[mid], av_format("sst %d", run));
          return;
        }
        if (found < key) {
          lo = mid + 1;
        } else {
          hi = mid - 1;
        }
      }
    }
  }
  av_set(tree->t, "result", av_str("not found"));
}

static void run(const AvJson *input, AvTracer *t) {
  LsmTree *tree = new_tree(t, (int)av_get_int(input, "memtable"), (int)av_get_int(input, "level0_runs"),
                           (int)av_get_int(input, "level1_size"));
  show_levels(tree);
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *step = av_at(operations, k);
    const char *kind = av_at_str(step, 0);
    const int key = (int)av_at_int(step, 1);
    if (strcmp(kind, "put") == 0) {
      write_entry(tree, key, true, (int)av_at_int(step, 2));
    } else if (strcmp(kind, "delete") == 0) {
      write_entry(tree, key, false, 0);
    } else if (strcmp(kind, "get") == 0) {
      get(tree, key);
    }
  }
}

ALGOVIZ_TOPIC("systems/lsm-tree", run);
