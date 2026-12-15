// Reciprocal rank fusion: merge a keyword ranking and a semantic ranking of the same documents.
// Every list that returned a document gives it 1 / (k + its rank there); the sums decide the final order.
// Only ranks are used, so the two searches' scores need not be on the same scale.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> SOURCES = {"keyword", "semantic"};
const int SCORE[] = {0, 2};  // the column of each search's own score
const int RANK[] = {1, 3};   // the column of the document's rank in each search
const int FUSED = 4, FINAL = 5;
const double SHOWN = 1000.0;  // the table shows fused scores times 1000: a cell has room for three digits

// The documents with a positive score, best first. Equal scores keep their original order.
std::vector<int> ranking(const std::vector<double>& scores) {
  std::vector<int> order;
  for (int d = 0; d < static_cast<int>(scores.size()); d++) {
    if (scores[d] > 0.0) {
      int place = static_cast<int>(order.size());
      while (place > 0 && scores[d] > scores[order[place - 1]]) place--;
      order.insert(order.begin() + place, d);
    }
  }
  return order;
}

// Each document's fused score: the sum of 1 / (k + rank) over the lists it appears in.
std::vector<double> fuse(TracedGrid& table, const std::vector<std::vector<int>>& rankings, double k, int documents) {
  std::vector<double> fused(documents, 0.0);
  for (int source = 0; source < static_cast<int>(rankings.size()); source++) {
    for (int position = 0; position < static_cast<int>(rankings[source].size()); position++) {
      const int d = rankings[source][position];
      const int rank = position + 1;
      table.set(d, RANK[source], rank);
      fused[d] += 1.0 / (k + rank);
      table.set_real(d, FUSED, SHOWN * fused[d]);
    }
  }
  return fused;
}

std::string place_name(int rank) { return rank == 0 ? "not returned" : "rank " + std::to_string(rank); }

void run(const Json& input, Tracer& t) {
  std::vector<std::string> names;
  for (const Json& name : input["documents"].as_array()) names.push_back(name.as_string());
  const int count = static_cast<int>(names.size());
  const int sources = static_cast<int>(SOURCES.size());
  const int k = static_cast<int>(input["k"].as_int());
  TracedGrid table =
      t.table("fusion", names, {"keyword score", "keyword rank", "semantic score", "semantic rank", "fused x 1000", "final rank"});
  t.legend("path", "Winner");
  t.set("k", k);

  // What each search reports. A score of 0 means that search did not return the document.
  std::vector<std::vector<double>> scores;
  for (const std::string& source : SOURCES) {
    std::vector<double> reported;
    for (const Json& x : input[source].as_array()) reported.push_back(x.as_double());
    scores.push_back(reported);
  }
  for (int source = 0; source < sources; source++) {
    for (int d = 0; d < count; d++) {
      if (scores[source][d] > 0.0) {
        table.set_real(d, SCORE[source], scores[source][d]);
      } else {
        table.set_text(d, SCORE[source], "-");
      }
    }
  }

  std::vector<std::vector<int>> rankings;
  for (int source = 0; source < sources; source++) rankings.push_back(ranking(scores[source]));
  const std::vector<double> fused = fuse(table, rankings, static_cast<double>(k), count);
  const std::vector<int> final_order = ranking(fused);
  for (int position = 0; position < static_cast<int>(final_order.size()); position++) {
    table.set(final_order[position], FINAL, position + 1);
  }
  if (!final_order.empty()) {
    const int winner = final_order[0];
    table.mark(winner, FUSED, "path");
    table.mark(winner, FINAL, "path");
    t.note(names[winner] + " wins: keyword " + place_name(table.value(winner, RANK[0])) + ", semantic " +
           place_name(table.value(winner, RANK[1])));
  }
}

ALGOVIZ_TOPIC("language-models/reciprocal-rank-fusion", run)

}  // namespace
