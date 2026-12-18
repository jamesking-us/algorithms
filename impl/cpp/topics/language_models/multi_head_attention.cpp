// Causal multi-head attention: several attention heads read the same sentence side by side, each
// through its own query, key and value projections, so each can look for something different. The
// causal mask hides every later token from every head: a model that writes text must not see ahead.
//
// The projections are set by hand in the input so that each head's pattern is easy to name; a trained
// model learns its own, and they are rarely this tidy.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kAttended = 25;  // a weight of this many percent or more is highlighted

using Vec = std::vector<double>;
using Matrix = std::vector<Vec>;

struct Head {
  std::string name;
  Matrix query;
  Matrix key;
  Matrix value;
};

// A projection matrix times an embedding.
Vec project(const Matrix& matrix, const Vec& vector) {
  Vec out;
  for (const Vec& row : matrix) {
    double total = 0.0;
    for (std::size_t c = 0; c < vector.size(); c++) total += row[c] * vector[c];
    out.push_back(total);
  }
  return out;
}

int percent(double weight) { return static_cast<int>(std::floor(weight * 100.0 + 0.5)); }

// The value to two decimal places, for display.
double rounded(double value) { return std::floor(value * 100.0 + 0.5) / 100.0; }

// One head. Row i of `weights` says how much token i takes from each token; the result is
// the mix of the tokens' value vectors by those weights.
Matrix attend(const Matrix& x, const Head& head, bool causal, TracedGrid& weights) {
  const int n = static_cast<int>(x.size());
  Matrix keys;
  Matrix values;
  for (const Vec& row : x) {
    keys.push_back(project(head.key, row));
    values.push_back(project(head.value, row));
  }
  Matrix mixed;
  for (int i = 0; i < n; i++) {
    const Vec query = project(head.query, x[static_cast<std::size_t>(i)]);
    const int seen = causal ? i + 1 : n;  // the causal mask: token i sees tokens 0..i only

    // Scores are dot products of the query with each visible key; a softmax turns them into weights.
    Vec scores;
    for (int j = 0; j < seen; j++) {
      double dot = 0.0;
      for (std::size_t c = 0; c < query.size(); c++) dot += query[c] * keys[static_cast<std::size_t>(j)][c];
      scores.push_back(dot);
    }
    double largest = scores[0];
    for (double score : scores) largest = std::max(largest, score);
    Vec raised;
    for (double score : scores) raised.push_back(fmath::exp(score - largest));
    double total = 0.0;
    for (double value : raised) total += value;

    Vec out(values[0].size(), 0.0);
    for (int j = 0; j < seen; j++) {
      const double weight = raised[static_cast<std::size_t>(j)] / total;
      weights.set(i, j, percent(weight));
      if (percent(weight) >= kAttended) weights.mark(i, j, j > i ? "frontier" : "done");
      for (std::size_t c = 0; c < out.size(); c++) out[c] += weight * values[static_cast<std::size_t>(j)][c];
    }
    for (int j = seen; j < n; j++) weights.mark(i, j, "rejected");
    mixed.push_back(out);
  }
  return mixed;
}

Matrix matrix_of(const Json& rows) {
  Matrix matrix;
  for (const Json& row : rows.as_array()) {
    Vec values;
    for (const Json& value : row.as_array()) values.push_back(value.as_double());
    matrix.push_back(values);
  }
  return matrix;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Weight of " + std::to_string(kAttended) + "% or more");
  t.legend("rejected", "Masked: a later token");
  t.legend("frontier", "Looks at a later token");
  std::vector<std::string> tokens;
  for (const Json& token : input["tokens"].as_array()) tokens.push_back(token.as_string());
  const int n = static_cast<int>(tokens.size());
  const Matrix x = matrix_of(input["embeddings"]);  // one vector per token: its position and what kind of word it is
  std::vector<Head> heads;
  for (const Json& item : input["heads"].as_array()) {
    heads.push_back({item["name"].as_string(), matrix_of(item["query"]), matrix_of(item["key"]), matrix_of(item["value"])});
  }
  const bool causal = input["causal"].as_bool();
  t.set("causal mask", causal);
  std::vector<TracedGrid> tables;
  for (const Head& head : heads) tables.push_back(t.table(head.name, tokens, tokens));
  std::vector<std::string> columns;
  for (std::size_t h = 0; h < heads.size(); h++) {
    for (std::size_t c = 0; c < heads[h].value.size(); c++) {
      columns.push_back(std::to_string(h + 1) + "." + std::to_string(c + 1));
    }
  }
  TracedGrid output = t.table("output", tokens, columns);

  // Every head works alone on the same embeddings; the layer's output puts their results side by side.
  int first = 0;
  for (std::size_t h = 0; h < heads.size(); h++) {
    t.set("head", heads[h].name);
    const Matrix mixed = attend(x, heads[h], causal, tables[h]);
    for (int i = 0; i < n; i++) {
      const Vec& row = mixed[static_cast<std::size_t>(i)];
      for (int c = 0; c < static_cast<int>(row.size()); c++) output.set_real(i, first + c, rounded(row[static_cast<std::size_t>(c)]));
    }
    first += static_cast<int>(heads[h].value.size());
  }
}

ALGOVIZ_TOPIC("language-models/multi-head-attention", run)

}  // namespace
