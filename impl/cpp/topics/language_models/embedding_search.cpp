// Embedding similarity search: rank texts by the cosine of the angle between each text's embedding
// vector and the query's, and keep the k best. The vectors are given; a real system gets them from a model.
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string NAMES = "ABCDEFGHIJKLMNOP";
const int DOT = 0, LENGTH2 = 1, COSINE = 2, RANK = 3;

// Newton's method with a fixed number of steps, so that every language gets the same digits.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double root = x > 1.0 ? x : 1.0;
  for (int step = 0; step < 40; step++) root = 0.5 * (root + x / root);
  return root;
}

// The cosine of the angle between two vectors, from their dot product and squared lengths.
double cosine(double dot, double length2, double query_length2) {
  if (length2 * query_length2 <= 0.0) return 0.0;  // a vector of length zero points nowhere: call it unrelated
  return dot / square_root(length2 * query_length2);
}

// Is vector a at a smaller angle to the query than vector b?
//
// The query's length is the same on both sides, so this compares dot·|dot| / length², which is
// the cosine squared with its sign kept. Cross-multiplying leaves no division and no square root.
bool more_similar(double dot_a, double length2_a, double dot_b, double length2_b) {
  return dot_a * std::fabs(dot_a) * length2_b > dot_b * std::fabs(dot_b) * length2_a;
}

// The k vectors most similar to the query, most similar first. Of two equally similar, the earlier comes first.
std::vector<int> top_k(TracedPlane& plane, TracedGrid& table, int query, const std::vector<int>& points, int k) {
  const double qx = plane.x(query);
  const double qy = plane.y(query);
  const double query_length2 = qx * qx + qy * qy;
  std::vector<double> dots;
  std::vector<double> lengths;
  std::vector<int> best;
  for (int i = 0; i < static_cast<int>(points.size()); i++) {
    plane.pair(query, points[i]);
    const double x = plane.x(points[i]);
    const double y = plane.y(points[i]);
    const double dot = qx * x + qy * y;
    const double length2 = x * x + y * y;
    table.set_real(i, DOT, dot);
    table.set_real(i, LENGTH2, length2);
    table.set_real(i, COSINE, cosine(dot, length2, query_length2));
    dots.push_back(dot);
    lengths.push_back(length2 > 0.0 ? length2 : 1.0);
    // Find where this vector belongs among the best found so far.
    int place = static_cast<int>(best.size());
    while (place > 0 && more_similar(dot, lengths[i], dots[best[place - 1]], lengths[best[place - 1]])) place--;
    if (place < k) {
      best.insert(best.begin() + place, i);
      plane.mark(points[i], "frontier");
      if (static_cast<int>(best.size()) > k) {
        plane.mark(points[best[k]], "idle");
        best.pop_back();
      }
    }
  }
  return best;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("embeddings", input["plane"]);
  const Json::Array& texts = input["texts"].as_array();
  const int count = static_cast<int>(texts.size());
  std::vector<std::string> rows;
  for (int i = 0; i < count; i++) rows.push_back(std::string(1, NAMES[i]) + ": " + texts[i]["text"].as_string());
  TracedGrid table = t.table("similarity", rows, {"dot product", "length squared", "cosine", "rank"});
  t.legend("frontier", "Among the k best so far");
  t.legend("path", "In the top k");
  t.legend("target", "Query");
  std::vector<int> points;
  for (int i = 0; i < count; i++) {
    const double x = texts[i]["vector"][0].as_double();
    const double y = texts[i]["vector"][1].as_double();
    points.push_back(plane.add(x, y, std::string(1, NAMES[i])));
    plane.path("vector " + std::string(1, NAMES[i]), {{0.0, 0.0}, {x, y}});
  }
  const double qx = input["query"]["vector"][0].as_double();
  const double qy = input["query"]["vector"][1].as_double();
  const int query = plane.add(qx, qy, "q", "diamond");
  plane.mark(query, "target");
  plane.path("query vector", {{0.0, 0.0}, {qx, qy}}, false, "target");
  t.set("query", input["query"]["text"].as_string());
  const int k = static_cast<int>(input["k"].as_int());
  t.set("k", k);

  const std::vector<int> best = top_k(plane, table, query, points, k);
  std::string names;
  for (int rank = 0; rank < static_cast<int>(best.size()); rank++) {
    const int i = best[rank];
    table.set(i, RANK, rank + 1);
    table.mark(i, RANK, "path");
    plane.mark(points[i], "path");
    plane.path("vector " + std::string(1, NAMES[i]), {{0.0, 0.0}, {plane.x(points[i]), plane.y(points[i])}}, false, "path");
    names += (rank > 0 ? ", " : "") + std::string(1, NAMES[i]);
  }
  t.set("top k", names);
}

ALGOVIZ_TOPIC("language-models/embedding-search", run)

}  // namespace
