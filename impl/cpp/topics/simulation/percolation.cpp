// Percolation: open the sites of an n-by-n grid in random order until open sites join the top to the bottom.
//
// Union-find keeps track of which open sites are connected. Two extra elements, a virtual top
// joined to every open site in the first row and a virtual bottom joined to every open site in the
// last, turn "does any top site connect to any bottom site?" into one question: are the virtual
// top and the virtual bottom in the same set?
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Disjoint sets over 0..count-1, with union by size and path compression.
class UnionFind {
 public:
  explicit UnionFind(int count) : parent_(count), size_(count, 1) {
    for (int x = 0; x < count; x++) {
      parent_[x] = x;
    }
  }

  int find(int x) {
    int root = x;
    while (parent_[root] != root) {
      root = parent_[root];
    }
    while (x != root) {  // path compression: point every node passed straight at the root
      const int above = parent_[x];
      parent_[x] = root;
      x = above;
    }
    return root;
  }

  void unite(int a, int b) {
    int root_a = find(a);
    int root_b = find(b);
    if (root_a == root_b) {
      return;
    }
    if (size_[root_a] > size_[root_b]) {
      std::swap(root_a, root_b);
    }
    parent_[root_a] = root_b;  // the smaller tree goes under the larger
    size_[root_b] += size_[root_a];
  }

 private:
  std::vector<int> parent_;
  std::vector<int> size_;
};

// The sites above, right of, below and left of this one.
std::vector<int> neighbours(int site, int n) {
  const int r = site / n;
  const int c = site % n;
  const std::pair<int, int> steps[] = {{r - 1, c}, {r, c + 1}, {r + 1, c}, {r, c - 1}};
  std::vector<int> out;
  for (const auto& [nr, nc] : steps) {
    if (0 <= nr && nr < n && 0 <= nc && nc < n) {
      out.push_back(nr * n + nc);
    }
  }
  return out;
}

// Water reaches `site`: let it run on into every open site joined to it that is not yet full.
void fill(TracedGrid& grid, int n, const std::vector<bool>& is_open, std::vector<bool>& full, int site) {
  std::vector<int> stack = {site};
  full[site] = true;
  while (!stack.empty()) {
    const int here = stack.back();
    stack.pop_back();
    grid.mark(here / n + 1, here % n, "visited");
    for (int other : neighbours(here, n)) {
      if (is_open[other] && !full[other]) {
        full[other] = true;
        stack.push_back(other);
      }
    }
  }
}

// Open sites in the given order until the system percolates. Returns how many were opened.
// Site s is row s / n and column s % n of the n-by-n system, drawn one row lower on the grid:
// the grid's first and last rows are the virtual top and bottom.
int percolate(TracedGrid& grid, Tracer& t, int n, const std::vector<int>& order) {
  const int top = n * n;
  const int bottom = n * n + 1;
  UnionFind sets(n * n + 2);
  std::vector<bool> is_open(n * n, false);
  std::vector<bool> full(n * n, false);
  for (int c = 0; c < n; c++) {
    grid.mark(0, c, "visited");
    grid.mark(n + 1, c, "target");
  }
  int opened = 0;
  for (int site : order) {
    is_open[site] = true;
    opened++;
    grid.mark(site / n + 1, site % n, "frontier");
    t.set("open sites", opened);
    if (site < n) {
      sets.unite(site, top);
    }
    if (site >= n * (n - 1)) {
      sets.unite(site, bottom);
    }
    for (int other : neighbours(site, n)) {
      if (is_open[other]) {
        sets.unite(site, other);
      }
    }
    if (sets.find(site) == sets.find(top)) {
      fill(grid, n, is_open, full, site);
    }
    if (sets.find(top) == sets.find(bottom)) {
      for (int c = 0; c < n; c++) {
        grid.mark(n + 1, c, "visited");
      }
      t.set("fraction open", static_cast<double>(opened) / (n * n));
      t.note("The virtual top and bottom are in one set: the system percolates with " + std::to_string(opened) +
             " of " + std::to_string(n * n) + " sites open.");
      return opened;
    }
  }
  return opened;
}

void run(const Json& input, Tracer& t) {
  TracedGrid grid = t.grid("sites", input["grid"]);
  const int n = grid.cols();
  std::vector<int> order(n * n);
  for (int s = 0; s < n * n; s++) {
    order[s] = s;
  }
  Prng(static_cast<std::uint64_t>(input["seed"].as_int())).shuffle(order);
  percolate(grid, t, n, order);
}

ALGOVIZ_TOPIC("simulation/percolation", run)

}  // namespace
