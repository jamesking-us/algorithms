// Apriori: find the sets of items often bought together, one size at a time, and the rules they imply.
//
// The support of an itemset is the number of transactions that contain all of it. Every subset of a frequent
// itemset is frequent too, so the candidates of size k + 1 are built only by joining frequent itemsets of size
// k, and a candidate is dropped without counting if any of its subsets of size k is infrequent. The surviving
// candidates are counted in one pass over the transactions. From each frequent itemset I, a rule A -> I - A
// is reported when its confidence, support(I) / support(A), is high enough.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Itemset = std::vector<int>;

std::string name_of(const Itemset& itemset, const std::vector<std::string>& items) {
  std::string name;
  for (int item : itemset) name += items[static_cast<std::size_t>(item)];
  return name;
}

// Whether a transaction holds every item of the set; stops at the first item missing.
bool contains(TracedGrid& transactions, int row, const Itemset& itemset) {
  for (int item : itemset) {
    if (transactions.get(row, item) == 0) return false;
  }
  return true;
}

// Join two frequent itemsets of size k that agree on all but their last item into one of size k + 1.
std::vector<Itemset> candidates_from(const std::vector<Itemset>& frequent) {
  std::vector<Itemset> joined;
  for (std::size_t a = 0; a < frequent.size(); a++) {
    for (std::size_t b = a + 1; b < frequent.size(); b++) {
      if (std::equal(frequent[a].begin(), frequent[a].end() - 1, frequent[b].begin())) {
        Itemset candidate = frequent[a];
        candidate.push_back(frequent[b].back());
        joined.push_back(candidate);
      }
    }
  }
  return joined;
}

// The Apriori test: drop one item at a time; every such subset must have been frequent.
bool has_infrequent_subset(const Itemset& candidate, const std::vector<Itemset>& frequent) {
  for (std::size_t skip = 0; skip < candidate.size(); skip++) {
    Itemset subset;
    for (std::size_t k = 0; k < candidate.size(); k++) {
      if (k != skip) subset.push_back(candidate[k]);
    }
    if (std::find(frequent.begin(), frequent.end(), subset) == frequent.end()) return true;
  }
  return false;
}

struct Found {
  std::vector<Itemset> itemsets;
  std::vector<int> supports;
};

// Find every itemset bought together in at least min_support transactions, with its support.
//
// Bucket k - 1 collects the frequent itemsets of size k; the last bucket collects the rejected candidates.
Found apriori(TracedGrid& transactions, TracedBuckets& itemsets, Tracer& t, const std::vector<std::string>& items,
              int min_support) {
  const int rejected = itemsets.count() - 1;
  int key = 0;  // every candidate gets its own key; the bucket shows its label instead
  Found found;
  std::vector<Itemset> candidates;
  for (int i = 0; i < static_cast<int>(items.size()); i++) candidates.push_back({i});
  std::vector<Itemset> previous;  // the frequent itemsets one item smaller than the candidates
  int size = 1;
  while (!candidates.empty()) {
    t.set("size", size);
    std::vector<Itemset> frequent;
    for (const Itemset& candidate : candidates) {
      const std::string label = name_of(candidate, items);
      if (size > 1 && has_infrequent_subset(candidate, previous)) {
        itemsets.put(rejected, key, label);  // never counted
        key++;
        continue;
      }
      const int bucket = size - 1;
      itemsets.put(bucket, key, 0, label);
      const int slot = itemsets.size(bucket) - 1;
      int support = 0;
      for (int row = 0; row < transactions.rows(); row++) {
        if (contains(transactions, row, candidate)) {
          support++;
          itemsets.set_value(bucket, slot, support);
        }
      }
      if (support >= min_support) {
        frequent.push_back(candidate);
        found.supports.push_back(support);
      } else {
        itemsets.remove(bucket, slot);
        itemsets.put(rejected, key, support, label);
      }
      key++;
    }
    found.itemsets.insert(found.itemsets.end(), frequent.begin(), frequent.end());
    previous = frequent;
    size++;
    if (size > rejected) break;  // no transaction is longer than this: no bigger itemset can be frequent
    candidates = candidates_from(frequent);
  }
  return found;
}

// Every rule A -> B with A and B disjoint, A + B frequent and confidence (in whole percent) high enough.
int rules(const Found& found, const std::vector<std::string>& items, int min_confidence, TracedBuckets& board) {
  int count = 0;
  for (std::size_t f = 0; f < found.itemsets.size(); f++) {
    const Itemset& itemset = found.itemsets[f];
    const std::size_t k = itemset.size();
    if (k < 2) continue;
    for (unsigned mask = 1; mask < (1u << k) - 1; mask++) {
      Itemset given;
      Itemset then;
      for (std::size_t i = 0; i < k; i++) {
        if (mask & (1u << i)) {
          given.push_back(itemset[i]);
        } else {
          then.push_back(itemset[i]);
        }
      }
      const auto at = std::find(found.itemsets.begin(), found.itemsets.end(), given) - found.itemsets.begin();
      const int confidence = found.supports[f] * 100 / found.supports[static_cast<std::size_t>(at)];
      if (confidence >= min_confidence) {
        board.put(0, count, confidence, name_of(given, items) + "->" + name_of(then, items));
        count++;
      }
    }
  }
  return count;
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> items;
  for (const Json& item : input["items"].as_array()) items.push_back(item.as_string());
  const Json::Array& baskets = input["transactions"].as_array();
  Json::Array values;
  std::vector<std::string> rows;
  std::size_t longest = 1;
  for (const Json& basket : baskets) {
    Json::Array row;
    for (const std::string& item : items) {
      bool bought = false;
      for (const Json& b : basket.as_array()) bought = bought || b.as_string() == item;
      row.push_back(bought ? Json(1) : Json());
    }
    values.push_back(Json(row));
    rows.push_back("T" + std::to_string(rows.size() + 1));
    longest = std::max(longest, basket.size());
  }
  TracedGrid transactions =
      t.grid("transactions", Json(Json::Object{{"values", Json(values)}, {"row_labels", Json(rows)}, {"col_labels", Json(items)}}));
  std::vector<std::string> labels;
  for (std::size_t k = 1; k <= longest; k++) labels.push_back("size " + std::to_string(k));
  labels.push_back("rejected");
  TracedBuckets itemsets = t.buckets("itemsets", static_cast<int>(labels.size()), labels);
  TracedBuckets board = t.buckets("rules", 1, std::vector<std::string>{"confidence %"});
  const int min_support = static_cast<int>(input["min_support"].as_int());
  t.set("min support", min_support);
  const Found found = apriori(transactions, itemsets, t, items, min_support);
  const int min_confidence = static_cast<int>(input["min_confidence"].as_int());
  t.set("min confidence %", min_confidence);
  rules(found, items, min_confidence, board);
}

ALGOVIZ_TOPIC("machine-learning/apriori", run)

}  // namespace
