// Online softmax: the softmax of a row of attention scores, and the attention output it weights, computed
// in one pass over the scores, a tile at a time. A running maximum keeps every exponent at or below zero; a
// running sum and a running output are kept relative to that maximum and rescaled by exp(old - new) whenever
// it grows. The whole row of scores is never needed at once, which is what lets tiled attention kernels keep
// only one tile in fast memory. The result is checked against the ordinary two-pass computation.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kMax = 0, kRescale = 1, kSum = 2, kOut1 = 3, kOut2 = 4;  // the columns of the running table
const std::vector<std::string> COLUMNS = {"max m", "rescale", "sum l", "out 1", "out 2"};
constexpr double kLargestExponent = 709.0;  // exp of anything larger is beyond the largest double, about 1.8e308

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::fabs(value) * 100.0 + 0.5);
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// How big a rescale factor is, for a note.
std::string size_of(double factor) {
  if (factor >= 0.01) return " = " + decimal(factor);
  if (factor == 0.0) return ", which is 0 in a double: the earlier terms vanish";
  return ", less than 0.01";
}

struct Pass {
  double m;    // the final maximum
  double sum;  // the sum of exp(score - m)
  double out[2];  // the sum of exp(score - m) times each value row
};

// One pass over the scores, `tile` at a time. The attention output is out / sum.
Pass online_pass(TracedArray& scores, TracedGrid& values, int tile, TracedGrid& running, Tracer& t) {
  const int n = scores.size();
  Pass p{0.0, 0.0, {0.0, 0.0}};
  int rescales = 0;
  for (int start = 0; start < n; start += tile) {
    const int end = std::min(start + tile, n) - 1;
    scores.range("tile", start, end);
    const int row = running.add_row(end > start ? std::to_string(start + 1) + "-" + std::to_string(end + 1)
                                                : std::to_string(start + 1));
    std::vector<int> seen;  // the tile is read once
    for (int i = start; i <= end; i++) seen.push_back(scores.get(i));
    int tile_max = seen[0];
    for (int s : seen) tile_max = std::max(tile_max, s);
    if (start == 0) {
      p.m = tile_max;
      running.set_text(row, kRescale, "-");
    } else if (tile_max > p.m) {
      // The old terms were relative to m; they must be relative to tile_max.
      const double factor = fmath::exp(p.m - tile_max);
      t.note("The maximum grows from " + decimal(p.m) + " to " + std::to_string(tile_max) +
             ": everything summed so far is multiplied by exp(" + decimal(p.m) + " - " + std::to_string(tile_max) +
             ")" + size_of(factor));
      p.m = tile_max;
      p.sum *= factor;
      p.out[0] *= factor;
      p.out[1] *= factor;
      rescales++;
      running.set_real(row, kRescale, factor);
      running.mark(row, kRescale, "active");
    } else {
      running.set_text(row, kRescale, "-");
    }
    for (int k = 0; k < static_cast<int>(seen.size()); k++) {
      const double weight = fmath::exp(seen[static_cast<std::size_t>(k)] - p.m);  // never more than 1
      const int v1 = values.get(start + k, 0);
      const int v2 = values.get(start + k, 1);
      p.sum += weight;
      p.out[0] += weight * v1;
      p.out[1] += weight * v2;
    }
    running.set_real(row, kMax, p.m);
    running.set_real(row, kSum, p.sum);
    running.set_real(row, kOut1, p.out[0]);
    running.set_real(row, kOut2, p.out[1]);
  }
  scores.range("tile", 1, 0);
  t.set("rescales", rescales);
  return p;
}

// The ordinary computation, for checking: find the maximum, then sum exp(score - maximum) and the
// weighted values, then divide.
std::vector<double> two_pass(const std::vector<int>& scores, const std::vector<std::vector<int>>& values) {
  int m = scores[0];
  for (int s : scores) m = std::max(m, s);
  double total = 0.0;
  double out0 = 0.0;
  double out1 = 0.0;
  for (std::size_t i = 0; i < scores.size(); i++) {
    const double weight = fmath::exp(scores[i] - m);
    total += weight;
    out0 += weight * values[i][0];
    out1 += weight * values[i][1];
  }
  return {out0 / total, out1 / total};
}

// The softmax itself, from the final m and l: this needs a second read of every score.
std::vector<double> probabilities(TracedArray& scores, TracedGrid& values, double m, double total, int column) {
  std::vector<double> result;
  for (int i = 0; i < scores.size(); i++) {
    const int score = scores.get(i);
    const double p = fmath::exp(score - m) / total;
    values.set_real(i, column, p);
    result.push_back(p);
  }
  return result;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Rescaled");
  const std::vector<int> raw_scores = input["scores"].as_int_vector();
  std::vector<std::vector<int>> raw_values;
  for (const Json& row : input["values"].as_array()) raw_values.push_back(row.as_int_vector());
  const int tile = static_cast<int>(input["tile"].as_int());
  const int n = static_cast<int>(raw_scores.size());
  std::vector<std::string> labels;
  for (int i = 0; i < n; i++) labels.push_back("k" + std::to_string(i + 1));
  TracedArray scores = t.labelled_array("scores", raw_scores, labels);
  TracedGrid values = t.table("values", labels, {"v1", "v2", "weight"});
  for (int i = 0; i < n; i++) {
    values.set(i, 0, raw_values[static_cast<std::size_t>(i)][0]);
    values.set(i, 1, raw_values[static_cast<std::size_t>(i)][1]);
  }
  TracedGrid running = t.table("running", {}, COLUMNS);
  t.set("tile size", tile);
  int largest = raw_scores[0];
  for (int s : raw_scores) largest = std::max(largest, s);
  if (largest > kLargestExponent) {
    const int digits = static_cast<int>(largest / fmath::log(10.0));
    t.note("A naive softmax would start with exp(" + std::to_string(largest) + "), about 10^" + std::to_string(digits) +
           ": beyond the largest double (about 1.8 x 10^308). It overflows to infinity and infinity / infinity is "
           "not a number. Subtracting the maximum first keeps every exponent at or below 0");
  }
  const Pass p = online_pass(scores, values, tile, running, t);
  const std::vector<double> result = {p.out[0] / p.sum, p.out[1] / p.sum};
  const int row = running.add_row("o / l");
  running.set_real(row, kOut1, result[0]);
  running.set_real(row, kOut2, result[1]);
  running.mark(row, kOut1, "done");
  running.mark(row, kOut2, "done");
  const std::vector<double> expected = two_pass(raw_scores, raw_values);
  const double gap = std::max(std::fabs(result[0] - expected[0]), std::fabs(result[1] - expected[1]));
  const std::string agreement = gap < 1e-12 ? "equal to 12 decimal places" : "different";
  t.note("Attention output (" + decimal(result[0]) + ", " + decimal(result[1]) + ") after one pass; the two-pass " +
         "computation gives (" + decimal(expected[0]) + ", " + decimal(expected[1]) + "): " + agreement +
         ". The weights themselves need a second read of the scores");
  probabilities(scores, values, p.m, p.sum, 2);
}

ALGOVIZ_TOPIC("language-models/online-softmax", run)

}  // namespace
