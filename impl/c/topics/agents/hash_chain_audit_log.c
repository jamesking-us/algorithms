// Tamper-evident audit log: every record stores the hash of the record before it, and its own hash covers
// that stored hash together with its content. Changing an old record changes its hash, which breaks the
// link from the next record, so checking the chain from the start finds the first record that cannot be
// trusted. The last hash, kept somewhere the log's writer cannot reach, vouches for the whole log.
#include <stdint.h>

#include "algoviz/topic.h"

enum { PREVIOUS = 0, CONTENT = 1, HASH = 2 };  // the columns of the log
static const uint32_t GENESIS = 0;             // what the first record stores as its previous hash

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
static uint32_t fnv1a(const char *text) {
  uint32_t h = 2166136261u;
  for (const unsigned char *ch = (const unsigned char *)text; *ch; ch++) {
    h ^= *ch;
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// Fold a 32-bit hash to 16 bits by xoring its two halves, so that it fits in a cell of the table.
static uint32_t fold16(uint32_t h) { return (h >> 16) ^ (h % 65536); }

// A 16-bit hash as four hexadecimal digits.
static const char *hex4(uint32_t h) {
  static const char digits[] = "0123456789abcdef";
  char *out = AV_NEW(char, 5);
  int k = 0;
  for (int shift = 12; shift >= 0; shift -= 4) out[k++] = digits[(h >> shift) % 16];
  return out;
}

// A record's hash covers the previous record's hash and its own content.
static uint32_t record_hash(uint32_t previous, const char *content) {
  return fold16(fnv1a(av_format("%s|%s", hex4(previous), content)));
}

typedef AV_VEC(uint32_t) Hashes;

typedef struct {
  AvGrid *table;
  Hashes previous;  // what each row stores, column by column
  AvStrs content;
  Hashes hash;
} AuditLog;

static AuditLog new_log(AvTracer *t) {
  static const char *const no_rows[1] = {NULL};
  static const char *const columns[] = {"previous hash", "record", "hash"};
  return (AuditLog){.table = av_table(t, "log", no_rows, 0, columns, 3)};  // grows a row per record
}

// Add a record that points back at the current last record. Return the new head hash.
static uint32_t append(AuditLog *log, const char *content) {
  const uint32_t previous = log->hash.len == 0 ? GENESIS : av_last(&log->hash);
  const uint32_t h = record_hash(previous, content);
  const int row = av_grid_add_row(log->table, av_format("%d", log->hash.len + 1));
  av_grid_set_text(log->table, row, PREVIOUS, hex4(previous));
  av_grid_set_text(log->table, row, CONTENT, content);
  av_grid_set_text(log->table, row, HASH, hex4(h));
  av_push(&log->previous, previous);
  av_push(&log->content, content);
  av_push(&log->hash, h);
  return h;
}

// Someone with write access changes the content of one record, and then recomputes the hashes of
// `rehash` records from there on, to cover the change.
static void tamper(AuditLog *log, int row, const char *content, int rehash) {
  if (row < 0 || row >= log->hash.len) av_fail("no record %d to tamper with", row);
  log->content.items[row] = content;
  av_grid_set_text(log->table, row, CONTENT, content);
  av_grid_mark(log->table, row, CONTENT, "pivot");
  for (int r = row; r < row + rehash && r < log->hash.len; r++) {
    if (r > row) {
      log->previous.items[r] = log->hash.items[r - 1];
      av_grid_set_text(log->table, r, PREVIOUS, hex4(log->previous.items[r]));
      av_grid_mark(log->table, r, PREVIOUS, "pivot");
    }
    log->hash.items[r] = record_hash(log->previous.items[r], log->content.items[r]);
    av_grid_set_text(log->table, r, HASH, hex4(log->hash.items[r]));
    av_grid_mark(log->table, r, HASH, "pivot");
  }
}

// Nothing from the first bad record on can be trusted.
static int distrust(AuditLog *log, int first) {
  for (int row = first; row < log->hash.len; row++) {
    av_grid_mark(log->table, row, PREVIOUS, "rejected");
    av_grid_mark(log->table, row, CONTENT, "rejected");
    av_grid_mark(log->table, row, HASH, "rejected");
  }
  return first;
}

// Walk the chain from the first record. Return the row of the first record that cannot be trusted, or
// the number of records if the chain is whole.
static int verify(AuditLog *log, AvTracer *t) {
  uint32_t expected = GENESIS;  // the hash the next record must point back to
  for (int row = 0; row < log->hash.len; row++) {
    av_grid_mark(log->table, row, PREVIOUS, "active");
    if (log->previous.items[row] != expected) {
      av_notef(t, "Record %d points back at %s, but record %d now hashes to %s: record %d was changed after record %d "
                  "was written",
               row + 1, hex4(log->previous.items[row]), row, hex4(expected), row, row + 1);
      return distrust(log, row - 1);
    }
    av_grid_mark(log->table, row, HASH, "active");
    const uint32_t computed = record_hash(log->previous.items[row], log->content.items[row]);
    if (computed != log->hash.items[row]) {
      av_notef(t, "Record %d hashes to %s, not the %s stored with it: its content was changed", row + 1, hex4(computed),
               hex4(log->hash.items[row]));
      return distrust(log, row);
    }
    av_grid_mark(log->table, row, PREVIOUS, "done");
    av_grid_mark(log->table, row, CONTENT, "done");
    av_grid_mark(log->table, row, HASH, "done");
    expected = log->hash.items[row];
  }
  return log->hash.len;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Verified");
  av_legend(t, "rejected", "Not trusted");
  av_legend(t, "pivot", "Changed");
  AuditLog log = new_log(t);
  uint32_t head = GENESIS;
  const AvJson *records_list = av_get(input, "records");
  for (int k = 0; k < av_len(records_list); k++) head = append(&log, av_at_str(records_list, k));
  av_set(t, "head hash, kept elsewhere", av_str(hex4(head)));
  const int records = log.hash.len;
  int changed = records;  // the row that was changed, if any
  if (av_has(input, "tamper")) {
    const AvJson *change = av_get(input, "tamper");
    changed = (int)av_get_int(change, "row");
    tamper(&log, changed, av_get_str(change, "content"), (int)av_get_int(change, "rehash"));
  }
  const int good = verify(&log, t);
  if (good < records && good > changed) {
    av_notef(t,
             "The chain breaks at record %d, but the change was made in record %d: recomputing the hashes after it "
             "moved the break later and did not remove it",
             good + 1, changed + 1);
  } else if (good == 0) {
    av_notef(t, "The first record was changed, so none of the %d records can be trusted", records);
  } else if (good < records) {
    av_notef(t, "Records 1 to %d are intact; records %d to %d cannot be trusted", good, good + 1, records);
  } else if (av_last(&log.hash) != head) {
    av_set(t, "head hash now", av_str(hex4(av_last(&log.hash))));
    av_grid_mark(log.table, records - 1, HASH, "rejected");
    av_notef(t,
             "Every link checks out, but the last hash is %s, not the %s kept elsewhere: the chain was rewritten from "
             "the change to the end",
             hex4(av_last(&log.hash)), hex4(head));
  } else {
    av_notef(t, "All %d records verify, and the last hash matches the copy kept elsewhere", records);
  }
}

ALGOVIZ_TOPIC("agents/hash-chain-audit-log", run);
