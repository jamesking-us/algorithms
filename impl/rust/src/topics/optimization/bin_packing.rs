//! Bin packing: put items into as few bins of a fixed capacity as possible. Four quick rules (next fit, first
//! fit, best fit, first fit decreasing) against the lower bound and the true optimum, found by exhaustive search
//! on these small inputs.

use algoviz::prelude::*;

const RULES: [&str; 4] = ["next fit", "first fit", "best fit", "first fit decreasing"];

/// The open bin the item goes into under the rule, or None to open a new bin. `space` is the room left in each.
fn choose_bin(rule: &str, space: &[i64], size: i64) -> Option<usize> {
    if rule == "next fit" {
        // only the newest bin is still open
        return match space.last() {
            Some(&room) if room >= size => Some(space.len() - 1),
            _ => None,
        };
    }
    let mut choice: Option<usize> = None;
    for b in 0..space.len() {
        if space[b] >= size {
            if rule != "best fit" {
                return Some(b); // first fit: the first bin with room
            }
            if choice.is_none_or(|c| space[b] < space[c]) {
                choice = Some(b); // best fit: the least room that is still enough
            }
        }
    }
    choice
}

/// The positions of the items, largest first, ties in input order (insertion sort).
fn largest_first(sizes: &[i64]) -> Vec<usize> {
    let mut order: Vec<usize> = (0..sizes.len()).collect();
    for i in 1..order.len() {
        let mut k = i;
        while k > 0 && sizes[order[k - 1]] < sizes[order[k]] {
            order.swap(k - 1, k);
            k -= 1;
        }
    }
    order
}

/// The sizes in the order the rule takes them: first fit decreasing sorts them first.
fn in_order(rule: &str, sizes: &[i64]) -> Vec<i64> {
    if rule != "first fit decreasing" {
        return sizes.to_vec();
    }
    largest_first(sizes).iter().map(|&i| sizes[i]).collect()
}

/// The bins drawn on a plane: an outline per bin and a shaded box per item, with its label.
struct View<'a> {
    plane: &'a mut TracedPlane,
    capacity: i64,
    labels: Vec<String>,
    items: TracedArray,
    opened: usize,
    placed: Vec<String>,
    points: Vec<usize>,
}

impl View<'_> {
    fn open_bin(&mut self, b: usize) {
        let c = self.capacity as f64;
        let x = b as f64;
        self.plane.path(
            &format!("bin {}", b + 1),
            &[(x + 0.05, 0.0), (x + 0.95, 0.0), (x + 0.95, c), (x + 0.05, c)],
            true,
            None,
        );
        self.opened += 1;
    }

    fn place(&mut self, i: usize, b: usize, level: i64, size: i64) {
        let name = self.labels[i].clone();
        let (b, level) = (b as f64, level as f64);
        let size_f = size as f64;
        self.plane.path_fill(
            &name,
            &[
                (b + 0.15, level + 0.1),
                (b + 0.85, level + 0.1),
                (b + 0.85, level + size_f - 0.1),
                (b + 0.15, level + size_f - 0.1),
            ],
            true,
            "visited",
            true,
        );
        let point = self.plane.add_with(b + 0.5, level + size_f / 2.0, format!("{name} {size}").as_str(), "dot");
        self.points.push(point);
        self.placed.push(name);
    }

    /// Empty every bin before the next rule runs.
    fn clear(&mut self) {
        self.plane.remove_all(&self.points);
        for name in &self.placed {
            self.plane.path(name, &[], false, None);
        }
        for b in 0..self.opened {
            self.plane.path(&format!("bin {}", b + 1), &[], false, None);
        }
        self.points.clear();
        self.placed.clear();
        self.opened = 0;
    }
}

/// Place the items in order, by the rule. Returns the number of bins. `view`, if given, draws each step.
fn pack(rule: &str, sizes: &[i64], capacity: i64, mut view: Option<&mut View>) -> usize {
    let mut space: Vec<i64> = Vec::new();
    for i in 0..sizes.len() {
        if let Some(view) = view.as_deref_mut() {
            view.items.pointer("item", i);
        }
        let size = match view.as_deref_mut() {
            None => sizes[i],
            Some(view) => view.items.get(i),
        };
        let b = match choose_bin(rule, &space, size) {
            Some(b) => b,
            None => {
                space.push(capacity);
                let b = space.len() - 1;
                if let Some(view) = view.as_deref_mut() {
                    view.open_bin(b);
                }
                b
            }
        };
        if let Some(view) = view.as_deref_mut() {
            view.place(i, b, capacity - space[b], size);
        }
        space[b] -= size;
    }
    if let Some(view) = view {
        view.items.pointer("item", -1);
    }
    space.len()
}

fn place_rest(order: &[i64], capacity: i64, i: usize, space: &mut Vec<i64>, best: &mut usize) {
    if space.len() >= *best {
        return;
    }
    if i == order.len() {
        *best = space.len();
        return;
    }
    for b in 0..space.len() {
        if space[b] >= order[i] {
            space[b] -= order[i];
            place_rest(order, capacity, i + 1, space, best);
            space[b] += order[i];
        }
    }
    space.push(capacity - order[i]);
    place_rest(order, capacity, i + 1, space, best);
    space.pop();
}

/// The optimum, by trying every bin for every item, largest first, and cutting off branches that cannot win.
fn fewest_bins(sizes: &[i64], capacity: i64) -> usize {
    let mut order = sizes.to_vec();
    order.sort_by(|a, b| b.cmp(a));
    let mut best = order.len();
    let mut space = Vec::new();
    place_rest(&order, capacity, 0, &mut space, &mut best);
    best
}

/// Pack the items by each rule in turn and return the number of bins each one used.
fn bin_packing(sizes: &[i64], capacity: i64, t: &Tracer) -> Vec<usize> {
    let n = sizes.len();
    let labels: Vec<String> = (0..n).map(|i| ((b'a' + i as u8) as char).to_string()).collect();
    let mut widest = 0;
    for rule in RULES {
        widest = widest.max(pack(rule, &in_order(rule, sizes), capacity, None));
    }
    let mut plane = t.plane(
        "bins",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(widest)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(capacity)),
            ("x_label", Json::from("bin")),
            ("y_label", Json::from("space used")),
        ]),
    );
    let mut rows: Vec<&str> = RULES.to_vec();
    rows.push("lower bound");
    rows.push("optimum");
    let mut table = t.table("bins used", &rows, &["bins"]);
    let total: i64 = sizes.iter().sum();
    let lower = (total + capacity - 1) / capacity;
    table.set(4, 0, lower);
    t.note(format!("Total size {total}, capacity {capacity}: no packing can use fewer than {lower} bins"));
    let items = t.labelled_array("items", sizes, &labels);
    let mut view = View {
        plane: &mut plane,
        capacity,
        labels: labels.clone(),
        items,
        opened: 0,
        placed: Vec::new(),
        points: Vec::new(),
    };
    let mut sorted_sizes = Vec::new();
    let mut sorted_labels = Vec::new();
    for i in largest_first(sizes) {
        sorted_sizes.push(sizes[i]);
        sorted_labels.push(labels[i].clone());
    }
    let mut used = Vec::new();
    for rule in RULES {
        if rule == "first fit decreasing" {
            view.labels = sorted_labels.clone();
            // made when first fit decreasing starts
            view.items = t.labelled_array("items, largest first", sorted_sizes.as_slice(), &sorted_labels);
            t.note("First fit decreasing: sort the items, largest first, then use first fit");
        }
        if rule != RULES[0] {
            view.clear();
        }
        t.set("rule", rule);
        let current: Vec<i64> = (0..n).map(|i| view.items.peek(i)).collect();
        let count = pack(rule, &current, capacity, Some(&mut view));
        table.set(used.len(), 0, count);
        used.push(count);
    }
    let best = fewest_bins(sizes, capacity);
    table.set(5, 0, best);
    for (row, &count) in used.iter().enumerate() {
        table.mark(row, 0, if count == best { "done" } else { "rejected" });
    }
    t.note(format!(
        "Trying every placement finds {best} bins. Next fit used {}, first fit {}, best fit {}, first fit decreasing {}",
        used[0], used[1], used[2], used[3]
    ));
    used
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Optimal");
    t.legend("rejected", "More than optimal");
    bin_packing(&input["items"].as_i64_vec(), input["capacity"].as_i64(), t);
}
