// Rotary position encoding: a query at position m and a key at position n are each turned by an
// angle proportional to their position before their dot product is taken. The product then depends
// only on the distance n - m: move both by the same amount and the score does not change. Adding a
// position vector instead, the older way, gives a score that changes when both are moved.
//
// Only the position arithmetic is shown: the query and key vectors are given, no model computes them.
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The first columns of the scores table; the score is in the last.
constexpr int kQueryAt = 0, kKeyAt = 1, kDistance = 2;

using Vec = std::array<double, 2>;

struct Pair {
  Vec query{};
  Vec key{};
  double theta = 0.0;
};

// The value to three decimal places, so that scores that differ only in the last bits read the same.
double rounded(double value) { return std::floor(value * 1000.0 + 0.5) / 1000.0; }

// The vector turned anticlockwise by `angle`.
Vec rotate(const Vec& v, double angle) {
  const double c = fmath::cos(angle);
  const double s = fmath::sin(angle);
  return {v[0] * c - v[1] * s, v[0] * s + v[1] * c};
}

// Rotary encoding: turn the vector by position * theta.
Vec rotary(const Vec& v, int position, double theta) { return rotate(v, position * theta); }

// Absolute encoding: add the position's own vector, (cos, sin) of position * theta.
Vec additive(const Vec& v, int position, double theta) {
  const double c = fmath::cos(position * theta);
  const double s = fmath::sin(position * theta);
  return {v[0] + c, v[1] + s};
}

Vec encode(const Vec& v, int position, double theta, const std::string& mode) {
  return mode == "rotary" ? rotary(v, position, theta) : additive(v, position, theta);
}

// The attention score of a query at position m with a key at position n: the dot products of
// the encoded pairs, added up.
double score(const std::vector<Pair>& pairs, int m, int n, const std::string& mode) {
  double total = 0.0;
  for (const Pair& pair : pairs) {
    const Vec q = encode(pair.query, m, pair.theta, mode);
    const Vec k = encode(pair.key, n, pair.theta, mode);
    total += q[0] * k[0] + q[1] * k[1];
  }
  return total;
}

// Score every case, showing each pair's query and key where the encoding puts them.
std::vector<double> compare(const std::vector<Pair>& pairs, const std::vector<std::pair<int, int>>& cases,
                            const std::string& mode, std::vector<TracedPlane>& planes, TracedGrid& table,
                            TracedPlot& chart) {
  std::vector<std::array<int, 2>> dots;
  for (std::size_t p = 0; p < pairs.size(); p++) {
    const int q = planes[p].add(pairs[p].query[0], pairs[p].query[1], "q", "diamond");
    const int k = planes[p].add(pairs[p].key[0], pairs[p].key[1], "k");
    dots.push_back({q, k});
  }
  const int last = table.cols() - 1;  // the column of the score
  std::vector<double> scores;
  for (std::size_t i = 0; i < cases.size(); i++) {
    const int m = cases[i].first;
    const int n = cases[i].second;
    const int row = table.add_row(std::to_string(i + 1));
    table.set(row, kQueryAt, m);
    table.set(row, kKeyAt, n);
    table.set(row, kDistance, n - m);
    for (std::size_t p = 0; p < pairs.size(); p++) {
      const Vec q = encode(pairs[p].query, m, pairs[p].theta, mode);
      const Vec k = encode(pairs[p].key, n, pairs[p].theta, mode);
      planes[p].move(dots[p][0], q[0], q[1]);
      planes[p].path("query", {{0.0, 0.0}, {q[0], q[1]}}, false, "pivot");
      planes[p].move(dots[p][1], k[0], k[1]);
      planes[p].path("key", {{0.0, 0.0}, {k[0], k[1]}}, false, "tree");
      planes[p].pair(dots[p][0], dots[p][1]);
      if (pairs.size() > 1) table.set_real(row, kDistance + 1 + static_cast<int>(p), rounded(q[0] * k[0] + q[1] * k[1]));
    }
    const double value = rounded(score(pairs, m, n, mode));
    scores.push_back(value);
    table.set_real(row, last, value);
    // Does this case score the same as an earlier one with the same distance between the positions?
    for (std::size_t j = 0; j < i; j++) {
      if (cases[j].second - cases[j].first == n - m) {
        table.mark(row, last, scores[j] == value ? "done" : "rejected");
        break;
      }
    }
    chart.add("score", static_cast<double>(i + 1), value);
  }
  return scores;
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Query");
  t.legend("tree", "Key");
  t.legend("done", "Same distance, same score");
  t.legend("rejected", "Same distance, different score");
  std::vector<Pair> pairs;
  for (const Json& item : input["pairs"].as_array()) {
    Pair pair;
    pair.query = {item["query"][0].as_double(), item["query"][1].as_double()};
    pair.key = {item["key"][0].as_double(), item["key"][1].as_double()};
    pair.theta = item["theta"].as_double();
    pairs.push_back(pair);
  }
  const std::string mode = input["mode"].as_string();
  std::vector<TracedPlane> planes;
  std::vector<std::string> columns = {"query at", "key at", "distance"};
  for (std::size_t p = 0; p < pairs.size(); p++) {
    planes.push_back(t.plane(pairs.size() > 1 ? "pair " + std::to_string(p + 1) : "vectors", input["plane"]));
    if (pairs.size() > 1) columns.push_back("pair " + std::to_string(p + 1));
  }
  columns.push_back("score");
  TracedGrid table = t.table("scores", {}, columns);
  TracedPlot chart = t.plot("score of each case", {"score"}, "case", "score");
  t.set("encoding", mode);
  std::vector<std::pair<int, int>> cases;
  for (const Json& item : input["cases"].as_array()) {
    cases.emplace_back(static_cast<int>(item[0].as_int()), static_cast<int>(item[1].as_int()));
  }
  compare(pairs, cases, mode, planes, table, chart);
}

ALGOVIZ_TOPIC("language-models/rotary-position-encoding", run)

}  // namespace
