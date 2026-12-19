//! Dancing links: Knuth's Algorithm X for exact cover, on a sparse table of doubly linked nodes.
//!
//! Each 1 in the table is a node linked to its neighbours left, right, up and down. Covering an item
//! unlinks the options that contain it; uncovering puts the same nodes back in reverse order, which
//! works because a removed node still remembers its neighbours.

use algoviz::prelude::*;

/// Finds every set of options (rows) that together contain each item (column) exactly once.
///
/// Node 0 is the root, nodes 1..m head the item columns, and the rest are the 1s of the table.
/// The sizes table above the options shows how many options are still linked into each column.
struct DancingLinks<'a> {
    options: &'a TracedGrid,
    sizes: &'a mut TracedGrid,
    t: &'a Tracer,
    names: Vec<String>, // what each option is called
    left: Vec<usize>,
    right: Vec<usize>,
    up: Vec<usize>,
    down: Vec<usize>,
    column: Vec<usize>,      // the header of the node's column
    row: Vec<Option<usize>>, // the option the node belongs to (None for the root and headers)
    size: Vec<i64>,          // how many options are still linked into each column
    chosen: Vec<usize>,      // the options picked so far
    solutions: Vec<Vec<usize>>,
}

impl<'a> DancingLinks<'a> {
    fn new(options: &'a TracedGrid, sizes: &'a mut TracedGrid, t: &'a Tracer, names: Vec<String>) -> DancingLinks<'a> {
        let items = options.cols();
        let mut links = DancingLinks {
            options,
            sizes,
            t,
            names,
            left: Vec::new(),
            right: Vec::new(),
            up: Vec::new(),
            down: Vec::new(),
            column: Vec::new(),
            row: Vec::new(),
            size: vec![0; items + 1],
            chosen: Vec::new(),
            solutions: Vec::new(),
        };
        for c in 0..=items {
            // The root and the headers form one circular row; each header starts as an empty column.
            links.add_node(c, None);
            links.left[c] = if c > 0 { c - 1 } else { items };
            links.right[c] = if c < items { c + 1 } else { 0 };
        }
        for r in 0..options.rows() {
            let mut first = None; // the option's first node
            for item in 0..items {
                if options.value(r, item) == 0 {
                    continue;
                }
                let c = item + 1;
                let node = links.add_node(c, Some(r));
                match first {
                    None => first = Some(node),
                    Some(first) => {
                        // Append the node at the end of its option's circular row ...
                        links.left[node] = links.left[first];
                        links.right[node] = first;
                        let last = links.left[first];
                        links.right[last] = node;
                        links.left[first] = node;
                    }
                }
                // ... and at the bottom of its column.
                links.up[node] = links.up[c];
                links.down[node] = c;
                let bottom = links.up[c];
                links.down[bottom] = node;
                links.up[c] = node;
                links.size[c] += 1;
            }
        }
        for c in 1..=items {
            links.sizes.set(0, c - 1, links.size[c]);
        }
        links
    }

    /// Algorithm X: cover the item with the fewest options left, then try each of those options in turn.
    fn search(&mut self) {
        self.t.enter("search", &[("depth", self.chosen.len().into())]);
        if self.right[0] == 0 {
            // Every item is covered: the chosen options are an exact cover.
            let mut cover = self.chosen.clone();
            cover.sort();
            let mut names = String::new();
            for (k, &option) in cover.iter().enumerate() {
                names += if k > 0 { ", " } else { "" };
                names += &self.names[option];
            }
            self.solutions.push(cover);
            self.t.set("solutions", self.solutions.len());
            self.t.set("cover", names);
            self.t.exit();
            return;
        }
        // Choose the column with the fewest options left: the leftmost of them on a tie.
        let mut best = 0;
        let mut fewest = 0;
        let mut c = self.right[0];
        while c != 0 {
            let count = self.sizes.get(0, c - 1);
            if best == 0 || count < fewest {
                best = c;
                fewest = count;
            }
            c = self.right[c];
        }
        if fewest == 0 {
            // No option left contains this item, so nothing below here can cover it.
            self.sizes.mark(0, best - 1, "active");
            self.sizes.mark(0, best - 1, "idle");
            self.t.exit();
            return;
        }
        self.cover(best);
        let mut r = self.down[best];
        while r != best {
            self.chosen.push(self.row[r].unwrap());
            self.mark_option(r, "path");
            let mut j = self.right[r];
            while j != r {
                self.cover(self.column[j]);
                j = self.right[j];
            }
            self.search();
            let mut j = self.left[r];
            while j != r {
                self.uncover(self.column[j]);
                j = self.left[j];
            }
            self.mark_option(r, "rejected"); // still out of play while column `best` is covered
            self.chosen.pop();
            r = self.down[r];
        }
        self.uncover(best);
        self.t.exit();
    }

    /// A new node in this column and option, linked only to itself in all four directions.
    fn add_node(&mut self, column: usize, row: Option<usize>) -> usize {
        let node = self.left.len();
        self.left.push(node);
        self.right.push(node);
        self.up.push(node);
        self.down.push(node);
        self.column.push(column);
        self.row.push(row);
        node
    }

    /// Take node j out of its column. It keeps its own up and down links.
    fn unlink(&mut self, j: usize) {
        let (above, below) = (self.up[j], self.down[j]);
        self.down[above] = below;
        self.up[below] = above;
        let c = self.column[j];
        self.size[c] -= 1;
        self.options.mark(self.row[j].unwrap(), c - 1, "rejected");
        self.sizes.set(0, c - 1, self.size[c]);
    }

    /// Put node j back where it was, using the links it kept.
    fn relink(&mut self, j: usize) {
        let c = self.column[j];
        self.size[c] += 1;
        self.sizes.set(0, c - 1, self.size[c]);
        self.options.mark(self.row[j].unwrap(), c - 1, "idle");
        let (above, below) = (self.up[j], self.down[j]);
        self.down[above] = j;
        self.up[below] = j;
    }

    /// Remove column c from the header row, and every option that contains c from the other columns.
    fn cover(&mut self, c: usize) {
        self.sizes.mark(0, c - 1, "rejected");
        let (before, after) = (self.left[c], self.right[c]);
        self.right[before] = after;
        self.left[after] = before;
        let mut i = self.down[c];
        while i != c {
            self.options.mark(self.row[i].unwrap(), c - 1, "rejected");
            let mut j = self.right[i];
            while j != i {
                self.unlink(j);
                j = self.right[j];
            }
            i = self.down[i];
        }
    }

    /// Undo cover(c), visiting the nodes in exactly the opposite order.
    fn uncover(&mut self, c: usize) {
        let mut i = self.up[c];
        while i != c {
            let mut j = self.left[i];
            while j != i {
                self.relink(j);
                j = self.left[j];
            }
            self.options.mark(self.row[i].unwrap(), c - 1, "idle");
            i = self.up[i];
        }
        let (before, after) = (self.left[c], self.right[c]);
        self.right[before] = c;
        self.left[after] = c;
        self.sizes.mark(0, c - 1, "idle");
    }

    /// Mark every cell of the option that node r belongs to.
    fn mark_option(&self, r: usize, state: &str) {
        let mut j = r;
        loop {
            self.options.mark(self.row[j].unwrap(), self.column[j] - 1, state);
            j = self.right[j];
            if j == r {
                break;
            }
        }
    }
}

/// Return every exact cover of the options table, each as a sorted list of row numbers.
fn exact_covers(t: &Tracer, options: &TracedGrid, sizes: &mut TracedGrid, names: Vec<String>) -> Vec<Vec<usize>> {
    let mut links = DancingLinks::new(options, sizes, t, names);
    links.search();
    if links.solutions.is_empty() {
        t.note("Every branch ended at an item that no option left could cover: there is no exact cover");
    }
    links.solutions
}

pub fn run(input: &Json, t: &Tracer) {
    let spec = &input["options"];
    let items = spec["col_labels"].as_string_vec();
    let names = spec["row_labels"].as_string_vec();
    let mut sizes = t.table("sizes", &["size"], &items);
    let options = t.grid("options", spec);
    t.legend("path", "Chosen");
    t.legend("rejected", "Covered");
    t.legend("active", "No option left");
    exact_covers(t, &options, &mut sizes, names);
}
