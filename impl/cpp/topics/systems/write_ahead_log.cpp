// Write-ahead logging with ARIES-style recovery, simplified: every change to a page is first described
// by a log record (its log sequence number, transaction, page, and the value before and after), and the
// log must reach disk before the page does, and before a commit returns. After a crash, recovery reads
// the log on disk three times: analysis finds the transactions that never committed, redo repeats every
// logged change the disk pages lack, and undo rolls back the uncommitted ones, logging each step.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int TXN = 0, PAGE = 1, BEFORE = 2, AFTER = 3;  // the columns of the log
constexpr int VALUE = 0, PAGE_LSN = 1;                   // the columns of the buffer and the disk
constexpr int LAST_LSN = 0;                              // the column of the transactions table
enum Kind { UPDATE, COMMIT, COMPENSATION };              // kinds of log record
const char* const FLUSHED_MARK[] = {"idle", "done", "target"};  // how a record of each kind is marked once on disk

std::vector<std::string> numbered(const std::string& prefix, int count) {
  std::vector<std::string> out;
  for (int k = 1; k <= count; k++) out.push_back(prefix + std::to_string(k));
  return out;
}

class Database {
 public:
  Database(Tracer& t, const std::vector<int>& values, int log_size)
      : t_(t),
        pages_(static_cast<int>(values.size())),
        log_(t.table("log", numbered("LSN ", 0), {"txn", "page", "before", "after"})),  // grows a row per new LSN
        buffer_(t.table("buffer", numbered("page ", pages_), {"value", "page LSN"})),  // pages in memory
        disk_(t.table("disk", numbered("page ", pages_), {"value", "page LSN"})),
        kind_(log_size + 1, UPDATE) {
    t.set("flushed to LSN", flushed_);
    for (int p = 0; p < pages_; p++) {
      disk_.set(p, VALUE, values[p]);
      disk_.set(p, PAGE_LSN, 0);
      buffer_.set(p, VALUE, values[p]);
      buffer_.set(p, PAGE_LSN, 0);
    }
  }

  // -- normal processing --------------------------------------------------------------------

  // Log the change, then make it in the page in memory, stamped with the record's LSN.
  void update(int txn, int page, int value) {
    const int before = buffer_.get(page - 1, VALUE);
    const int lsn = append(UPDATE, txn, page, before, value);
    buffer_.set(page - 1, VALUE, value);
    buffer_.set(page - 1, PAGE_LSN, lsn);
    buffer_.mark(page - 1, VALUE, "frontier");  // dirty: newer than the disk
  }

  // A transaction has committed once its commit record is on disk.
  void commit(int txn) {
    const int lsn = append(COMMIT, txn, 0, 0, 0);
    t_.note("T" + std::to_string(txn) + " commits: its commit record, LSN " + std::to_string(lsn) +
            ", must be on disk before the commit returns, so the log is flushed");
    flush(lsn);
  }

  // The buffer manager writes a page to disk, perhaps with uncommitted changes in it. The write-ahead
  // rule: first the log, up to the page's LSN.
  void write_page(int page) {
    const int page_lsn = buffer_.get(page - 1, PAGE_LSN);
    if (page_lsn > flushed_) {
      t_.note("Page " + std::to_string(page) + " holds the change of LSN " + std::to_string(page_lsn) +
              ", which is not on disk yet: the log goes first");
      flush(page_lsn);
    }
    const int value = buffer_.get(page - 1, VALUE);
    disk_.set(page - 1, VALUE, value);
    disk_.set(page - 1, PAGE_LSN, page_lsn);
    buffer_.mark(page - 1, VALUE, "idle");
  }

  // Memory is lost: the buffer and the log tail that was never flushed.
  void crash() {
    const int lost = next_lsn_ - 1 - flushed_;
    if (lost == 0) {
      t_.note("Crash: the pages in memory are lost. Every log record had reached disk");
    } else if (lost == 1) {
      t_.note("Crash: the pages in memory are lost, and so is the one log record never flushed");
    } else {
      t_.note("Crash: the pages in memory are lost, and so are the " + std::to_string(lost) +
              " log records never flushed");
    }
    for (int lsn = flushed_ + 1; lsn < next_lsn_; lsn++) {
      for (int column : {TXN, PAGE, BEFORE, AFTER}) {
        log_.clear(lsn - 1, column);
      }
      log_.mark(lsn - 1, TXN, "idle");
    }
    next_lsn_ = flushed_ + 1;  // the log goes on from the end of what is on disk
    for (int p = 0; p < pages_; p++) {
      buffer_.clear(p, VALUE);
      buffer_.clear(p, PAGE_LSN);
      buffer_.mark(p, VALUE, "idle");
    }
  }

  // -- recovery -----------------------------------------------------------------------------

  // Scan the log on disk: find each transaction's last record, and whether it committed. Return which
  // transactions are losers, that must be rolled back.
  std::vector<bool> analysis(int transactions) {
    TracedGrid table = t_.table("transactions", numbered("T", transactions), {"last LSN"});
    std::vector<bool> seen(transactions + 1, false);
    std::vector<bool> committed(transactions + 1, false);
    for (int lsn = 1; lsn <= flushed_; lsn++) {
      const int txn = log_.get(lsn - 1, TXN);
      seen[txn] = true;
      table.set(txn - 1, LAST_LSN, lsn);
      if (kind_[lsn] == COMMIT) {
        committed[txn] = true;
        table.mark(txn - 1, LAST_LSN, "done");
      }
    }
    std::vector<bool> losers(transactions + 1, false);
    std::vector<std::string> names;
    for (int txn = 1; txn <= transactions; txn++) {
      losers[txn] = seen[txn] && !committed[txn];
      if (losers[txn]) names.push_back("T" + std::to_string(txn));
    }
    for (int txn = 1; txn <= transactions; txn++) {
      if (losers[txn]) table.mark(txn - 1, LAST_LSN, "rejected");
    }
    if (names.size() == 1) {
      t_.note("Analysis: " + names[0] + " never committed, so its changes must be rolled back");
    } else if (!names.empty()) {
      std::string list;
      for (std::size_t k = 0; k < names.size(); k++) list += (k > 0 ? ", " : "") + names[k];
      t_.note("Analysis: " + list + " never committed, so their changes must be rolled back");
    } else {
      t_.note("Analysis: every transaction in the log committed, so nothing will be rolled back");
    }
    return losers;
  }

  // Repeat history: reapply every logged change, by winners and losers alike, unless the page on disk
  // already has it, which its page LSN tells.
  void redo() {
    for (int p = 0; p < pages_; p++) {
      const int value = disk_.get(p, VALUE);
      const int page_lsn = disk_.get(p, PAGE_LSN);
      buffer_.set(p, VALUE, value);
      buffer_.set(p, PAGE_LSN, page_lsn);
    }
    for (int lsn = 1; lsn <= flushed_; lsn++) {
      if (kind_[lsn] == COMMIT) continue;
      const int page = log_.get(lsn - 1, PAGE);
      const int page_lsn = buffer_.get(page - 1, PAGE_LSN);
      if (page_lsn >= lsn) {
        log_.mark(lsn - 1, TXN, "visited");
        t_.note("Page " + std::to_string(page) + " has page LSN " + std::to_string(page_lsn) + ": the change of LSN " +
                std::to_string(lsn) + " reached disk before the crash, so redo skips it");
        continue;
      }
      const int after = log_.get(lsn - 1, AFTER);
      buffer_.set(page - 1, VALUE, after);
      buffer_.set(page - 1, PAGE_LSN, lsn);
      buffer_.mark(page - 1, VALUE, "frontier");
      log_.mark(lsn - 1, TXN, "path");
    }
  }

  // Roll back the losers' changes, newest first, logging each as a compensation record.
  void undo(const std::vector<bool>& losers) {
    for (int lsn = flushed_; lsn > 0; lsn--) {
      if (kind_[lsn] != UPDATE) continue;
      const int txn = log_.get(lsn - 1, TXN);
      if (!losers[txn]) continue;
      const int page = log_.get(lsn - 1, PAGE);
      const int before = log_.get(lsn - 1, BEFORE);
      const int clr = append(COMPENSATION, txn, page, 0, before);
      buffer_.set(page - 1, VALUE, before);
      buffer_.set(page - 1, PAGE_LSN, clr);
      buffer_.mark(page - 1, VALUE, "frontier");
      log_.mark(lsn - 1, TXN, "rejected");
      t_.note("Undo LSN " + std::to_string(lsn) + ": page " + std::to_string(page) + " gets back " +
              std::to_string(before) + ", and LSN " + std::to_string(clr) +
              " records that, so a crash during recovery never undoes it twice");
    }
    if (next_lsn_ - 1 > flushed_) flush(next_lsn_ - 1);
  }

 private:
  // Add a record to the log tail in memory and return its LSN. A commit has no page, and a compensation
  // record no before value.
  int append(Kind kind, int txn, int page, int before, int after) {
    const int lsn = next_lsn_;
    next_lsn_++;
    kind_[lsn] = kind;
    if (lsn > log_.rows()) log_.add_row("LSN " + std::to_string(lsn));  // a slot freed by a crash is reused
    log_.set(lsn - 1, TXN, txn);
    if (kind != COMMIT) {
      log_.set(lsn - 1, PAGE, page);
      if (kind == UPDATE) log_.set(lsn - 1, BEFORE, before);
      log_.set(lsn - 1, AFTER, after);
    }
    log_.mark(lsn - 1, TXN, "frontier");
    return lsn;
  }

  // Write the log tail to disk, up to and including LSN `upto`.
  void flush(int upto) {
    for (int lsn = flushed_ + 1; lsn <= upto; lsn++) {
      log_.mark(lsn - 1, TXN, FLUSHED_MARK[kind_[lsn]]);
    }
    flushed_ = upto;
    t_.set("flushed to LSN", flushed_);
  }

  Tracer& t_;
  int pages_;  // pages are numbered from 1
  TracedGrid log_;
  TracedGrid buffer_;
  TracedGrid disk_;
  std::vector<Kind> kind_;  // by LSN; LSNs start at 1
  int next_lsn_ = 1;
  int flushed_ = 0;  // the log is on disk up to this LSN
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Not on disk");
  t.legend("done", "Committed");
  t.legend("path", "Redone");
  t.legend("visited", "Already on disk");
  t.legend("rejected", "Rolled back");
  t.legend("target", "Compensation");
  // Run the operations, crash, and recover. An operation is ["update", T, page, value], ["commit", T]
  // or ["write", page] (the buffer manager writes a page to disk); transactions and pages are numbered
  // from 1. The log has room for log_size records.
  Database db(t, input["values"].as_int_vector(), static_cast<int>(input["log_size"].as_int()));
  for (const Json& op : input["ops"].as_array()) {
    const std::string kind = op[0].as_string();
    const int first = static_cast<int>(op[1].as_int());
    if (kind == "update") {
      db.update(first, static_cast<int>(op[2].as_int()), static_cast<int>(op[3].as_int()));
    } else if (kind == "commit") {
      db.commit(first);
    } else {
      db.write_page(first);
    }
  }
  db.crash();
  const std::vector<bool> losers = db.analysis(static_cast<int>(input["transactions"].as_int()));
  db.redo();
  db.undo(losers);
  t.note("Recovery is complete: the pages hold every committed change and nothing else");
}

ALGOVIZ_TOPIC("systems/write-ahead-log", run)

}  // namespace
