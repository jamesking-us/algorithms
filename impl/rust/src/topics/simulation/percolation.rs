//! Percolation: open the sites of an n-by-n grid in random order until open sites join the top to the bottom.
//!
//! Union-find keeps track of which open sites are connected. Two extra elements, a virtual top
//! joined to every open site in the first row and a virtual bottom joined to every open site in the
//! last, turn "does any top site connect to any bottom site?" into one question: are the virtual
//! top and the virtual bottom in the same set?

use algoviz::prelude::*;

/// Disjoint sets over 0..count-1, with union by size and path compression.
struct UnionFind {
    parent: Vec<usize>,
    size: Vec<usize>,
}

impl UnionFind {
    fn new(count: usize) -> UnionFind {
        UnionFind { parent: (0..count).collect(), size: vec![1; count] }
    }

    fn find(&mut self, mut x: usize) -> usize {
        let mut root = x;
        while self.parent[root] != root {
            root = self.parent[root];
        }
        while x != root {
            // path compression: point every node passed straight at the root
            let above = self.parent[x];
            self.parent[x] = root;
            x = above;
        }
        root
    }

    fn unite(&mut self, a: usize, b: usize) {
        let mut root_a = self.find(a);
        let mut root_b = self.find(b);
        if root_a == root_b {
            return;
        }
        if self.size[root_a] > self.size[root_b] {
            std::mem::swap(&mut root_a, &mut root_b);
        }
        self.parent[root_a] = root_b; // the smaller tree goes under the larger
        self.size[root_b] += self.size[root_a];
    }
}

/// The sites above, right of, below and left of this one.
fn neighbours(site: usize, n: usize) -> Vec<usize> {
    let r = (site / n) as i64;
    let c = (site % n) as i64;
    let n = n as i64;
    let steps = [(r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)];
    let mut out = Vec::new();
    for (nr, nc) in steps {
        if 0 <= nr && nr < n && 0 <= nc && nc < n {
            out.push((nr * n + nc) as usize);
        }
    }
    out
}

/// Water reaches `site`: let it run on into every open site joined to it that is not yet full.
fn fill(grid: &TracedGrid, n: usize, is_open: &[bool], full: &mut [bool], site: usize) {
    let mut stack = vec![site];
    full[site] = true;
    while let Some(here) = stack.pop() {
        grid.mark(here / n + 1, here % n, "visited");
        for other in neighbours(here, n) {
            if is_open[other] && !full[other] {
                full[other] = true;
                stack.push(other);
            }
        }
    }
}

/// Open sites in the given order until the system percolates. Returns how many were opened.
/// Site s is row s / n and column s % n of the n-by-n system, drawn one row lower on the grid:
/// the grid's first and last rows are the virtual top and bottom.
fn percolate(grid: &TracedGrid, t: &Tracer, n: usize, order: &[usize]) -> usize {
    let top = n * n;
    let bottom = n * n + 1;
    let mut sets = UnionFind::new(n * n + 2);
    let mut is_open = vec![false; n * n];
    let mut full = vec![false; n * n];
    for c in 0..n {
        grid.mark(0, c, "visited");
        grid.mark(n + 1, c, "target");
    }
    let mut opened = 0;
    for &site in order {
        is_open[site] = true;
        opened += 1;
        grid.mark(site / n + 1, site % n, "frontier");
        t.set("open sites", opened);
        if site < n {
            sets.unite(site, top);
        }
        if site >= n * (n - 1) {
            sets.unite(site, bottom);
        }
        for other in neighbours(site, n) {
            if is_open[other] {
                sets.unite(site, other);
            }
        }
        if sets.find(site) == sets.find(top) {
            fill(grid, n, &is_open, &mut full, site);
        }
        if sets.find(top) == sets.find(bottom) {
            for c in 0..n {
                grid.mark(n + 1, c, "visited");
            }
            t.set("fraction open", opened as f64 / (n * n) as f64);
            t.note(format!(
                "The virtual top and bottom are in one set: the system percolates with {} of {} sites open.",
                opened,
                n * n
            ));
            return opened;
        }
    }
    opened
}

pub fn run(input: &Json, t: &Tracer) {
    let grid = t.grid("sites", &input["grid"]);
    let n = grid.cols();
    let mut order: Vec<usize> = (0..n * n).collect();
    Prng::new(input["seed"].as_i64() as u64).shuffle(&mut order);
    percolate(&grid, t, n, &order);
}
