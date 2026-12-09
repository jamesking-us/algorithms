// Self-attention: every token scores every other token, turns the scores into weights with a softmax, and takes the weighted mix of their values.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double SCALE = 0.5;  // 1 / √d for vectors of d = 4 numbers, so that scores do not grow with the length of the vectors

void mark_row(TracedGrid& table, int row, std::string_view state) {
  for (int c = 0; c < table.cols(); c++) table.mark(row, c, state);
}

// Fill `output` row by row: row i is the mix of the value rows, weighted by how well query i matches each key.
//
// With `causal` a token may only look at itself and the tokens before it, as in a model that writes text.
void attention(TracedGrid& queries, TracedGrid& keys, TracedGrid& values, TracedGrid& scores, TracedGrid& weights,
               TracedGrid& output, Tracer& t, bool causal) {
  const int n = queries.rows();
  const int d = queries.cols();
  for (int i = 0; i < n; i++) {
    mark_row(queries, i, "active");
    const int seen = causal ? i + 1 : n;

    // Scores: the dot product of query i with every key, scaled by 1/√d.
    for (int j = 0; j < n; j++) {
      if (j >= seen) {
        scores.mark(i, j, "rejected");  // a later token: masked out
        weights.mark(i, j, "rejected");
        continue;
      }
      double dot = 0.0;
      for (int c = 0; c < d; c++) dot += queries.real_value(i, c) * keys.real_value(j, c);
      scores.set_real(i, j, dot * SCALE);
    }

    // Softmax along the row. Subtracting the largest score first keeps exp from overflowing
    // and changes nothing else: the common factor cancels when the row is divided by its sum.
    double largest = scores.real_value(i, 0);
    for (int j = 1; j < seen; j++) {
      largest = std::max(largest, scores.real_value(i, j));
    }
    t.set("largest score", largest);
    double total = 0.0;
    for (int j = 0; j < seen; j++) {
      const double raised = fmath::exp(scores.get_real(i, j) - largest);
      weights.set_real(i, j, raised);
      total += raised;
    }
    t.set("row sum", total);
    for (int j = 0; j < seen; j++) weights.set_real(i, j, weights.real_value(i, j) / total);

    // The output for token i: each value row times its weight, added up.
    for (int c = 0; c < d; c++) {
      double mixed = 0.0;
      for (int j = 0; j < seen; j++) mixed += weights.real_value(i, j) * values.real_value(j, c);
      output.set_real(i, c, mixed);
    }
    mark_row(queries, i, "idle");
  }
  t.set("largest score", Json());
  t.set("row sum", Json());
}

std::vector<std::string> labels(const Json& list) {
  std::vector<std::string> out;
  for (const Json& label : list.as_array()) out.push_back(label.as_string());
  return out;
}

void run(const Json& input, Tracer& t) {
  TracedGrid queries = t.grid("queries", input["queries"]);
  TracedGrid keys = t.grid("keys", input["keys"]);
  TracedGrid values = t.grid("values", input["values"]);
  const std::vector<std::string> tokens = labels(input["queries"]["row_labels"]);
  TracedGrid scores = t.table("scores", tokens, tokens);
  TracedGrid weights = t.table("weights", tokens, tokens);
  TracedGrid output = t.table("output", tokens, labels(input["values"]["col_labels"]));
  const bool causal = input["causal"].as_bool();
  t.set("causal", causal);
  attention(queries, keys, values, scores, weights, output, t, causal);
}

ALGOVIZ_TOPIC("machine-learning/self-attention", run)

}  // namespace
