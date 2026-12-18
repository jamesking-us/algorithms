// Idempotency keys: a client that gets no reply cannot tell whether its request was lost or only the
// answer, so it sends the request again. A server that keeps a table of keys looks the key up first: a
// key it has seen is answered from the stored result, and the side effect is not repeated. A key that is
// still being worked on makes the duplicate wait, a key reused with other arguments is refused, and a key
// that has expired is a new request again. The client and its lost replies are a script.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int TIME = 0, KEY = 1, SERVER = 2, REPLY = 3;  // the columns of the client's attempts
const int AMOUNT = 0, RECEIPT = 1, EXPIRES = 2;      // the columns of the server's key table
const int PAID = 0, AT = 1, NUMBER = 2;              // the columns of the ledger

struct Handled {
  std::string did;  // what the server did: "act", "same", "wait" or "clash"
  int receipt;      // 0 if refused
  int reply_time;
};

bool contains(const std::vector<int>& list, int value) {
  return std::find(list.begin(), list.end(), value) != list.end();
}

// A payment service: every charge it performs is a row of the ledger.
class Server {
 public:
  // A charge takes `work`; a key is remembered for `ttl` after its charge is finished.
  Server(TracedGrid& keys, TracedGrid& ledger, Tracer& t, int work, int ttl)
      : keys_(keys), ledger_(ledger), t_(t), work_(work), ttl_(ttl) {}

  const std::vector<int>& charges() const { return charges_; }  // the operation behind each row of the ledger

  // Serve one request.
  Handled handle(int now, int op, const std::string& key, int amount) {
    if (key.empty()) {  // no key: every request is new
      const int receipt = charge(now, op, amount);
      return {"act", receipt, now + work_};
    }
    const int found = find(key, now);
    if (found < 0) {
      const int receipt = charge(now, op, amount);
      const int row = keys_.add_row(key);
      names_.push_back(key);
      amounts_.push_back(amount);
      receipts_.push_back(receipt);
      finished_.push_back(now + work_);
      live_.push_back(true);
      keys_.set(row, AMOUNT, amount);
      keys_.set(row, RECEIPT, receipt);
      keys_.set(row, EXPIRES, now + work_ + ttl_);
      return {"act", receipt, now + work_};
    }
    const std::size_t row = static_cast<std::size_t>(found);
    keys_.get(found, AMOUNT);
    if (amounts_[row] != amount) {  // the same key for a different request: a client bug
      t_.note("Key " + key + " was first used to pay " + std::to_string(amounts_[row]) + ", not " +
              std::to_string(amount) + ": the server refuses a key reused for a different request");
      return {"clash", 0, now};
    }
    keys_.get(found, RECEIPT);
    if (now < finished_[row]) {  // the first request is still running
      t_.note("Key " + key + " is still being worked on: the duplicate waits until time " +
              std::to_string(finished_[row]) + " and gets the first request's result");
      return {"wait", receipts_[row], finished_[row]};
    }
    return {"same", receipts_[row], now};
  }

 private:
  // The row of a key that is still remembered, or -1. Keys past their time are forgotten first.
  int find(const std::string& key, int now) {
    int found = -1;
    for (std::size_t row = 0; row < names_.size(); row++) {
      if (!live_[row]) continue;
      if (finished_[row] + ttl_ <= now) {
        live_[row] = false;
        keys_.set_text(static_cast<int>(row), EXPIRES, "gone");
      } else if (names_[row] == key) {
        found = static_cast<int>(row);
      }
    }
    return found;
  }

  // The side effect: take the money and write it in the ledger. Return the receipt number.
  int charge(int now, int op, int amount) {
    const int receipt = 101 + static_cast<int>(charges_.size());
    const int row = ledger_.add_row("op " + std::to_string(op));
    ledger_.set(row, PAID, amount);
    ledger_.set(row, AT, now);
    ledger_.set(row, NUMBER, receipt);
    const bool repeated = contains(charges_, op);
    charges_.push_back(op);
    charged_ += amount;
    t_.set("charged in total", charged_);
    if (repeated) {
      for (int column = 0; column <= NUMBER; column++) ledger_.mark(row, column, "rejected");
      t_.note("Operation " + std::to_string(op) +
              " has been charged a second time: the server could not know this request was a retry");
    }
    return receipt;
  }

  TracedGrid& keys_;
  TracedGrid& ledger_;
  Tracer& t_;
  int work_;
  int ttl_;
  std::vector<std::string> names_;  // one entry per row of the key table
  std::vector<int> amounts_;
  std::vector<int> receipts_;
  std::vector<int> finished_;  // when the charge is done and its result stored
  std::vector<bool> live_;     // false once the key has expired
  std::vector<int> charges_;
  int charged_ = 0;
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "Charged");
  t.legend("visited", "Answered from the key table");
  t.legend("frontier", "Reply lost");
  t.legend("target", "Refused");
  t.legend("rejected", "Charged twice");
  TracedGrid attempts = t.table("attempts", {}, {"time", "key", "server", "reply"});
  TracedGrid keys = t.table("key table", {}, {"amount", "receipt", "expires"});
  TracedGrid ledger = t.table("ledger", {}, {"amount", "time", "receipt"});
  Server server(keys, ledger, t, static_cast<int>(input["work"].as_int()), static_cast<int>(input["ttl"].as_int()));
  t.set("charged in total", 0);
  for (const Json& attempt : input["attempts"].as_array()) {
    const int now = static_cast<int>(attempt["time"].as_int());
    const int op = static_cast<int>(attempt["op"].as_int());
    const int amount = static_cast<int>(attempt["amount"].as_int());
    const std::string key = attempt["key"].as_string();
    t.set("time", now);
    const int row = attempts.add_row("op " + std::to_string(op) + ": pay " + std::to_string(amount));
    attempts.set(row, TIME, now);
    attempts.set_text(row, KEY, key.empty() ? "-" : key);
    const Handled handled = server.handle(now, op, key, amount);
    attempts.set_text(row, SERVER, handled.did);
    attempts.mark(row, SERVER, handled.did == "act" ? "done" : handled.did == "clash" ? "target" : "visited");
    if (handled.did == "clash") {
      attempts.set_text(row, REPLY, "err");
      attempts.mark(row, REPLY, "target");
    } else if (attempt["lost"].as_bool()) {
      attempts.set_text(row, REPLY, "lost");
      attempts.mark(row, REPLY, "frontier");
    } else {
      attempts.set(row, REPLY, handled.receipt);
    }
  }
  std::vector<int> ops;
  std::vector<int> twice;
  for (int op : server.charges()) {
    if (!contains(ops, op)) {
      ops.push_back(op);
    } else if (!contains(twice, op)) {
      twice.push_back(op);
    }
  }
  const std::string summary = std::to_string(server.charges().size()) + " charges for " + std::to_string(ops.size()) +
                              (ops.size() == 1 ? " operation" : " operations");
  if (twice.empty()) {
    t.note(summary + ": every operation was paid exactly once");
    return;
  }
  std::string names;
  for (std::size_t i = 0; i < twice.size(); i++) {
    if (i > 0) names += ", ";
    names += "op " + std::to_string(twice[i]);
  }
  t.note(summary + ": " + names + " paid more than once");
}

ALGOVIZ_TOPIC("agents/idempotency-keys", run)

}  // namespace
