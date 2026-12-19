// Three approximation algorithms with proven guarantees, each compared with the exact optimum found by brute
// force: vertex cover from a maximal matching (at most twice optimal), greedy set cover (within a factor
// H(largest set) of optimal) and Christofides' tour for metric travelling salesman (at most 1.5 times optimal).
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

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

std::string names(const std::vector<std::string>& labels) {
  std::string text;
  for (std::size_t i = 0; i < labels.size(); i++) text += (i > 0 ? ", " : "") + labels[i];
  return text;
}

int popcount(int mask) {
  int count = 0;
  for (; mask != 0; mask >>= 1) count += mask & 1;
  return count;
}

// -- Vertex cover ----------------------------------------------------------------------------------

// Walk the edges; whenever neither end of an edge is covered yet, take both ends. Returns the cover.
std::vector<int> matching_cover(TracedGraph& g, Tracer& t) {
  std::vector<bool> covered(g.size(), false);
  std::vector<int> cover;
  for (const Edge& e : g.edges()) {
    g.inspect(e.u, e.v);
    if (!covered[e.u] && !covered[e.v]) {
      covered[e.u] = true;
      covered[e.v] = true;
      cover.push_back(e.u);
      cover.push_back(e.v);
      g.mark_edge(e.u, e.v, "path");  // no other taken edge shares an end with this one
      g.mark_node(e.u, "done");
      g.mark_node(e.v, "done");
      t.set("cover", static_cast<int>(cover.size()));
    } else {
      g.mark_edge(e.u, e.v, "visited");  // already covered by an end taken earlier
    }
  }
  return cover;
}

// The smallest set of nodes touching every edge, by trying every set in order of size.
std::vector<int> smallest_cover(int n, const std::vector<Edge>& edges) {
  std::vector<int> best;
  for (int u = 0; u < n; u++) best.push_back(u);
  for (int mask = 0; mask < (1 << n); mask++) {
    if (popcount(mask) >= static_cast<int>(best.size())) continue;
    bool covers = true;
    for (const Edge& e : edges) {
      if (((mask >> e.u) & 1) == 0 && ((mask >> e.v) & 1) == 0) covers = false;
    }
    if (covers) {
      best.clear();
      for (int u = 0; u < n; u++) {
        if ((mask >> u) & 1) best.push_back(u);
      }
    }
  }
  return best;
}

void vertex_cover(const Json& input, Tracer& t) {
  t.legend("path", "Taken edge");
  t.legend("done", "In the cover");
  t.legend("visited", "Already covered");
  t.legend("target", "In a smallest cover");
  TracedGraph g = t.graph("g", input["graph"]);
  t.note("Take any edge with neither end covered, and put both its ends in the cover");
  const std::vector<int> cover = matching_cover(g, t);
  const int size = static_cast<int>(cover.size());
  const std::string taken = std::to_string(size / 2);
  t.note("The " + taken + " taken edges share no ends, so any cover needs a different node for each of them: at least " +
         taken + " nodes. This cover has " + std::to_string(size) + ", so it is at most twice the smallest");
  const std::vector<int> best = smallest_cover(g.size(), g.edges());
  std::vector<std::string> labels;
  for (int u : best) {
    g.mark_node(u, "target");
    labels.push_back(g.label(u));
  }
  const int smallest = static_cast<int>(best.size());
  t.set("smallest cover", smallest);
  t.note("Trying every set of nodes finds a smallest cover: " + names(labels) + ", " + std::to_string(smallest) +
         " nodes. The ratio is " + decimal(static_cast<double>(size) / smallest));
}

// -- Set cover -------------------------------------------------------------------------------------

// Repeatedly take the set that covers the most elements not yet covered. Returns the sets taken.
std::vector<int> greedy_set_cover(TracedGrid& table, const std::vector<std::vector<int>>& members, int elements, Tracer& t) {
  const int count = static_cast<int>(members.size());
  const int new_col = elements;  // the column that counts each set's uncovered elements
  std::vector<bool> covered(elements, false);
  std::vector<bool> taken(count, false);
  std::vector<int> chosen;
  int remaining = elements;
  while (remaining > 0) {
    int best = -1;
    int best_gain = 0;
    for (int s = 0; s < count; s++) {
      if (taken[s]) continue;
      int gain = 0;
      for (int e : members[s]) {
        if (!covered[e]) gain++;
      }
      table.set(s, new_col, gain);
      if (gain > best_gain) {
        best = s;
        best_gain = gain;
      }
    }
    taken[best] = true;
    chosen.push_back(best);
    table.mark(best, new_col, "target");
    for (int e : members[best]) {
      table.mark(best, e, "path");
      if (!covered[e]) {
        covered[e] = true;
        remaining--;
        for (int s = 0; s < count; s++) {
          if (s != best && std::find(members[s].begin(), members[s].end(), e) != members[s].end()) {
            table.mark(s, e, "rejected");  // covered now: it no longer counts for this set
          }
        }
      }
    }
    t.set("sets taken", static_cast<int>(chosen.size()));
    t.set("uncovered", remaining);
  }
  return chosen;
}

// The fewest sets whose union is everything, by trying every choice of sets.
std::vector<int> smallest_set_cover(const std::vector<std::vector<int>>& members, int elements) {
  const int count = static_cast<int>(members.size());
  std::vector<int> best;
  for (int s = 0; s < count; s++) best.push_back(s);
  for (int mask = 0; mask < (1 << count); mask++) {
    if (popcount(mask) >= static_cast<int>(best.size())) continue;
    std::vector<bool> covered(elements, false);
    int reached = 0;
    for (int s = 0; s < count; s++) {
      if (((mask >> s) & 1) == 0) continue;
      for (int e : members[s]) {
        if (!covered[e]) {
          covered[e] = true;
          reached++;
        }
      }
    }
    if (reached == elements) {
      best.clear();
      for (int s = 0; s < count; s++) {
        if ((mask >> s) & 1) best.push_back(s);
      }
    }
  }
  return best;
}

void set_cover(const Json& input, Tracer& t) {
  t.legend("target", "Taken");
  t.legend("path", "Covered by a taken set");
  t.legend("rejected", "Already covered");
  const int elements = static_cast<int>(input["elements"].as_int());
  const Json& sets = input["sets"];
  std::vector<std::string> labels;
  std::vector<std::vector<int>> members;
  for (const Json& s : sets.as_array()) {
    labels.push_back(s["name"].as_string());
    std::vector<int> items;
    for (const Json& e : s["items"].as_array()) items.push_back(static_cast<int>(e.as_int()) - 1);
    members.push_back(items);
  }
  std::vector<std::string> columns;
  for (int e = 0; e < elements; e++) columns.push_back(std::to_string(e + 1));
  columns.push_back("new");
  TracedGrid table = t.table("sets", labels, columns);
  for (int s = 0; s < static_cast<int>(members.size()); s++) {
    for (int e : members[s]) table.set(s, e, 1);
  }
  t.note("Each round, count the uncovered elements in every set and take the set with the most");
  const std::vector<int> chosen = greedy_set_cover(table, members, elements, t);
  const std::vector<int> best = smallest_set_cover(members, elements);
  int largest = 0;
  for (const auto& m : members) largest = std::max(largest, static_cast<int>(m.size()));
  double bound = 0.0;
  for (int k = 1; k <= largest; k++) bound += 1.0 / k;
  t.set("smallest cover", static_cast<int>(best.size()));
  std::vector<std::string> chosen_names;
  for (int s : chosen) chosen_names.push_back(labels[s]);
  std::vector<std::string> best_names;
  for (int s : best) best_names.push_back(labels[s]);
  t.note("Greedy took " + std::to_string(chosen.size()) + " sets: " + names(chosen_names) + ". Trying every choice finds " +
         std::to_string(best.size()) + ": " + names(best_names) + ". The guarantee is a factor of at most 1 + 1/2 + ... + 1/" +
         std::to_string(largest) + " = " + decimal(bound));
}

// -- Christofides ----------------------------------------------------------------------------------

using Points = std::vector<std::pair<int, int>>;
using Pairs = std::vector<std::pair<int, int>>;

// City-block distance: a metric, so every detour is at least as long as the direct route.
int distance(const Points& points, int a, int b) {
  return std::abs(points[a].first - points[b].first) + std::abs(points[a].second - points[b].second);
}

// Prim's minimum spanning tree from point 0, as (parent, child) pairs in the order they join.
Pairs spanning_tree(const Points& points) {
  const int n = static_cast<int>(points.size());
  std::vector<bool> joined(n, false);
  std::vector<int> key(n, -1);  // the shortest link from the tree to each point, or -1
  std::vector<int> parent(n, -1);
  key[0] = 0;
  Pairs order;
  for (int step = 0; step < n; step++) {
    int u = -1;
    for (int v = 0; v < n; v++) {
      if (!joined[v] && key[v] >= 0 && (u == -1 || key[v] < key[u])) u = v;
    }
    joined[u] = true;
    if (parent[u] >= 0) order.emplace_back(parent[u], u);
    for (int v = 0; v < n; v++) {
      const int d = distance(points, u, v);
      if (!joined[v] && (key[v] < 0 || d < key[v])) {
        key[v] = d;
        parent[v] = u;
      }
    }
  }
  return order;
}

// The pairing of the odd points with the least total distance, by trying every pairing.
Pairs best_matching(const Points& points, const std::vector<int>& odd) {
  if (odd.empty()) return {};
  const int first = odd[0];
  Pairs best;
  int best_length = -1;
  for (std::size_t k = 1; k < odd.size(); k++) {
    std::vector<int> others;
    for (std::size_t i = 1; i < odd.size(); i++) {
      if (i != k) others.push_back(odd[i]);
    }
    const Pairs rest = best_matching(points, others);
    int length = distance(points, first, odd[k]);
    for (const auto& [a, b] : rest) length += distance(points, a, b);
    if (best_length == -1 || length < best_length) {
      best_length = length;
      best = {{first, odd[k]}};
      best.insert(best.end(), rest.begin(), rest.end());
    }
  }
  return best;
}

// Hierholzer's algorithm: a closed walk from point 0 that uses every link exactly once.
std::vector<int> euler_circuit(int n, const Pairs& links) {
  std::vector<std::vector<int>> around(n);  // the links at each point, by number
  for (int k = 0; k < static_cast<int>(links.size()); k++) {
    around[links[k].first].push_back(k);
    around[links[k].second].push_back(k);
  }
  std::vector<bool> used(links.size(), false);
  std::vector<std::size_t> next_link(n, 0);
  std::vector<int> stack = {0};
  std::vector<int> circuit;
  while (!stack.empty()) {
    const int u = stack.back();
    while (next_link[u] < around[u].size() && used[around[u][next_link[u]]]) next_link[u]++;
    if (next_link[u] == around[u].size()) {
      circuit.push_back(u);
      stack.pop_back();
    } else {
      const int k = around[u][next_link[u]];
      used[k] = true;
      stack.push_back(links[k].first == u ? links[k].second : links[k].first);
    }
  }
  std::reverse(circuit.begin(), circuit.end());
  return circuit;
}

int tour_length(const Points& points, const std::vector<int>& tour) {
  int length = 0;
  for (std::size_t i = 0; i < tour.size(); i++) length += distance(points, tour[i], tour[(i + 1) % tour.size()]);
  return length;
}

void permute(const Points& points, std::vector<int>& order, std::size_t k, int& best) {
  if (k == order.size()) {
    std::vector<int> tour = {0};
    tour.insert(tour.end(), order.begin(), order.end());
    const int length = tour_length(points, tour);
    if (best == -1 || length < best) best = length;
    return;
  }
  for (std::size_t i = k; i < order.size(); i++) {
    std::swap(order[k], order[i]);
    permute(points, order, k + 1, best);
    std::swap(order[k], order[i]);
  }
}

// The length of the shortest tour, by trying every order of the points after the first.
int shortest_tour(const Points& points) {
  std::vector<int> order;
  for (int p = 1; p < static_cast<int>(points.size()); p++) order.push_back(p);
  int best = -1;
  permute(points, order, 0, best);
  return best;
}

bool contains(const Pairs& pairs, int a, int b) {
  for (const auto& [x, y] : pairs) {
    if ((x == a && y == b) || (x == b && y == a)) return true;
  }
  return false;
}

void christofides(const Json& input, Tracer& t) {
  t.legend("tree", "Spanning tree");
  t.legend("frontier", "Odd degree");
  t.legend("path", "Matching");
  t.legend("done", "Tour");
  Points points;
  for (const Json& p : input["points"].as_array()) {
    points.emplace_back(static_cast<int>(p[0].as_int()), static_cast<int>(p[1].as_int()));
  }
  const int n = static_cast<int>(points.size());
  const int size = static_cast<int>(input["size"].as_int());
  TracedGraph g = t.empty_graph("g", false);
  for (int p = 0; p < n; p++) {
    g.add_node(std::string(1, static_cast<char>('A' + p)), 0.05 + 0.9 * points[p].first / size,
               0.05 + 0.9 * points[p].second / size);
  }
  t.note("Distances are city-block distances, which obey the triangle inequality. Step 1: a minimum spanning tree");
  const Pairs tree = spanning_tree(points);
  int tree_weight = 0;
  std::vector<int> degree(n, 0);
  for (const auto& [a, b] : tree) {
    g.add_edge(a, b, distance(points, a, b));
    g.mark_edge(a, b, "tree");
    tree_weight += distance(points, a, b);
    degree[a]++;
    degree[b]++;
  }
  t.set("tree", tree_weight);
  std::vector<int> odd;
  for (int p = 0; p < n; p++) {
    if (degree[p] % 2 == 1) odd.push_back(p);
  }
  for (int p : odd) g.mark_node(p, "frontier");
  t.note("Step 2: " + std::to_string(odd.size()) +
         " points have odd degree. Pair them up as cheaply as possible (tried every pairing)");
  const Pairs matching = best_matching(points, odd);
  int matching_weight = 0;
  Pairs doubled;  // tree edges that the matching uses a second time
  for (const auto& [a, b] : matching) {
    const int d = distance(points, a, b);
    matching_weight += d;
    if (contains(tree, a, b)) {
      g.label_edge(a, b, std::to_string(d) + " x2");  // the tree edge is used twice
      doubled.emplace_back(a, b);
    } else {
      g.add_edge(a, b, d);
      g.mark_edge(a, b, "path");
    }
  }
  t.set("matching", matching_weight);
  Pairs links = tree;
  links.insert(links.end(), matching.begin(), matching.end());
  const std::vector<int> circuit = euler_circuit(n, links);
  TracedSymbolList walk = t.symbol_list("Euler tour");
  t.note("Step 3: now every point has even degree, so one closed walk uses every edge once");
  for (int p : circuit) walk.append(g.label(p));
  t.note("Step 4: follow the walk, skipping points already visited. By the triangle inequality a shortcut is never longer");
  TracedSymbolList tour_list = t.symbol_list("tour");
  std::vector<bool> seen(n, false);
  std::vector<int> tour;
  for (std::size_t i = 0; i + 1 < circuit.size(); i++) {
    const int p = circuit[i];
    if (!seen[p]) {
      seen[p] = true;
      tour.push_back(p);
      tour_list.append(g.label(p));
      g.mark_node(p, "done");
    }
  }
  std::vector<std::vector<bool>> in_tour(n, std::vector<bool>(n, false));
  for (int i = 0; i < n; i++) {
    const int a = tour[i];
    const int b = tour[(i + 1) % n];
    in_tour[a][b] = true;
    in_tour[b][a] = true;
  }
  const std::vector<Edge> drawn = g.edges();
  for (const Edge& e : drawn) {
    if (in_tour[e.u][e.v]) {
      in_tour[e.u][e.v] = false;  // drawn already
      in_tour[e.v][e.u] = false;
      g.mark_edge(e.u, e.v, "done");
      if (contains(doubled, e.u, e.v)) g.clear_edge_label(e.u, e.v);
    } else {
      g.remove_edge(e.u, e.v);
    }
  }
  for (int i = 0; i < n; i++) {
    const int a = tour[i];
    const int b = tour[(i + 1) % n];
    if (in_tour[a][b]) {
      in_tour[a][b] = false;
      in_tour[b][a] = false;
      g.add_edge(a, b, distance(points, a, b));
      g.mark_edge(a, b, "done");
    }
  }
  const int length = tour_length(points, tour);
  t.set("tour", length);
  const int best = shortest_tour(points);
  t.set("shortest tour", best);
  t.note("The tree weighs at most the shortest tour (" + std::to_string(best) +
         "), the matching at most half of it, so the tour, " + std::to_string(length) +
         ", is at most 1.5 times the shortest. Trying every order: ratio " + decimal(static_cast<double>(length) / best));
}

void run(const Json& input, Tracer& t) {
  const std::string& problem = input["problem"].as_string();
  if (problem == "vertex cover") {
    vertex_cover(input, t);
  } else if (problem == "set cover") {
    set_cover(input, t);
  } else {
    christofides(input, t);
  }
}

ALGOVIZ_TOPIC("graphs/approximation-algorithms", run)

}  // namespace
