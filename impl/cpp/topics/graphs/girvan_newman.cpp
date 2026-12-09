// Girvan-Newman: find communities by removing, again and again, the edge that the most shortest paths cross.
#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Ends = std::vector<std::pair<int, int>>;

// For every edge still present, the number of shortest paths between pairs of nodes that cross it.
//
// A pair joined by several shortest paths shares its one unit equally among them. This is Brandes'
// method: one breadth-first search per source, then a pass back from the farthest nodes.
std::vector<double> edge_betweenness(int n, const Ends& ends, const std::vector<bool>& present) {
  std::vector<std::vector<std::pair<int, int>>> adjacent(n);  // (neighbour, edge number)
  for (std::size_t k = 0; k < ends.size(); ++k) {
    if (present[k]) {
      adjacent[ends[k].first].push_back({ends[k].second, static_cast<int>(k)});
      adjacent[ends[k].second].push_back({ends[k].first, static_cast<int>(k)});
    }
  }
  std::vector<double> score(ends.size(), 0.0);
  for (int s = 0; s < n; ++s) {
    std::vector<int> distance(n, -1);
    std::vector<long long> paths(n, 0);
    std::vector<std::vector<std::pair<int, int>>> before(n);
    std::vector<int> order;
    distance[s] = 0;
    paths[s] = 1;
    std::vector<int> queue{s};
    for (std::size_t head = 0; head < queue.size(); ++head) {
      int v = queue[head];
      order.push_back(v);
      for (auto [w, k] : adjacent[v]) {
        if (distance[w] < 0) {
          distance[w] = distance[v] + 1;
          queue.push_back(w);
        }
        if (distance[w] == distance[v] + 1) {
          paths[w] += paths[v];
          before[w].push_back({v, k});
        }
      }
    }
    std::vector<double> dependency(n, 0.0);
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
      int w = *it;
      for (auto [v, k] : before[w]) {
        double share = static_cast<double>(paths[v]) / static_cast<double>(paths[w]) * (1.0 + dependency[w]);
        score[k] += share;
        dependency[v] += share;
      }
    }
  }
  for (double& value : score) {
    value /= 2;  // every pair was counted from both ends
  }
  return score;
}

// Number the connected components 0, 1, 2, ... in order of their smallest node.
std::vector<int> communities(int n, const Ends& ends, const std::vector<bool>& present) {
  std::vector<std::vector<int>> adjacent(n);
  for (std::size_t k = 0; k < ends.size(); ++k) {
    if (present[k]) {
      adjacent[ends[k].first].push_back(ends[k].second);
      adjacent[ends[k].second].push_back(ends[k].first);
    }
  }
  std::vector<int> group(n, -1);
  int count = 0;
  for (int s = 0; s < n; ++s) {
    if (group[s] != -1) {
      continue;
    }
    group[s] = count;
    std::vector<int> queue{s};
    for (std::size_t head = 0; head < queue.size(); ++head) {
      for (int w : adjacent[queue[head]]) {
        if (group[w] == -1) {
          group[w] = count;
          queue.push_back(w);
        }
      }
    }
    count += 1;
  }
  return group;
}

// How much more the communities hold of the original edges than random wiring with the same degrees would.
//
// Q = sum over communities c of L_c / m - (d_c / 2m)^2, where L_c counts the edges inside c and d_c adds up
// the degrees of its nodes. Worked in whole numbers as (4m sum L_c - sum d_c^2) / 4m^2.
double modularity(int n, const Ends& ends, const std::vector<int>& group) {
  const long long m = static_cast<long long>(ends.size());
  if (m == 0) {
    return 0.0;
  }
  std::vector<long long> inside(n, 0);
  std::vector<long long> degree(n, 0);
  for (auto [u, v] : ends) {
    degree[group[u]] += 1;
    degree[group[v]] += 1;
    if (group[u] == group[v]) {
      inside[group[u]] += 1;
    }
  }
  long long numerator = 0;
  for (int c = 0; c < n; ++c) {
    numerator += 4 * m * inside[c] - degree[c] * degree[c];
  }
  return static_cast<double>(numerator) / static_cast<double>(4 * m * m);
}

// Write each node's community number beside it, where it changed.
void show(TracedGraph& g, Tracer& t, std::vector<int>& shown, const std::vector<int>& group) {
  for (int x = 0; x < g.size(); ++x) {
    if (shown[x] != group[x]) {
      shown[x] = group[x];
      g.set_value(x, group[x]);
    }
  }
  t.set("communities", *std::max_element(group.begin(), group.end()) + 1);
}

// Remove every edge in turn and return the split into communities with the highest modularity, and that modularity.
std::pair<std::vector<int>, double> girvan_newman(TracedGraph& g, TracedPlot& chart, Tracer& t) {
  const int n = g.size();
  Ends ends;
  for (const Edge& e : g.edges()) {
    ends.push_back({e.u, e.v});
  }
  const int m = static_cast<int>(ends.size());
  std::vector<bool> present(m, true);
  std::vector<int> shown(n, -1);
  std::vector<int> group = communities(n, ends, present);
  show(g, t, shown, group);
  double q = modularity(n, ends, group);
  t.set("modularity", q);
  chart.add("modularity", 0, q);
  double best = q;
  std::vector<int> best_group = group;

  for (int step = 1; step <= m; ++step) {
    std::vector<double> score = edge_betweenness(n, ends, present);
    int cut = -1;
    for (int k = 0; k < m; ++k) {
      if (present[k]) {
        auto [u, v] = ends[k];
        if (score[k] != g.weight(u, v)) {
          g.set_weight(u, v, score[k]);
        }
        if (cut == -1 || score[k] > score[cut] + 1e-9) {
          cut = k;  // the first edge with the highest score
        }
      }
    }
    auto [u, v] = ends[cut];
    g.mark_edge(u, v, "active");
    present[cut] = false;
    g.mark_edge(u, v, "rejected");

    std::vector<int> split = communities(n, ends, present);
    if (split != group) {
      group = split;
      show(g, t, shown, group);
      q = modularity(n, ends, group);
      t.set("modularity", q);
      if (q > best + 1e-9) {
        best = q;
        best_group = group;
      }
    }
    chart.add("modularity", step, q);
  }

  t.note("The split with the highest modularity is the answer");
  show(g, t, shown, best_group);
  t.set("modularity", best);
  for (auto [u, v] : ends) {
    g.mark_edge(u, v, best_group[u] == best_group[v] ? "done" : "rejected");
  }
  return {best_group, best};
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Most crossed");
  t.legend("rejected", "Removed");
  t.legend("done", "Inside a community");
  TracedGraph g = t.graph("g", input["graph"]);
  TracedPlot chart = t.plot("modularity", {"modularity"}, "edges removed", "modularity");
  girvan_newman(g, chart, t);
}

ALGOVIZ_TOPIC("graphs/girvan-newman", run)

}  // namespace
