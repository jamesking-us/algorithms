// Percolation: open the sites of an n-by-n grid in random order until open sites join the top to the bottom.
//
// Union-find keeps track of which open sites are connected. Two extra elements, a virtual top
// joined to every open site in the first row and a virtual bottom joined to every open site in the
// last, turn "does any top site connect to any bottom site?" into one question: are the virtual
// top and the virtual bottom in the same set?
#include "algoviz/topic.h"

// Disjoint sets over 0..count-1, with union by size and path compression.
typedef struct {
  int *parent;
  int *size;
} UnionFind;

static UnionFind union_find_new(int count) {
  UnionFind u = {AV_NEW(int, count), AV_NEW(int, count)};
  for (int x = 0; x < count; x++) {
    u.parent[x] = x;
    u.size[x] = 1;
  }
  return u;
}

static int find_root(UnionFind *u, int x) {
  int root = x;
  while (u->parent[root] != root) {
    root = u->parent[root];
  }
  while (x != root) {  // path compression: point every node passed straight at the root
    const int above = u->parent[x];
    u->parent[x] = root;
    x = above;
  }
  return root;
}

static void unite(UnionFind *u, int a, int b) {
  int root_a = find_root(u, a);
  int root_b = find_root(u, b);
  if (root_a == root_b) {
    return;
  }
  if (u->size[root_a] > u->size[root_b]) {
    const int swap = root_a;
    root_a = root_b;
    root_b = swap;
  }
  u->parent[root_a] = root_b;  // the smaller tree goes under the larger
  u->size[root_b] += u->size[root_a];
}

// The sites above, right of, below and left of this one, into out; returns how many.
static int neighbours(int site, int n, int out[4]) {
  const int r = site / n;
  const int c = site % n;
  const int steps[4][2] = {{r - 1, c}, {r, c + 1}, {r + 1, c}, {r, c - 1}};
  int count = 0;
  for (int k = 0; k < 4; k++) {
    const int nr = steps[k][0];
    const int nc = steps[k][1];
    if (0 <= nr && nr < n && 0 <= nc && nc < n) {
      out[count++] = nr * n + nc;
    }
  }
  return count;
}

// Water reaches `site`: let it run on into every open site joined to it that is not yet full.
static void fill(AvGrid *grid, int n, const bool *is_open, bool *full, int site) {
  AvInts stack = {0};
  av_push(&stack, site);
  full[site] = true;
  while (stack.len > 0) {
    const int here = av_pop(&stack);
    av_grid_mark(grid, here / n + 1, here % n, "visited");
    int near[4];
    const int count = neighbours(here, n, near);
    for (int k = 0; k < count; k++) {
      const int other = near[k];
      if (is_open[other] && !full[other]) {
        full[other] = true;
        av_push(&stack, other);
      }
    }
  }
}

// Open sites in the given order until the system percolates. Returns how many were opened.
// Site s is row s / n and column s % n of the n-by-n system, drawn one row lower on the grid:
// the grid's first and last rows are the virtual top and bottom.
static int percolate(AvGrid *grid, AvTracer *t, int n, const int *order) {
  const int top = n * n;
  const int bottom = n * n + 1;
  UnionFind sets = union_find_new(n * n + 2);
  bool *is_open = AV_NEW(bool, n * n);
  bool *full = AV_NEW(bool, n * n);
  for (int c = 0; c < n; c++) {
    av_grid_mark(grid, 0, c, "visited");
    av_grid_mark(grid, n + 1, c, "target");
  }
  int opened = 0;
  for (int i = 0; i < n * n; i++) {
    const int site = order[i];
    is_open[site] = true;
    opened++;
    av_grid_mark(grid, site / n + 1, site % n, "frontier");
    av_set(t, "open sites", av_int(opened));
    if (site < n) {
      unite(&sets, site, top);
    }
    if (site >= n * (n - 1)) {
      unite(&sets, site, bottom);
    }
    int near[4];
    const int count = neighbours(site, n, near);
    for (int k = 0; k < count; k++) {
      if (is_open[near[k]]) {
        unite(&sets, site, near[k]);
      }
    }
    if (find_root(&sets, site) == find_root(&sets, top)) {
      fill(grid, n, is_open, full, site);
    }
    if (find_root(&sets, top) == find_root(&sets, bottom)) {
      for (int c = 0; c < n; c++) {
        av_grid_mark(grid, n + 1, c, "visited");
      }
      av_set(t, "fraction open", av_real((double)opened / (n * n)));
      av_notef(t, "The virtual top and bottom are in one set: the system percolates with %d of %d sites open.", opened,
               n * n);
      return opened;
    }
  }
  return opened;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *grid = av_grid(t, "sites", av_get(input, "grid"));
  const int n = av_grid_cols(grid);
  int *order = AV_NEW(int, n * n);
  for (int s = 0; s < n * n; s++) {
    order[s] = s;
  }
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  av_prng_shuffle(&prng, order, n * n);
  percolate(grid, t, n, order);
}

ALGOVIZ_TOPIC("simulation/percolation", run);
