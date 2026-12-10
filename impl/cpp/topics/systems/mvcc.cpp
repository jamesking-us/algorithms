// Multiversion concurrency control under snapshot isolation: a write never overwrites a value but adds
// a new version, stamped with the commit time from which it is valid; the version it replaces is
// stamped as ending then. A transaction reads the database as of the moment it began, its snapshot, by
// picking for each key the version whose lifetime contains that moment, so readers never wait for
// writers. Of two concurrent transactions that write the same key, the first to commit wins and the
// other aborts. Versions no running transaction can see are garbage, and vacuum frees their slots.
#include <stdexcept>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int KEY = 0, VALUE = 1, BEGIN = 2, END = 3;  // the columns of the versions table; an empty end means "still current"
constexpr int SNAPSHOT = 0, COMMIT = 1, WRITES = 2;  // the columns of the transactions table; WRITES + k - 1 holds key k
enum Status { WAITING, ACTIVE, COMMITTED, ABORTED };  // what a transaction is doing

std::vector<std::string> numbered(const std::string& prefix, int count) {
  std::vector<std::string> out;
  for (int k = 1; k <= count; k++) out.push_back(prefix + std::to_string(k));
  return out;
}

std::vector<std::string> transaction_columns(int keys) {
  std::vector<std::string> out = {"snapshot", "commit"};
  for (const std::string& key : numbered("key ", keys)) out.push_back(key);
  return out;
}

std::string join(const std::vector<int>& numbers) {
  std::string out;
  for (std::size_t k = 0; k < numbers.size(); k++) {
    if (k > 0) out += ", ";
    out += std::to_string(numbers[k]);
  }
  return out;
}

class Database {
 public:
  Database(Tracer& t, const std::vector<int>& initial, int slots, int transactions)
      : t_(t),
        keys_(static_cast<int>(initial.size())),
        versions_(t.table("versions", numbered("slot ", slots), {"key", "value", "begin", "end"})),
        txns_(t.table("transactions", numbered("T", transactions), transaction_columns(keys_))),
        used_(slots, false),
        status_(transactions, WAITING),
        snapshot_(transactions, 0),
        writes_(transactions, std::vector<bool>(keys_, false)) {
    t.set("clock", clock_);
    for (int k = 0; k < keys_; k++) {  // the initial data was committed at time 0
      add_version(k + 1, initial[k], 0);
    }
  }

  // The snapshot is the time of the last commit: the transaction sees everything committed by then.
  void begin(int txn) {
    status_[txn] = ACTIVE;
    snapshot_[txn] = clock_;
    txns_.set(txn, SNAPSHOT, clock_);
    txns_.mark(txn, SNAPSHOT, "frontier");
  }

  // The value of key as of the transaction's snapshot, or of its own write if it has made one.
  int read(int txn, int key) {
    const std::string name = "T" + std::to_string(txn + 1);
    if (writes_[txn][key - 1]) {
      const int value = txns_.get(txn, WRITES + key - 1);
      t_.note(name + " reads key " + std::to_string(key) + " = " + std::to_string(value) +
              ": its own write, which no one else can see yet");
      return value;
    }
    const int snap = snapshot_[txn];
    for (int slot = 0; slot < static_cast<int>(used_.size()); slot++) {
      if (!used_[slot] || versions_.get(slot, KEY) != key) continue;
      const int begin = versions_.get(slot, BEGIN);
      const int end = versions_.get(slot, END);  // 0 if empty: no end yet
      if (begin <= snap && (end == 0 || snap < end)) {
        const int value = versions_.get(slot, VALUE);
        versions_.mark(slot, VALUE, "target");
        const std::string lifetime = end > 0 ? "[" + std::to_string(begin) + ", " + std::to_string(end) + ")"
                                             : "from " + std::to_string(begin) + " on";
        t_.note(name + " reads key " + std::to_string(key) + " = " + std::to_string(value) + ": the version in slot " +
                std::to_string(slot + 1) + ", valid " + lifetime + ", contains its snapshot time " +
                std::to_string(snap));
        versions_.mark(slot, VALUE, "idle");
        return value;
      }
    }
    throw std::logic_error("every key has a version visible to every snapshot");
  }

  // Keep the write with the transaction until it commits; no one else can see it.
  void write(int txn, int key, int value) {
    writes_[txn][key - 1] = true;
    txns_.set(txn, WRITES + key - 1, value);
  }

  // First committer wins: if another transaction has committed a newer version of a key this one
  // wrote since its snapshot, abort. Otherwise end each old version and add the new one, all stamped
  // with a new commit time. Return whether it committed.
  bool commit(int txn) {
    const std::string name = "T" + std::to_string(txn + 1);
    const int snap = snapshot_[txn];
    for (int k = 0; k < keys_; k++) {
      if (!writes_[txn][k]) continue;
      const int newest = current(k + 1);
      const int begin = versions_.get(newest, BEGIN);
      if (begin > snap) {
        t_.note("Key " + std::to_string(k + 1) + " has a version committed at " + std::to_string(begin) + ", after " +
                name + "'s snapshot at " + std::to_string(snap) + ": a concurrent transaction wrote it first, so " +
                name + " aborts");
        finish(txn, ABORTED);
        return false;
      }
    }
    bool wrote = false;
    for (int k = 0; k < keys_; k++) wrote = wrote || writes_[txn][k];
    if (wrote) {
      clock_++;
      t_.set("clock", clock_);
      txns_.set(txn, COMMIT, clock_);
      const std::string at = std::to_string(clock_);
      t_.note(name + " commits at time " + at + ": each key it wrote gets a new version from " + at +
              " on, and the version it replaces ends at " + at);
      for (int k = 0; k < keys_; k++) {
        if (!writes_[txn][k]) continue;
        const int value = txns_.get(txn, WRITES + k);
        const int old = current(k + 1);
        versions_.set(old, END, clock_);
        add_version(k + 1, value, clock_);
      }
    }
    finish(txn, COMMITTED);
    return true;
  }

  // Free every old version that no running transaction can see. Later transactions see only current
  // versions, so an ended version is garbage unless a running snapshot falls in its lifetime. Return
  // the slots freed.
  std::vector<int> vacuum() {
    std::vector<int> running;
    for (int n = 0; n < static_cast<int>(status_.size()); n++) {
      if (status_[n] == ACTIVE) running.push_back(n);
    }
    std::vector<int> freed;
    for (int slot = 0; slot < static_cast<int>(used_.size()); slot++) {
      if (!used_[slot]) continue;
      const int end = versions_.get(slot, END);
      if (end == 0) continue;  // current
      const int begin = versions_.get(slot, BEGIN);
      bool visible = false;
      for (int n : running) {
        if (begin <= snapshot_[n] && snapshot_[n] < end) visible = true;
      }
      if (visible) continue;  // someone may still read it
      for (int column : {KEY, VALUE, BEGIN, END}) {
        versions_.clear(slot, column);
      }
      used_[slot] = false;
      freed.push_back(slot + 1);
    }
    std::vector<int> snapshots;
    for (int n : running) snapshots.push_back(snapshot_[n]);
    const std::string plural = running.size() > 1 ? "s" : "";
    const std::string seen = running.empty() ? "no transaction running"
                                             : "snapshot" + plural + " " + join(snapshots) + " in use";
    if (freed.size() == 1) {
      t_.note("Vacuum, with " + seen + ": slot " + std::to_string(freed[0]) +
              " held a version no one can see, and is free again");
    } else if (!freed.empty()) {
      t_.note("Vacuum, with " + seen + ": slots " + join(freed) +
              " held versions no one can see, and are free again");
    } else {
      t_.note("Vacuum, with " + seen + ": every old version may still be read, so nothing is freed");
    }
    return freed;
  }

 private:
  // Put a new version in the first free slot. It has no end: it is current.
  void add_version(int key, int value, int begin) {
    int slot = 0;
    while (used_[slot]) slot++;
    used_[slot] = true;
    versions_.set(slot, KEY, key);
    versions_.set(slot, VALUE, value);
    versions_.set(slot, BEGIN, begin);
  }

  // The slot of the key's newest committed version, the one with no end.
  int current(int key) {
    for (int slot = 0; slot < static_cast<int>(used_.size()); slot++) {
      if (!used_[slot] || versions_.get(slot, KEY) != key) continue;
      if (versions_.get(slot, END) == 0) return slot;
    }
    throw std::logic_error("every key has a current version");
  }

  void finish(int txn, Status status) {
    status_[txn] = status;
    for (int k = 0; k < keys_; k++) {
      if (writes_[txn][k]) txns_.clear(txn, WRITES + k);
    }
    txns_.mark(txn, SNAPSHOT, status == COMMITTED ? "done" : "rejected");
  }

  Tracer& t_;
  int keys_;  // keys are numbered from 1
  TracedGrid versions_;
  TracedGrid txns_;
  std::vector<bool> used_;
  std::vector<Status> status_;
  std::vector<int> snapshot_;
  std::vector<std::vector<bool>> writes_;  // which keys each has written
  int clock_ = 0;                          // the time of the last commit
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Running");
  t.legend("done", "Committed");
  t.legend("rejected", "Aborted");
  t.legend("target", "Read");
  // Run the schedule. A step is ["begin", T], ["read", T, key], ["write", T, key, value], ["commit", T]
  // or ["vacuum"]; transactions and keys are numbered from 1.
  Database db(t, input["initial"].as_int_vector(), static_cast<int>(input["slots"].as_int()),
              static_cast<int>(input["transactions"].as_int()));
  for (const Json& step : input["schedule"].as_array()) {
    const std::string kind = step[0].as_string();
    if (kind == "vacuum") {
      db.vacuum();
      continue;
    }
    const int txn = static_cast<int>(step[1].as_int()) - 1;
    if (kind == "begin") {
      db.begin(txn);
    } else if (kind == "read") {
      db.read(txn, static_cast<int>(step[2].as_int()));
    } else if (kind == "write") {
      db.write(txn, static_cast<int>(step[2].as_int()), static_cast<int>(step[3].as_int()));
    } else {
      db.commit(txn);
    }
  }
}

ALGOVIZ_TOPIC("systems/mvcc", run)

}  // namespace
