// Hierarchical clustering: start with every point on its own and keep merging the two closest clusters.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

double squared_distance(const TracedPlane& plane, int a, int b) {
  const double dx = plane.x(a) - plane.x(b);
  const double dy = plane.y(a) - plane.y(b);
  return dx * dx + dy * dy;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::floor(std::fabs(value) * 100.0 + 0.5));
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// Single linkage keeps the nearer of two distances, complete linkage the farther.
double linked(const std::string& linkage, double a, double b) {
  if (linkage == "single") return std::min(a, b);
  return std::max(a, b);
}

// Whether a distance is a better witness than the best so far: nearer for single linkage, farther for complete.
bool beats(const std::string& linkage, double distance, double best) {
  return linkage == "single" ? distance < best : distance > best;
}

// The two points, one from each cluster, whose distance is the clusters' linkage distance.
std::pair<int, int> witnesses(const TracedPlane& plane, const std::string& linkage, const std::vector<int>& first,
                              const std::vector<int>& second) {
  std::pair<int, int> best{first[0], second[0]};
  double best_distance = squared_distance(plane, first[0], second[0]);
  for (int p : first) {
    for (int q : second) {
      const double distance = squared_distance(plane, p, q);
      if (beats(linkage, distance, best_distance)) {
        best = {p, q};
        best_distance = distance;
      }
    }
  }
  return best;
}

// Merge clusters until `clusters` are left, and return them.
//
// The table keeps the distance between every two clusters, in the row of the lower-numbered
// one. When clusters i and j merge, the result takes row i, row j is emptied, and the new
// cluster's distance to every other cluster comes from the two old ones (Lance-Williams).
std::vector<std::vector<int>> agglomerate(TracedPlane& plane, TracedGrid& table, TracedNodes& tree, Tracer& t,
                                          const std::vector<int>& points, const std::string& linkage, int clusters) {
  const int n = static_cast<int>(points.size());
  std::vector<std::vector<int>> members;
  std::vector<TracedNode*> roots;
  for (int i = 0; i < n; i++) {
    members.push_back({points[i]});
    roots.push_back(tree.create(1, LETTERS.substr(static_cast<std::size_t>(i), 1)));
  }
  std::vector<bool> alive(static_cast<std::size_t>(n), true);

  // Measure every pair once. Distances are squared: squaring keeps their order, so every merge is the same.
  for (int i = 0; i < n; i++) {
    for (int j = i + 1; j < n; j++) {
      plane.pair(points[i], points[j]);
      table.set_real(i, j, squared_distance(plane, points[i], points[j]));
    }
  }

  int left = n;
  int merges = 0;
  while (left > clusters) {
    // The closest two clusters still alive; the first such pair in reading order wins a tie.
    int best_i = -1;
    int best_j = -1;
    for (int i = 0; i < n; i++) {
      for (int j = i + 1; j < n; j++) {
        if (alive[i] && alive[j] && (best_i < 0 || table.real_value(i, j) < table.real_value(best_i, best_j))) {
          best_i = i;
          best_j = j;
        }
      }
    }
    const double distance = table.get_real(best_i, best_j);
    table.mark(best_i, best_j, "path");
    t.set("merge distance", distance);
    const auto [p, q] = witnesses(plane, linkage, members[best_i], members[best_j]);
    plane.pair(p, q);
    merges++;
    plane.path("merge " + std::to_string(merges), {{plane.x(p), plane.y(p)}, {plane.x(q), plane.y(q)}});

    const int size = static_cast<int>(members[best_i].size() + members[best_j].size());
    TracedNode* node = tree.create(size, decimal(distance));
    node->set_child("a", roots[best_i]);
    node->set_child("b", roots[best_j]);
    roots[best_i] = node;
    roots[best_j] = nullptr;
    members[best_i].insert(members[best_i].end(), members[best_j].begin(), members[best_j].end());
    alive[best_j] = false;
    left--;

    // The merged cluster's distance to each other cluster, then row and column j are no longer needed.
    for (int c = 0; c < n; c++) {
      if (alive[c] && c != best_i) {
        const double to_i = table.get_real(std::min(best_i, c), std::max(best_i, c));
        const double to_j = table.get_real(std::min(best_j, c), std::max(best_j, c));
        table.set_real(std::min(best_i, c), std::max(best_i, c), linked(linkage, to_i, to_j));
      }
    }
    for (int c = 0; c < n; c++) {
      if (alive[c] || c == best_i) table.clear(std::min(best_j, c), std::max(best_j, c));
    }
    table.mark(best_i, best_j, "idle");
  }

  std::vector<std::vector<int>> result;
  for (int i = 0; i < n; i++) {
    if (alive[i]) {
      for (int p : members[i]) plane.group(p, static_cast<int>(result.size()));
      result.push_back(members[i]);
    }
  }
  return result;
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Closest pair");
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  std::vector<std::string> names;
  for (const Json& at : input["points"].as_array()) {
    const std::string name = LETTERS.substr(points.size(), 1);
    points.push_back(plane.add(at[0].as_double(), at[1].as_double(), name));
    names.push_back(name);
  }
  TracedGrid table = t.table("distances", names, names);
  TracedNodes tree = t.nodes("dendrogram", "tree");
  const std::string linkage = input["linkage"].as_string();
  t.set("linkage", linkage);
  agglomerate(plane, table, tree, t, points, linkage, static_cast<int>(input["clusters"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/hierarchical-clustering", run)

}  // namespace
