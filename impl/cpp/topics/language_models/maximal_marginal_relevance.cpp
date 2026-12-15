// Maximal marginal relevance: rerank retrieved candidates so that the picks are relevant to the
// query but not copies of each other. Each pick maximises lambda x relevance minus (1 - lambda) x
// similarity to the most similar candidate already picked.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string NAMES = "ABCDEFGHIJKLMNOP";
const int RELEVANCE = 0, REPEAT = 1, SCORE = 2, PICK = 3;

// 1 for two points in the same place, falling towards 0 as they move apart: 1 / (1 + distance squared).
double similarity(const TracedPlane& plane, int a, int b) {
  const double dx = plane.x(a) - plane.x(b);
  const double dy = plane.y(a) - plane.y(b);
  return 1.0 / (1.0 + dx * dx + dy * dy);
}

// Pick k candidates one at a time, each the best trade of relevance against repeating an earlier pick.
//
// `weight` is lambda: 1 ranks by relevance alone, 0 by difference from the earlier picks alone.
// Of two candidates with equal scores the earlier is picked.
std::vector<int> rerank(TracedPlane& plane, TracedGrid& table, int query, const std::vector<int>& points, double weight, int k) {
  const int count = static_cast<int>(points.size());
  std::vector<double> relevance;
  for (int i = 0; i < count; i++) {
    plane.pair(query, points[i]);
    relevance.push_back(similarity(plane, query, points[i]));
    table.set_real(i, RELEVANCE, relevance[i]);
  }

  std::vector<int> picked;
  std::vector<bool> taken(points.size(), false);
  while (static_cast<int>(picked.size()) < k && static_cast<int>(picked.size()) < count) {
    int best = -1;
    double best_score = 0.0;
    for (int i = 0; i < count; i++) {
      if (taken[i]) continue;
      // How much candidate i repeats what is already picked: its similarity to the closest pick.
      double repeat = 0.0;
      int closest = -1;
      for (int p : picked) {
        const double s = similarity(plane, points[i], points[p]);
        if (closest < 0 || s > repeat) {
          repeat = s;
          closest = p;
        }
      }
      if (closest >= 0) {
        plane.pair(points[i], points[closest]);
        table.set_real(i, REPEAT, repeat);
      }
      const double score = weight * relevance[i] - (1.0 - weight) * repeat;
      table.set_real(i, SCORE, score);
      if (best < 0 || score > best_score) {
        best = i;
        best_score = score;
      }
    }
    picked.push_back(best);
    taken[best] = true;
    plane.mark(points[best], "path");
    table.set(best, PICK, static_cast<int>(picked.size()));
    table.mark(best, PICK, "path");
  }
  return picked;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("candidates", input["plane"]);
  const Json::Array& candidates = input["candidates"].as_array();
  const int count = static_cast<int>(candidates.size());
  std::vector<std::string> rows;
  for (int i = 0; i < count; i++) rows.push_back(std::string(1, NAMES[i]));
  TracedGrid table = t.table("scores", rows, {"relevance", "repeats a pick", "score", "pick"});
  t.legend("path", "Picked");
  t.legend("target", "Query");
  std::vector<int> points;
  for (int i = 0; i < count; i++) {
    points.push_back(plane.add(candidates[i][0].as_double(), candidates[i][1].as_double(), std::string(1, NAMES[i])));
  }
  const int query = plane.add(input["query"][0].as_double(), input["query"][1].as_double(), "q", "diamond");
  plane.mark(query, "target");
  const double weight = input["lambda"].as_double();
  const int k = static_cast<int>(input["k"].as_int());
  t.set("lambda", weight);
  t.set("k", k);
  const std::vector<int> picked = rerank(plane, table, query, points, weight, k);
  std::string names;
  for (int i : picked) names += (names.empty() ? "" : ", ") + std::string(1, NAMES[i]);
  t.set("picks", names);
}

ALGOVIZ_TOPIC("language-models/maximal-marginal-relevance", run)

}  // namespace
