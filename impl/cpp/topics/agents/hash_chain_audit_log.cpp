// Tamper-evident audit log: every record stores the hash of the record before it, and its own hash covers
// that stored hash together with its content. Changing an old record changes its hash, which breaks the
// link from the next record, so checking the chain from the start finds the first record that cannot be
// trusted. The last hash, kept somewhere the log's writer cannot reach, vouches for the whole log.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int PREVIOUS = 0;  // the columns of the log
constexpr int CONTENT = 1;
constexpr int HASH = 2;
constexpr std::uint32_t GENESIS = 0;  // what the first record stores as its previous hash

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (const char ch : text) {
    h ^= static_cast<unsigned char>(ch);
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// Fold a 32-bit hash to 16 bits by xoring its two halves, so that it fits in a cell of the table.
std::uint32_t fold16(std::uint32_t h) { return (h >> 16) ^ (h % 65536); }

// A 16-bit hash as four hexadecimal digits.
std::string hex4(std::uint32_t h) {
  const std::string digits = "0123456789abcdef";
  std::string out;
  for (int shift = 12; shift >= 0; shift -= 4) out += digits[(h >> shift) % 16];
  return out;
}

// A record's hash covers the previous record's hash and its own content.
std::uint32_t record_hash(std::uint32_t previous, const std::string& content) {
  return fold16(fnv1a(hex4(previous) + "|" + content));
}

class AuditLog {
 public:
  explicit AuditLog(Tracer& t)
      : table_(t.table("log", std::vector<std::string>{}, {"previous hash", "record", "hash"})) {}  // grows a row per record

  int size() const { return static_cast<int>(hash_.size()); }
  std::uint32_t head() const { return hash_.back(); }
  TracedGrid& table() { return table_; }

  // Add a record that points back at the current last record. Return the new head hash.
  std::uint32_t append(const std::string& content) {
    const std::uint32_t previous = hash_.empty() ? GENESIS : hash_.back();
    const std::uint32_t h = record_hash(previous, content);
    const int row = table_.add_row(std::to_string(hash_.size() + 1));
    table_.set_text(row, PREVIOUS, hex4(previous));
    table_.set_text(row, CONTENT, content);
    table_.set_text(row, HASH, hex4(h));
    previous_.push_back(previous);
    content_.push_back(content);
    hash_.push_back(h);
    return h;
  }

  // Someone with write access changes the content of one record, and then recomputes the hashes of
  // `rehash` records from there on, to cover the change.
  void tamper(int row, const std::string& content, int rehash) {
    content_[at(row)] = content;
    table_.set_text(row, CONTENT, content);
    table_.mark(row, CONTENT, "pivot");
    for (int r = row; r < row + rehash && r < size(); r++) {
      if (r > row) {
        previous_[at(r)] = hash_[at(r - 1)];
        table_.set_text(r, PREVIOUS, hex4(previous_[at(r)]));
        table_.mark(r, PREVIOUS, "pivot");
      }
      hash_[at(r)] = record_hash(previous_[at(r)], content_[at(r)]);
      table_.set_text(r, HASH, hex4(hash_[at(r)]));
      table_.mark(r, HASH, "pivot");
    }
  }

  // Walk the chain from the first record. Return the row of the first record that cannot be trusted, or
  // the number of records if the chain is whole.
  int verify(Tracer& t) {
    std::uint32_t expected = GENESIS;  // the hash the next record must point back to
    for (int row = 0; row < size(); row++) {
      table_.mark(row, PREVIOUS, "active");
      if (previous_[at(row)] != expected) {
        t.note("Record " + std::to_string(row + 1) + " points back at " + hex4(previous_[at(row)]) +
               ", but record " + std::to_string(row) + " now hashes to " + hex4(expected) + ": record " +
               std::to_string(row) + " was changed after record " + std::to_string(row + 1) + " was written");
        return distrust(row - 1);
      }
      table_.mark(row, HASH, "active");
      const std::uint32_t computed = record_hash(previous_[at(row)], content_[at(row)]);
      if (computed != hash_[at(row)]) {
        t.note("Record " + std::to_string(row + 1) + " hashes to " + hex4(computed) + ", not the " +
               hex4(hash_[at(row)]) + " stored with it: its content was changed");
        return distrust(row);
      }
      for (const int column : {PREVIOUS, CONTENT, HASH}) table_.mark(row, column, "done");
      expected = hash_[at(row)];
    }
    return size();
  }

 private:
  static std::size_t at(int row) { return static_cast<std::size_t>(row); }

  // Nothing from the first bad record on can be trusted.
  int distrust(int first) {
    for (int row = first; row < size(); row++) {
      for (const int column : {PREVIOUS, CONTENT, HASH}) table_.mark(row, column, "rejected");
    }
    return first;
  }

  TracedGrid table_;
  std::vector<std::uint32_t> previous_;  // what each row stores, column by column
  std::vector<std::string> content_;
  std::vector<std::uint32_t> hash_;
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "Verified");
  t.legend("rejected", "Not trusted");
  t.legend("pivot", "Changed");
  AuditLog log(t);
  std::uint32_t head = GENESIS;
  for (const Json& content : input["records"].as_array()) head = log.append(content.as_string());
  t.set("head hash, kept elsewhere", hex4(head));
  const int records = log.size();
  int changed = records;  // the row that was changed, if any
  if (input.contains("tamper")) {
    const Json& change = input["tamper"];
    changed = static_cast<int>(change["row"].as_int());
    log.tamper(changed, change["content"].as_string(), static_cast<int>(change["rehash"].as_int()));
  }
  const int good = log.verify(t);
  if (good < records && good > changed) {
    t.note("The chain breaks at record " + std::to_string(good + 1) + ", but the change was made in record " +
           std::to_string(changed + 1) +
           ": recomputing the hashes after it moved the break later and did not remove it");
  } else if (good == 0) {
    t.note("The first record was changed, so none of the " + std::to_string(records) + " records can be trusted");
  } else if (good < records) {
    t.note("Records 1 to " + std::to_string(good) + " are intact; records " + std::to_string(good + 1) + " to " +
           std::to_string(records) + " cannot be trusted");
  } else if (log.head() != head) {
    t.set("head hash now", hex4(log.head()));
    log.table().mark(records - 1, HASH, "rejected");
    t.note("Every link checks out, but the last hash is " + hex4(log.head()) + ", not the " + hex4(head) +
           " kept elsewhere: the chain was rewritten from the change to the end");
  } else {
    t.note("All " + std::to_string(records) + " records verify, and the last hash matches the copy kept elsewhere");
  }
}

ALGOVIZ_TOPIC("agents/hash-chain-audit-log", run)

}  // namespace
