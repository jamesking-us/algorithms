// Multiversion concurrency control under snapshot isolation: a write never overwrites a value but adds
// a new version, stamped with the commit time from which it is valid; the version it replaces is
// stamped as ending then. A transaction reads the database as of the moment it began, its snapshot, by
// picking for each key the version whose lifetime contains that moment, so readers never wait for
// writers. Of two concurrent transactions that write the same key, the first to commit wins and the
// other aborts. Versions no running transaction can see are garbage, and vacuum frees their slots.
#include "algoviz/topic.h"

enum { KEY = 0, VALUE = 1, BEGIN = 2, END = 3 };  // the columns of the versions table; an empty end means "still current"
enum { SNAPSHOT = 0, COMMIT = 1, WRITES = 2 };  // the columns of the transactions table; WRITES + k - 1 holds key k
typedef enum { WAITING, ACTIVE, COMMITTED, ABORTED } Status;  // what a transaction is doing

static const char **numbered(const char *prefix, int count) {
  const char **out = AV_NEW(const char *, count > 0 ? count : 1);
  for (int k = 1; k <= count; k++) out[k - 1] = av_format("%s%d", prefix, k);
  return out;
}

static const char *join(const AvInts *numbers) {
  const char *out = "";
  for (int k = 0; k < numbers->len; k++) {
    out = av_format("%s%s%d", out, k > 0 ? ", " : "", numbers->items[k]);
  }
  return out;
}

typedef struct {
  AvTracer *t;
  int keys;  // keys are numbered from 1
  AvGrid *versions;
  AvGrid *txns;
  int slots;
  bool *used;
  int transactions;
  Status *status;
  int *snapshot;
  bool *writes;  // which keys each has written: txn * keys + key - 1
  int clock;     // the time of the last commit
} Database;

static bool wrote_key(const Database *db, int txn, int k) { return db->writes[txn * db->keys + k]; }

// Put a new version in the first free slot. It has no end: it is current.
static void add_version(Database *db, int key, int value, int begin) {
  int slot = 0;
  while (db->used[slot]) slot++;
  db->used[slot] = true;
  av_grid_set(db->versions, slot, KEY, key);
  av_grid_set(db->versions, slot, VALUE, value);
  av_grid_set(db->versions, slot, BEGIN, begin);
}

static Database *new_database(AvTracer *t, const int *initial, int keys, int slots, int transactions) {
  Database *db = AV_NEW(Database, 1);
  db->t = t;
  db->keys = keys;
  const char *version_columns[] = {"key", "value", "begin", "end"};
  db->versions = av_table(t, "versions", numbered("slot ", slots), slots, version_columns, 4);
  const char **columns = AV_NEW(const char *, keys + 2);
  columns[0] = "snapshot";
  columns[1] = "commit";
  const char **key_names = numbered("key ", keys);
  for (int k = 0; k < keys; k++) columns[k + 2] = key_names[k];
  db->txns = av_table(t, "transactions", numbered("T", transactions), transactions, columns, keys + 2);
  db->slots = slots;
  db->used = AV_NEW(bool, slots);
  db->transactions = transactions;
  db->status = AV_NEW(Status, transactions);  // zeroed: WAITING
  db->snapshot = AV_NEW(int, transactions);
  db->writes = AV_NEW(bool, transactions * keys);
  av_set(t, "clock", av_int(db->clock));
  for (int k = 0; k < keys; k++) {  // the initial data was committed at time 0
    add_version(db, k + 1, initial[k], 0);
  }
  return db;
}

// The snapshot is the time of the last commit: the transaction sees everything committed by then.
static void begin(Database *db, int txn) {
  db->status[txn] = ACTIVE;
  db->snapshot[txn] = db->clock;
  av_grid_set(db->txns, txn, SNAPSHOT, db->clock);
  av_grid_mark(db->txns, txn, SNAPSHOT, "frontier");
}

// The value of key as of the transaction's snapshot, or of its own write if it has made one.
static int read_key(Database *db, int txn, int key) {
  const char *name = av_format("T%d", txn + 1);
  if (wrote_key(db, txn, key - 1)) {
    const int value = av_grid_get(db->txns, txn, WRITES + key - 1);
    av_notef(db->t, "%s reads key %d = %d: its own write, which no one else can see yet", name, key, value);
    return value;
  }
  const int snap = db->snapshot[txn];
  for (int slot = 0; slot < db->slots; slot++) {
    if (!db->used[slot] || av_grid_get(db->versions, slot, KEY) != key) continue;
    const int begin = av_grid_get(db->versions, slot, BEGIN);
    const int end = av_grid_get(db->versions, slot, END);  // 0 if empty: no end yet
    if (begin <= snap && (end == 0 || snap < end)) {
      const int value = av_grid_get(db->versions, slot, VALUE);
      av_grid_mark(db->versions, slot, VALUE, "target");
      const char *lifetime = end > 0 ? av_format("[%d, %d)", begin, end) : av_format("from %d on", begin);
      av_notef(db->t, "%s reads key %d = %d: the version in slot %d, valid %s, contains its snapshot time %d", name,
               key, value, slot + 1, lifetime, snap);
      av_grid_mark(db->versions, slot, VALUE, "idle");
      return value;
    }
  }
  av_fail("every key has a version visible to every snapshot");
}

// Keep the write with the transaction until it commits; no one else can see it.
static void write_key(Database *db, int txn, int key, int value) {
  db->writes[txn * db->keys + key - 1] = true;
  av_grid_set(db->txns, txn, WRITES + key - 1, value);
}

// The slot of the key's newest committed version, the one with no end.
static int current(Database *db, int key) {
  for (int slot = 0; slot < db->slots; slot++) {
    if (!db->used[slot] || av_grid_get(db->versions, slot, KEY) != key) continue;
    if (av_grid_get(db->versions, slot, END) == 0) return slot;
  }
  av_fail("every key has a current version");
}

static void finish(Database *db, int txn, Status status) {
  db->status[txn] = status;
  for (int k = 0; k < db->keys; k++) {
    if (wrote_key(db, txn, k)) av_grid_clear(db->txns, txn, WRITES + k);
  }
  av_grid_mark(db->txns, txn, SNAPSHOT, status == COMMITTED ? "done" : "rejected");
}

// First committer wins: if another transaction has committed a newer version of a key this one
// wrote since its snapshot, abort. Otherwise end each old version and add the new one, all stamped
// with a new commit time. Return whether it committed.
static bool commit(Database *db, int txn) {
  const char *name = av_format("T%d", txn + 1);
  const int snap = db->snapshot[txn];
  for (int k = 0; k < db->keys; k++) {
    if (!wrote_key(db, txn, k)) continue;
    const int newest = current(db, k + 1);
    const int begin = av_grid_get(db->versions, newest, BEGIN);
    if (begin > snap) {
      av_notef(db->t,
               "Key %d has a version committed at %d, after %s's snapshot at %d: a concurrent transaction wrote it "
               "first, so %s aborts",
               k + 1, begin, name, snap, name);
      finish(db, txn, ABORTED);
      return false;
    }
  }
  bool wrote = false;
  for (int k = 0; k < db->keys; k++) wrote = wrote || wrote_key(db, txn, k);
  if (wrote) {
    db->clock++;
    av_set(db->t, "clock", av_int(db->clock));
    av_grid_set(db->txns, txn, COMMIT, db->clock);
    const int at = db->clock;
    av_notef(db->t,
             "%s commits at time %d: each key it wrote gets a new version from %d on, and the version it replaces "
             "ends at %d",
             name, at, at, at);
    for (int k = 0; k < db->keys; k++) {
      if (!wrote_key(db, txn, k)) continue;
      const int value = av_grid_get(db->txns, txn, WRITES + k);
      const int old = current(db, k + 1);
      av_grid_set(db->versions, old, END, db->clock);
      add_version(db, k + 1, value, db->clock);
    }
  }
  finish(db, txn, COMMITTED);
  return true;
}

// Free every old version that no running transaction can see. Later transactions see only current
// versions, so an ended version is garbage unless a running snapshot falls in its lifetime. Return
// the slots freed.
static AvInts vacuum(Database *db) {
  AvInts running = {0};
  for (int n = 0; n < db->transactions; n++) {
    if (db->status[n] == ACTIVE) av_push(&running, n);
  }
  AvInts freed = {0};
  for (int slot = 0; slot < db->slots; slot++) {
    if (!db->used[slot]) continue;
    const int end = av_grid_get(db->versions, slot, END);
    if (end == 0) continue;  // current
    const int begin = av_grid_get(db->versions, slot, BEGIN);
    bool visible = false;
    for (int k = 0; k < running.len; k++) {
      const int n = running.items[k];
      if (begin <= db->snapshot[n] && db->snapshot[n] < end) visible = true;
    }
    if (visible) continue;  // someone may still read it
    const int columns[] = {KEY, VALUE, BEGIN, END};
    for (int c = 0; c < 4; c++) {
      av_grid_clear(db->versions, slot, columns[c]);
    }
    db->used[slot] = false;
    av_push(&freed, slot + 1);
  }
  AvInts snapshots = {0};
  for (int k = 0; k < running.len; k++) av_push(&snapshots, db->snapshot[running.items[k]]);
  const char *plural = running.len > 1 ? "s" : "";
  const char *seen = running.len == 0 ? "no transaction running" : av_format("snapshot%s %s in use", plural, join(&snapshots));
  if (freed.len == 1) {
    av_notef(db->t, "Vacuum, with %s: slot %d held a version no one can see, and is free again", seen, freed.items[0]);
  } else if (freed.len > 0) {
    av_notef(db->t, "Vacuum, with %s: slots %s held versions no one can see, and are free again", seen, join(&freed));
  } else {
    av_notef(db->t, "Vacuum, with %s: every old version may still be read, so nothing is freed", seen);
  }
  return freed;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Running");
  av_legend(t, "done", "Committed");
  av_legend(t, "rejected", "Aborted");
  av_legend(t, "target", "Read");
  // Run the schedule. A step is ["begin", T], ["read", T, key], ["write", T, key, value], ["commit", T]
  // or ["vacuum"]; transactions and keys are numbered from 1.
  const AvJson *initial = av_get(input, "initial");
  Database *db = new_database(t, av_as_ints(initial), av_len(initial), (int)av_get_int(input, "slots"),
                              (int)av_get_int(input, "transactions"));
  const AvJson *schedule = av_get(input, "schedule");
  for (int s = 0; s < av_len(schedule); s++) {
    const AvJson *step = av_at(schedule, s);
    const char *kind = av_at_str(step, 0);
    if (strcmp(kind, "vacuum") == 0) {
      vacuum(db);
      continue;
    }
    const int txn = (int)av_at_int(step, 1) - 1;
    if (strcmp(kind, "begin") == 0) {
      begin(db, txn);
    } else if (strcmp(kind, "read") == 0) {
      read_key(db, txn, (int)av_at_int(step, 2));
    } else if (strcmp(kind, "write") == 0) {
      write_key(db, txn, (int)av_at_int(step, 2), (int)av_at_int(step, 3));
    } else {
      commit(db, txn);
    }
  }
}

ALGOVIZ_TOPIC("systems/mvcc", run);
