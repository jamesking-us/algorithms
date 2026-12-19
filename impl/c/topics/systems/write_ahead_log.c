// Write-ahead logging with ARIES-style recovery, simplified: every change to a page is first described
// by a log record (its log sequence number, transaction, page, and the value before and after), and the
// log must reach disk before the page does, and before a commit returns. After a crash, recovery reads
// the log on disk three times: analysis finds the transactions that never committed, redo repeats every
// logged change the disk pages lack, and undo rolls back the uncommitted ones, logging each step.
#include "algoviz/topic.h"

enum { TXN = 0, PAGE = 1, BEFORE = 2, AFTER = 3 };  // the columns of the log
enum { VALUE = 0, PAGE_LSN = 1 };                   // the columns of the buffer and the disk
enum { LAST_LSN = 0 };                              // the column of the transactions table
typedef enum { UPDATE, COMMIT, COMPENSATION } Kind;  // kinds of log record
static const char *const flushed_mark[] = {"idle", "done", "target"};  // how a record of each kind is marked once on disk

static const char **numbered(const char *prefix, int count) {
  const char **out = AV_NEW(const char *, count > 0 ? count : 1);
  for (int k = 1; k <= count; k++) out[k - 1] = av_format("%s%d", prefix, k);
  return out;
}

typedef struct {
  AvTracer *t;
  int pages;  // pages are numbered from 1
  AvGrid *log;
  AvGrid *buffer;
  AvGrid *disk;
  Kind *kind;  // by LSN; LSNs start at 1
  int log_size;
  int next_lsn;
  int flushed;  // the log is on disk up to this LSN
} Database;

static Database *new_database(AvTracer *t, const int *values, int n, int log_size) {
  Database *db = AV_NEW(Database, 1);
  db->t = t;
  db->pages = n;
  const char *log_columns[] = {"txn", "page", "before", "after"};
  db->log = av_table(t, "log", numbered("LSN ", 0), 0, log_columns, 4);  // grows a row per new LSN
  const char *page_columns[] = {"value", "page LSN"};
  db->buffer = av_table(t, "buffer", numbered("page ", n), n, page_columns, 2);  // pages in memory
  db->disk = av_table(t, "disk", numbered("page ", n), n, page_columns, 2);
  db->log_size = log_size;
  db->kind = AV_NEW(Kind, log_size + 1);  // zeroed: UPDATE
  db->next_lsn = 1;
  av_set(t, "flushed to LSN", av_int(db->flushed));
  for (int p = 0; p < n; p++) {
    av_grid_set(db->disk, p, VALUE, values[p]);
    av_grid_set(db->disk, p, PAGE_LSN, 0);
    av_grid_set(db->buffer, p, VALUE, values[p]);
    av_grid_set(db->buffer, p, PAGE_LSN, 0);
  }
  return db;
}

// Add a record to the log tail in memory and return its LSN. A commit has no page, and a compensation
// record no before value.
static int append(Database *db, Kind kind, int txn, int page, int before, int after) {
  const int lsn = db->next_lsn;
  db->next_lsn++;
  if (lsn > db->log_size) av_fail("the log has room for %d records", db->log_size);
  db->kind[lsn] = kind;
  if (lsn > av_grid_rows(db->log)) av_grid_add_row(db->log, av_format("LSN %d", lsn));  // a slot freed by a crash is reused
  av_grid_set(db->log, lsn - 1, TXN, txn);
  if (kind != COMMIT) {
    av_grid_set(db->log, lsn - 1, PAGE, page);
    if (kind == UPDATE) av_grid_set(db->log, lsn - 1, BEFORE, before);
    av_grid_set(db->log, lsn - 1, AFTER, after);
  }
  av_grid_mark(db->log, lsn - 1, TXN, "frontier");
  return lsn;
}

// Write the log tail to disk, up to and including LSN `upto`.
static void flush_log(Database *db, int upto) {
  for (int lsn = db->flushed + 1; lsn <= upto; lsn++) {
    av_grid_mark(db->log, lsn - 1, TXN, flushed_mark[db->kind[lsn]]);
  }
  db->flushed = upto;
  av_set(db->t, "flushed to LSN", av_int(db->flushed));
}

// -- normal processing --------------------------------------------------------------------

// Log the change, then make it in the page in memory, stamped with the record's LSN.
static void update(Database *db, int txn, int page, int value) {
  const int before = av_grid_get(db->buffer, page - 1, VALUE);
  const int lsn = append(db, UPDATE, txn, page, before, value);
  av_grid_set(db->buffer, page - 1, VALUE, value);
  av_grid_set(db->buffer, page - 1, PAGE_LSN, lsn);
  av_grid_mark(db->buffer, page - 1, VALUE, "frontier");  // dirty: newer than the disk
}

// A transaction has committed once its commit record is on disk.
static void commit(Database *db, int txn) {
  const int lsn = append(db, COMMIT, txn, 0, 0, 0);
  av_notef(db->t, "T%d commits: its commit record, LSN %d, must be on disk before the commit returns, so the log is flushed",
           txn, lsn);
  flush_log(db, lsn);
}

// The buffer manager writes a page to disk, perhaps with uncommitted changes in it. The write-ahead
// rule: first the log, up to the page's LSN.
static void write_page(Database *db, int page) {
  const int page_lsn = av_grid_get(db->buffer, page - 1, PAGE_LSN);
  if (page_lsn > db->flushed) {
    av_notef(db->t, "Page %d holds the change of LSN %d, which is not on disk yet: the log goes first", page, page_lsn);
    flush_log(db, page_lsn);
  }
  const int value = av_grid_get(db->buffer, page - 1, VALUE);
  av_grid_set(db->disk, page - 1, VALUE, value);
  av_grid_set(db->disk, page - 1, PAGE_LSN, page_lsn);
  av_grid_mark(db->buffer, page - 1, VALUE, "idle");
}

// Memory is lost: the buffer and the log tail that was never flushed.
static void crash(Database *db) {
  const int lost = db->next_lsn - 1 - db->flushed;
  if (lost == 0) {
    av_note(db->t, "Crash: the pages in memory are lost. Every log record had reached disk");
  } else if (lost == 1) {
    av_note(db->t, "Crash: the pages in memory are lost, and so is the one log record never flushed");
  } else {
    av_notef(db->t, "Crash: the pages in memory are lost, and so are the %d log records never flushed", lost);
  }
  for (int lsn = db->flushed + 1; lsn < db->next_lsn; lsn++) {
    const int columns[] = {TXN, PAGE, BEFORE, AFTER};
    for (int k = 0; k < 4; k++) {
      av_grid_clear(db->log, lsn - 1, columns[k]);
    }
    av_grid_mark(db->log, lsn - 1, TXN, "idle");
  }
  db->next_lsn = db->flushed + 1;  // the log goes on from the end of what is on disk
  for (int p = 0; p < db->pages; p++) {
    av_grid_clear(db->buffer, p, VALUE);
    av_grid_clear(db->buffer, p, PAGE_LSN);
    av_grid_mark(db->buffer, p, VALUE, "idle");
  }
}

// -- recovery -----------------------------------------------------------------------------

// Scan the log on disk: find each transaction's last record, and whether it committed. Return which
// transactions are losers, that must be rolled back.
static bool *analysis(Database *db, int transactions) {
  const char *last_column[] = {"last LSN"};
  AvGrid *table = av_table(db->t, "transactions", numbered("T", transactions), transactions, last_column, 1);
  bool *seen = AV_NEW(bool, transactions + 1);
  bool *committed = AV_NEW(bool, transactions + 1);
  for (int lsn = 1; lsn <= db->flushed; lsn++) {
    const int txn = av_grid_get(db->log, lsn - 1, TXN);
    seen[txn] = true;
    av_grid_set(table, txn - 1, LAST_LSN, lsn);
    if (db->kind[lsn] == COMMIT) {
      committed[txn] = true;
      av_grid_mark(table, txn - 1, LAST_LSN, "done");
    }
  }
  bool *losers = AV_NEW(bool, transactions + 1);
  AvStrs names = {0};
  for (int txn = 1; txn <= transactions; txn++) {
    losers[txn] = seen[txn] && !committed[txn];
    if (losers[txn]) av_push(&names, av_format("T%d", txn));
  }
  for (int txn = 1; txn <= transactions; txn++) {
    if (losers[txn]) av_grid_mark(table, txn - 1, LAST_LSN, "rejected");
  }
  if (names.len == 1) {
    av_notef(db->t, "Analysis: %s never committed, so its changes must be rolled back", names.items[0]);
  } else if (names.len > 0) {
    const char *list = "";
    for (int k = 0; k < names.len; k++) list = av_format("%s%s%s", list, k > 0 ? ", " : "", names.items[k]);
    av_notef(db->t, "Analysis: %s never committed, so their changes must be rolled back", list);
  } else {
    av_note(db->t, "Analysis: every transaction in the log committed, so nothing will be rolled back");
  }
  return losers;
}

// Repeat history: reapply every logged change, by winners and losers alike, unless the page on disk
// already has it, which its page LSN tells.
static void redo(Database *db) {
  for (int p = 0; p < db->pages; p++) {
    const int value = av_grid_get(db->disk, p, VALUE);
    const int page_lsn = av_grid_get(db->disk, p, PAGE_LSN);
    av_grid_set(db->buffer, p, VALUE, value);
    av_grid_set(db->buffer, p, PAGE_LSN, page_lsn);
  }
  for (int lsn = 1; lsn <= db->flushed; lsn++) {
    if (db->kind[lsn] == COMMIT) continue;
    const int page = av_grid_get(db->log, lsn - 1, PAGE);
    const int page_lsn = av_grid_get(db->buffer, page - 1, PAGE_LSN);
    if (page_lsn >= lsn) {
      av_grid_mark(db->log, lsn - 1, TXN, "visited");
      av_notef(db->t, "Page %d has page LSN %d: the change of LSN %d reached disk before the crash, so redo skips it",
               page, page_lsn, lsn);
      continue;
    }
    const int after = av_grid_get(db->log, lsn - 1, AFTER);
    av_grid_set(db->buffer, page - 1, VALUE, after);
    av_grid_set(db->buffer, page - 1, PAGE_LSN, lsn);
    av_grid_mark(db->buffer, page - 1, VALUE, "frontier");
    av_grid_mark(db->log, lsn - 1, TXN, "path");
  }
}

// Roll back the losers' changes, newest first, logging each as a compensation record.
static void undo(Database *db, const bool *losers) {
  for (int lsn = db->flushed; lsn > 0; lsn--) {
    if (db->kind[lsn] != UPDATE) continue;
    const int txn = av_grid_get(db->log, lsn - 1, TXN);
    if (!losers[txn]) continue;
    const int page = av_grid_get(db->log, lsn - 1, PAGE);
    const int before = av_grid_get(db->log, lsn - 1, BEFORE);
    const int clr = append(db, COMPENSATION, txn, page, 0, before);
    av_grid_set(db->buffer, page - 1, VALUE, before);
    av_grid_set(db->buffer, page - 1, PAGE_LSN, clr);
    av_grid_mark(db->buffer, page - 1, VALUE, "frontier");
    av_grid_mark(db->log, lsn - 1, TXN, "rejected");
    av_notef(db->t,
             "Undo LSN %d: page %d gets back %d, and LSN %d records that, so a crash during recovery never undoes it "
             "twice",
             lsn, page, before, clr);
  }
  if (db->next_lsn - 1 > db->flushed) flush_log(db, db->next_lsn - 1);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Not on disk");
  av_legend(t, "done", "Committed");
  av_legend(t, "path", "Redone");
  av_legend(t, "visited", "Already on disk");
  av_legend(t, "rejected", "Rolled back");
  av_legend(t, "target", "Compensation");
  // Run the operations, crash, and recover. An operation is ["update", T, page, value], ["commit", T]
  // or ["write", page] (the buffer manager writes a page to disk); transactions and pages are numbered
  // from 1. The log has room for log_size records.
  const AvJson *values = av_get(input, "values");
  Database *db = new_database(t, av_as_ints(values), av_len(values), (int)av_get_int(input, "log_size"));
  const AvJson *ops = av_get(input, "ops");
  for (int k = 0; k < av_len(ops); k++) {
    const AvJson *op = av_at(ops, k);
    const char *kind = av_at_str(op, 0);
    const int first = (int)av_at_int(op, 1);
    if (strcmp(kind, "update") == 0) {
      update(db, first, (int)av_at_int(op, 2), (int)av_at_int(op, 3));
    } else if (strcmp(kind, "commit") == 0) {
      commit(db, first);
    } else {
      write_page(db, first);
    }
  }
  crash(db);
  const bool *losers = analysis(db, (int)av_get_int(input, "transactions"));
  redo(db);
  undo(db, losers);
  av_note(t, "Recovery is complete: the pages hold every committed change and nothing else");
}

ALGOVIZ_TOPIC("systems/write-ahead-log", run);
