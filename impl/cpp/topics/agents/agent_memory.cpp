// Agent memory: a store of short records, each with the time it was last used, an importance from 1 to
// 10 and a few keywords. A query scores every record on recency (which decays exponentially with the time
// since the record was last used), importance and relevance, recalls the k best, and marks them as used
// now. When the store is full, the record that scores lowest is evicted. Relevance is the share of the
// query's keywords a record has: a stand-in for the similarity of two embeddings.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int LAST_USED = 0, RECENCY = 1, IMPORTANCE = 2, RELEVANCE = 3, TOTAL = 4;  // the columns of the table

// 100 for a record used just now, falling by a factor of e every `decay` time units.
int recency(int age, int decay) { return static_cast<int>(100.0 * fmath::exp(-static_cast<double>(age) / decay) + 0.5); }

// A stand-in for embedding similarity: the percentage of the query's keywords the record has.
int keyword_overlap(const std::vector<std::string>& query, const std::vector<std::string>& keywords) {
  if (query.empty()) return 0;
  int shared = 0;
  for (const std::string& word : query) {
    if (std::find(keywords.begin(), keywords.end(), word) != keywords.end()) shared++;
  }
  return 100 * shared / static_cast<int>(query.size());
}

class MemoryStore {
 public:
  MemoryStore(TracedGrid& table, Tracer& t, std::vector<int> weights, int decay, int capacity)
      : table_(table), t_(t), weights_(std::move(weights)), decay_(decay), capacity_(capacity) {}

  const std::string& text(int record) const { return texts_[static_cast<std::size_t>(record)]; }

  // Add a record, first evicting the lowest-scoring one if the store is full. Return the number of
  // the evicted record, or -1.
  int store(int now, const std::string& text, int importance, const std::vector<std::string>& keywords) {
    clear_marks();
    int evicted = -1;
    if (count_ == capacity_) {
      int lowest = 0;
      for (int record = 0; record < static_cast<int>(texts_.size()); record++) {
        if (!live_[static_cast<std::size_t>(record)]) continue;
        const int total = score(record, now, {});  // nothing is being asked: relevance counts for nothing
        if (evicted < 0 || total < lowest) {
          evicted = record;
          lowest = total;
        }
      }
      live_[static_cast<std::size_t>(evicted)] = false;
      count_--;
      for (int column = 0; column <= TOTAL; column++) table_.mark(evicted, column, "rejected");
      t_.note("The store is full: \"" + texts_[static_cast<std::size_t>(evicted)] + "\" has the lowest score (" +
              std::to_string(lowest) + ") and is evicted");
    }
    const int row = table_.add_row(text);
    texts_.push_back(text);
    last_used_.push_back(now);
    importance_.push_back(importance);
    keywords_.push_back(keywords);
    live_.push_back(true);
    count_++;
    table_.set(row, LAST_USED, now);
    table_.set(row, IMPORTANCE, 10 * importance);
    return evicted;
  }

  // Score every record, return the k best (highest total first, the older record on a tie), and mark
  // them as used now.
  std::vector<int> recall(int now, const std::vector<std::string>& query, int k) {
    clear_marks();
    const int records = static_cast<int>(texts_.size());
    std::vector<int> totals(texts_.size(), 0);
    for (int record = 0; record < records; record++) {
      if (live_[static_cast<std::size_t>(record)]) totals[static_cast<std::size_t>(record)] = score(record, now, query);
    }
    std::vector<int> chosen;
    while (static_cast<int>(chosen.size()) < k && static_cast<int>(chosen.size()) < count_) {
      int best = -1;
      for (int record = 0; record < records; record++) {
        const bool taken = std::find(chosen.begin(), chosen.end(), record) != chosen.end();
        if (live_[static_cast<std::size_t>(record)] && !taken &&
            (best < 0 || totals[static_cast<std::size_t>(record)] > totals[static_cast<std::size_t>(best)])) {
          best = record;
        }
      }
      chosen.push_back(best);
      table_.mark(best, TOTAL, "done");
    }
    for (int record : chosen) {  // recalling a memory refreshes it
      last_used_[static_cast<std::size_t>(record)] = now;
      table_.set(record, LAST_USED, now);
    }
    recalled_ = chosen;
    return chosen;
  }

 private:
  // Fill in the three components of a record's score for this moment and query; return the total.
  int score(int record, int now, const std::vector<std::string>& query) {
    const std::size_t r = static_cast<std::size_t>(record);
    const int recent = recency(now - last_used_[r], decay_);
    const int relevant = keyword_overlap(query, keywords_[r]);
    const int total = weights_[0] * recent + weights_[1] * 10 * importance_[r] + weights_[2] * relevant;
    table_.set(record, RECENCY, recent);
    table_.set(record, RELEVANCE, relevant);
    table_.set(record, TOTAL, total);
    return total;
  }

  void clear_marks() {
    for (int record : recalled_) {
      if (live_[static_cast<std::size_t>(record)]) table_.mark(record, TOTAL, "idle");
    }
    recalled_.clear();
  }

  TracedGrid& table_;
  Tracer& t_;
  std::vector<int> weights_;  // of recency, importance and relevance
  int decay_;
  int capacity_;
  std::vector<std::string> texts_;
  std::vector<int> last_used_;
  std::vector<int> importance_;
  std::vector<std::vector<std::string>> keywords_;
  std::vector<bool> live_;     // false once a record has been evicted
  int count_ = 0;              // live records
  std::vector<int> recalled_;  // the records the last query recalled
};

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_string());
  return out;
}

std::string join(const std::vector<std::string>& parts, const std::string& between) {
  std::string out;
  for (std::size_t i = 0; i < parts.size(); i++) {
    if (i > 0) out += between;
    out += parts[i];
  }
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Recalled");
  t.legend("rejected", "Evicted");
  TracedGrid table = t.table("memory", {}, {"last used", "recency", "importance", "relevance", "total"});
  const std::vector<int> weights = input["weights"].as_int_vector();
  MemoryStore store(table, t, weights, static_cast<int>(input["decay"].as_int()),
                    static_cast<int>(input["capacity"].as_int()));
  const int k = static_cast<int>(input["k"].as_int());
  t.set("weights", "recency x" + std::to_string(weights[0]) + ", importance x" + std::to_string(weights[1]) +
                       ", relevance x" + std::to_string(weights[2]));
  for (const Json& event : input["events"].as_array()) {
    const int now = static_cast<int>(event["time"].as_int());
    const std::vector<std::string> keywords = strings(event["keywords"]);
    t.set("time", now);
    if (event["kind"].as_string() == "store") {
      store.store(now, event["text"].as_string(), static_cast<int>(event["importance"].as_int()), keywords);
      continue;
    }
    t.set("query", join(keywords, " "));
    const std::vector<int> recalled = store.recall(now, keywords, k);
    std::vector<std::string> names;
    for (int record : recalled) names.push_back("\"" + store.text(record) + "\"");
    t.note("Query \"" + event["text"].as_string() + "\" at time " + std::to_string(now) +
           " recalls: " + (recalled.empty() ? "nothing" : join(names, ", ")));
  }
}

ALGOVIZ_TOPIC("agents/agent-memory", run)

}  // namespace
