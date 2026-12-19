//! External merge sort: sort data that does not fit in memory by sorting memory-sized chunks, then merging them.

use algoviz::prelude::*;

/// The first and last position of a sorted run on a disk.
#[derive(Clone, Copy)]
struct Run {
    first: i64,
    last: i64,
}

/// What a run is called on screen: "1st run" is the leftmost on its disk.
fn run_name(index: usize) -> String {
    const SUFFIXES: [&str; 3] = ["st", "nd", "rd"];
    format!("{}{} run", index + 1, if index < 3 { SUFFIXES[index] } else { "th" })
}

/// Sort a[0..n-1] in memory. Any in-memory sort will do here.
fn insertion_sort(a: &mut TracedArray, n: i64) {
    for i in 1..n {
        let mut j = i;
        while j > 0 && a.less(j, j - 1) {
            a.swap(j - 1, j);
            j -= 1;
        }
    }
}

/// The data is on a disk and only `memory_size` values fit in memory at once.
///
/// A merge takes up to `fan_in` runs at a time. It keeps the front value of each in memory and
/// uses the slots that are left as an output buffer, so it needs 2 <= fan_in < memory_size.
struct ExternalMergeSort {
    t: Tracer,
    n: i64,
    disks: [TracedArray; 2], // disk A and disk B
    memory: TracedArray,
    memory_size: i64,
    fan_in: i64,
    passes: i64,
    reads: i64,  // values read from a disk
    writes: i64, // values written to a disk
}

impl ExternalMergeSort {
    /// The data starts on disk A. Each merge pass reads one disk and writes the other.
    fn new(t: &Tracer, values: Vec<i64>, memory_size: i64, fan_in: i64) -> ExternalMergeSort {
        let n = values.len() as i64;
        let disk_a = t.array("disk A", values);
        let disk_b = t.array("disk B", vec![0; n as usize]);
        let memory = t.array("memory", vec![0; memory_size as usize]);
        disk_b.extent(0, n);
        memory.extent(0, memory_size);
        ExternalMergeSort {
            t: t.clone(),
            n,
            disks: [disk_a, disk_b],
            memory,
            memory_size,
            fan_in,
            passes: 0,
            reads: 0,
            writes: 0,
        }
    }

    /// Sort the data and return which disk it ends up on: 0 for A, 1 for B.
    fn sort(&mut self) -> usize {
        let mut runs = self.make_runs();
        let mut source = 0;
        while runs.len() > 1 {
            runs = self.merge_pass(source, &runs);
            source = 1 - source;
        }
        let result = &self.disks[source];
        if self.n > 0 {
            result.range(&run_name(0), 0, -1);
        }
        for i in 0..self.n {
            result.mark(i, "done");
        }
        source
    }

    /// Pass 1: read a memory-load at a time, sort it in memory and write it back as a run.
    fn make_runs(&mut self) -> Vec<Run> {
        self.start_pass("read the input one memory-load at a time, sort it, and write it back as a run");
        let mut runs = Vec::new();
        let mut lo = 0;
        while lo < self.n {
            let hi = (lo + self.memory_size).min(self.n) - 1;
            self.disks[0].range("chunk", lo, hi);
            for i in lo..=hi {
                let v = self.disks[0].get(i);
                self.memory.set(i - lo, v);
            }
            self.reads += hi - lo + 1;
            self.show_io();
            insertion_sort(&mut self.memory, hi - lo + 1);
            for i in lo..=hi {
                let v = self.memory.peek(i - lo);
                self.disks[0].set(i, v);
            }
            self.writes += hi - lo + 1;
            self.show_io();
            self.memory.extent(0, self.memory_size);
            self.disks[0].range(&run_name(runs.len()), lo, hi);
            runs.push(Run { first: lo, last: hi });
            lo += self.memory_size;
        }
        if self.n > 0 {
            self.disks[0].range("chunk", 0, -1);
        }
        runs
    }

    /// Merge the runs on one disk, fan_in at a time, into longer runs on the other. Return the new runs.
    fn merge_pass(&mut self, source: usize, runs: &[Run]) -> Vec<Run> {
        self.start_pass(&format!(
            "merge the runs {} at a time onto {}",
            self.fan_in,
            if source == 0 { "disk B" } else { "disk A" }
        ));
        let target = 1 - source;
        let mut merged = Vec::new();
        let total = runs.len() as i64;
        let mut first = 0;
        while first < total {
            let count = self.fan_in.min(total - first);
            let index = merged.len();
            merged.push(self.merge(source, runs, first as usize, count as usize, target, index));
            first += self.fan_in;
        }
        self.disks[source].extent(0, self.n); // the old runs are no longer needed: their space is free again
        merged
    }

    /// Merge runs[first .. first+count-1] of the source into one run at the same positions of the target.
    fn merge(&mut self, source: usize, runs: &[Run], first: usize, count: usize, target: usize, index: usize) -> Run {
        let start = runs[first].first;
        let end = runs[first + count - 1].last;
        let capacity = self.memory_size - count as i64; // the output buffer is whatever the run fronts leave free
        self.disks[target].range(&run_name(index), start, end); // where the merged run will be
        self.memory.range("fronts", 0, count as i64 - 1);
        self.memory.range("output buffer", count, self.memory_size - 1);
        let mut next_unread: Vec<i64> = Vec::new();
        for r in 0..count {
            next_unread.push(runs[first + r].first);
        }
        for r in 0..count {
            // slot r of memory holds the front value of the r-th of these runs
            self.read_front(source, r, first + r, next_unread[r], runs[first + r].last);
            next_unread[r] += 1;
        }
        let mut live: Vec<usize> = Vec::new(); // the runs that still have a front value in memory
        for r in 0..count {
            live.push(r);
        }
        let mut written = start; // where on the target the next value goes
        let mut buffered: i64 = 0;
        while !live.is_empty() {
            let mut best = live[0];
            for &candidate in &live[1..] {
                if self.memory.less(candidate, best) {
                    // strictly smaller, so equal values leave in the order of their runs
                    best = candidate;
                }
            }
            let v = self.memory.peek(best);
            self.memory.set(count as i64 + buffered, v);
            buffered += 1;
            if next_unread[best] <= runs[first + best].last {
                self.read_front(source, best, first + best, next_unread[best], runs[first + best].last);
                next_unread[best] += 1;
            } else {
                self.memory.mark(best, "rejected"); // this run is used up
                let at = live.iter().position(|&r| r == best).unwrap();
                live.remove(at);
            }
            if buffered == capacity || live.is_empty() {
                // the buffer is full, or nothing more is coming: write it out
                for i in 0..buffered {
                    let v = self.memory.peek(count as i64 + i);
                    self.disks[target].set(written + i, v);
                }
                self.memory.extent(count, self.memory_size);
                self.writes += buffered;
                self.show_io();
                written += buffered;
                buffered = 0;
            }
        }
        for r in 0..count {
            self.memory.mark(r, "idle");
        }
        self.memory.range("fronts", 0, -1);
        self.memory.range("output buffer", 0, -1);
        self.memory.extent(0, self.memory_size);
        Run { first: start, last: end }
    }

    /// Read the value at `position` of a run into its slot in memory. The run now starts one further on.
    fn read_front(&mut self, source: usize, slot: usize, run: usize, position: i64, last: i64) {
        let v = self.disks[source].get(position);
        self.memory.set(slot, v);
        self.reads += 1;
        self.disks[source].range(&run_name(run), position + 1, last);
    }

    fn start_pass(&mut self, what: &str) {
        self.passes += 1;
        self.t.set("passes", self.passes);
        self.t.note(format!("Pass {}: {}", self.passes, what));
    }

    fn show_io(&self) {
        self.t.set("disk I/O", format!("{} read, {} written", self.reads, self.writes));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut sorter = ExternalMergeSort::new(
        t,
        input["values"].as_i64_vec(),
        input["memory"].as_i64(),
        input["fan_in"].as_i64(),
    );
    sorter.sort();
}
