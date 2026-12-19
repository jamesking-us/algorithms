//! A priority queue: items wait with a priority, and the one whose priority comes first is the next out.

use algoviz::prelude::*;

/// An item and the priority it waits with.
#[derive(Clone, Copy)]
struct Entry {
    item: i64,
    priority: i64,
}

/// Items, numbered from 0, each waiting with a priority, on a binary heap of fixed capacity.
///
/// Slot i of the heap holds priority[i] and, beside it, the item it belongs to, item_at[i].
/// position[item] is the slot an item is in, or -1: it is what lets change_priority find an item.
struct PriorityQueue {
    t: Tracer,
    capacity: i64,
    highest_first: bool,
    size: i64,
    priority: TracedArray,
    item_at: Vec<i64>,
    position: TracedArray,
}

impl PriorityQueue {
    /// An empty queue for items 0..item_limit-1. The highest priority is served first, or the lowest.
    fn new(t: &Tracer, capacity: i64, highest_first: bool, item_limit: i64) -> PriorityQueue {
        let queue = PriorityQueue {
            t: t.clone(),
            capacity,
            highest_first,
            size: 0,
            priority: t.array_with_layout("priority", vec![0; capacity as usize], "heap"),
            item_at: vec![0; capacity as usize],
            position: t.array("position", vec![-1; item_limit as usize]),
        };
        queue.priority.range("heap", 0, -1);
        queue.t.set("size", queue.size);
        queue
    }

    fn size(&self) -> i64 {
        self.size
    }

    /// Add an item that is not in the queue. Refused when the queue is full.
    fn push(&mut self, item: i64, priority: i64) -> bool {
        if self.size == self.capacity {
            self.t.note("The queue is full: push refused");
            return false;
        }
        let slot = self.size;
        self.priority.set(slot, priority);
        self.item_at[slot as usize] = item;
        self.position.set(item, slot);
        self.size += 1;
        self.priority.range("heap", 0, self.size - 1);
        self.t.set("size", self.size);
        self.sift_up(slot);
        true
    }

    /// The item that would be served next and its priority, or nothing if the queue is empty.
    fn peek(&mut self) -> Option<Entry> {
        if self.size == 0 {
            self.t.note("The queue is empty: nothing to peek at");
            return None;
        }
        let first = Entry { item: self.item_at[0], priority: self.priority.get(0) };
        self.t.set("first", describe(first));
        Some(first)
    }

    /// Remove and return the item that is served next and its priority, or nothing if the queue is empty.
    fn pop(&mut self) -> Option<Entry> {
        if self.size == 0 {
            self.t.note("The queue is empty: pop refused");
            return None;
        }
        let first = Entry { item: self.item_at[0], priority: self.priority.get(0) };
        self.t.set("popped", describe(first));
        let last = self.size - 1;
        if last > 0 {
            self.swap(0, last); // the last leaf takes the root's place
        }
        self.size -= 1;
        self.priority.range("heap", 0, self.size - 1);
        self.priority.set(last, 0);
        self.position.set(first.item, -1);
        self.t.set("size", self.size);
        self.sift_down(0);
        Some(first)
    }

    /// Give a waiting item a new priority and move it to where it now belongs.
    fn change_priority(&mut self, item: i64, priority: i64) -> bool {
        let slot = if 0 <= item && item < self.position.size() as i64 { self.position.get(item) } else { -1 };
        if slot == -1 {
            self.t.note(format!("Item {item} is not in the queue: nothing changes"));
            return false;
        }
        let old = self.priority.get(slot);
        self.priority.set(slot, priority);
        if (priority > old) == self.highest_first {
            self.sift_up(slot); // it is now served sooner than before
        } else {
            self.sift_down(slot);
        }
        true
    }

    /// Is the priority in slot i served before the one in slot j?
    fn before(&self, i: i64, j: i64) -> bool {
        if self.highest_first {
            return self.priority.less(j, i);
        }
        self.priority.less(i, j)
    }

    /// Exchange two slots: the priorities, the items beside them, and the items' recorded positions.
    fn swap(&mut self, i: i64, j: i64) {
        self.priority.swap(i, j);
        self.item_at.swap(i as usize, j as usize);
        self.position.set(self.item_at[i as usize], i);
        self.position.set(self.item_at[j as usize], j);
    }

    /// Let slot i rise while it is served before its parent.
    fn sift_up(&mut self, mut i: i64) {
        while i > 0 {
            let parent = (i - 1) / 2;
            if !self.before(i, parent) {
                break;
            }
            self.swap(i, parent);
            i = parent;
        }
    }

    /// Let slot i sink until neither child is served before it.
    fn sift_down(&mut self, mut i: i64) {
        while 2 * i + 1 < self.size {
            let mut child = 2 * i + 1;
            if child + 1 < self.size && self.before(child + 1, child) {
                child += 1; // the child that is served first
            }
            if !self.before(child, i) {
                break;
            }
            self.swap(i, child);
            i = child;
        }
    }
}

fn describe(entry: Entry) -> String {
    format!("item {}, priority {}", entry.item, entry.priority)
}

/// Merge sorted lists into one: keep the head of every list in a queue and always take the smallest.
fn merge_sorted(lists: &[Vec<i64>], t: &Tracer) -> Vec<i64> {
    let count = lists.len();
    let mut starts: Vec<i64> = Vec::new(); // where each list begins in the row that shows them end to end
    let mut row: Vec<i64> = Vec::new();
    for values in lists {
        starts.push(row.len() as i64);
        row.extend_from_slice(values);
    }
    let source = t.array("lists", row);
    for k in 0..count {
        if !lists[k].is_empty() {
            source.range(&format!("list {k}"), starts[k], starts[k] + lists[k].len() as i64 - 1);
        }
    }
    let mut queue = PriorityQueue::new(t, count as i64, false, count as i64);
    let mut merged = t.list::<i64>("merged");
    let mut taken = vec![0i64; count]; // how many values have been taken from each list
    for k in 0..count {
        if !lists[k].is_empty() {
            let head = source.get(starts[k]);
            source.mark(starts[k], "active");
            queue.push(k as i64, head);
        }
    }
    while queue.size() > 0 {
        let smallest = queue.pop().unwrap();
        let k = smallest.item as usize;
        let at = starts[k] + taken[k]; // where the value just taken sits in the row
        source.mark(at, "path");
        merged.append(smallest.priority);
        taken[k] += 1;
        if taken[k] < lists[k].len() as i64 {
            let head = source.get(at + 1); // the next head of the same list
            source.mark(at + 1, "active");
            queue.push(k as i64, head);
        }
    }
    merged.items().to_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    if input.contains("lists") {
        let lists: Vec<Vec<i64>> = input["lists"].as_array().iter().map(|values| values.as_i64_vec()).collect();
        merge_sorted(&lists, t);
        return;
    }
    let operations = &input["operations"];
    let mut pushes = 0;
    for operation in operations.as_array() {
        if operation[0].as_str() == "push" {
            pushes += 1;
        }
    }
    let mut queue = PriorityQueue::new(t, input["capacity"].as_i64(), input["first"].as_str() == "highest", pushes);
    let mut next_item = 0; // each push gets the next item number, like a ticket
    for operation in operations.as_array() {
        match operation[0].as_str() {
            "push" => {
                queue.push(next_item, operation[1].as_i64());
                next_item += 1;
            }
            "pop" => {
                queue.pop();
            }
            "peek" => {
                queue.peek();
            }
            "change_priority" => {
                queue.change_priority(operation[1].as_i64(), operation[2].as_i64());
            }
            _ => {}
        }
    }
}
