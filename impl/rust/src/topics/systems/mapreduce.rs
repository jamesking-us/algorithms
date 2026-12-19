//! MapReduce, counting words. Each map task reads one split of the input and emits a pair (word, 1)
//! for every word; a combiner, if used, adds up the pairs of one task before they leave it. A partition
//! function, hash(word) mod R, sends every pair for a word to the same one of R reducers. Each reducer
//! sorts the pairs it received by word, so equal words sit together, and adds up each word's counts. The
//! job ends when the slowest reducer does. Near the end of the map phase the master starts a backup copy
//! of a task that is still running, and takes whichever copy finishes first.

use algoviz::prelude::*;

const INPUT: usize = 0; // the columns of the tasks table
const PER_ITEM: usize = 1;
const START: usize = 2;
const FINISH: usize = 3;

/// The 32-bit FNV-1a hash of an ASCII string.
fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2166136261;
    for ch in text.bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619);
    }
    h
}

fn partition(word: &str, reducers: usize) -> usize {
    (fnv1a(word) % reducers as u32) as usize
}

fn split_words(document: &str) -> Vec<String> {
    document.split(' ').map(|w| w.to_string()).collect()
}

fn bucket_labels(reducers: usize) -> Vec<String> {
    (0..reducers).map(|r| format!("reducer {r}")).collect()
}

fn task_labels(maps: usize, reducers: usize) -> Vec<String> {
    let mut out = Vec::new();
    for m in 0..maps {
        out.push(format!("M{}", m + 1));
    }
    for r in 0..reducers {
        out.push(format!("R{r}"));
    }
    out
}

fn word_at<'p>(pairs: &'p [(String, i64)], order: &[usize], k: usize) -> &'p str {
    &pairs[order[k]].0
}

struct Job<'a> {
    t: &'a Tracer,
    documents: Vec<String>,
    maps: usize,
    split: TracedText,
    shuffle: TracedBuckets,
    received: Vec<Vec<(String, i64)>>, // each bucket's pairs
    tasks: TracedGrid,
    counts: TracedGrid,
    output: Vec<(String, i64)>,
}

impl<'a> Job<'a> {
    fn new(documents: &[String], reducers: usize, t: &'a Tracer) -> Job<'a> {
        let maps = documents.len();
        let split = t.text("split", "");
        let shuffle = t.labelled_buckets("shuffle", reducers, &bucket_labels(reducers));
        let tasks = t.table("tasks", &task_labels(maps, reducers), &["input", "per item", "start", "finish"]);
        let counts = t.table("counts", &[] as &[&str], &["reducer", "count"]);
        Job {
            t,
            documents: documents.to_vec(),
            maps,
            split,
            shuffle,
            received: vec![Vec::new(); reducers],
            tasks,
            counts,
            output: Vec::new(),
        }
    }

    fn maps(&self) -> usize {
        self.maps
    }

    fn received(&self, r: usize) -> i64 {
        self.received[r].len() as i64
    }

    fn output(&self) -> &[(String, i64)] {
        &self.output
    }

    /// Read one split and emit its pairs. Return how many pairs left the task.
    fn map_task(&mut self, m: usize, combiner: bool) -> i64 {
        let document = self.documents[m].clone();
        self.split.clear();
        self.split.append(&document);
        let words = split_words(&document);
        let mut local_words: Vec<String> = Vec::new(); // with a combiner: each word once, in order of first appearance
        let mut local_counts: Vec<i64> = Vec::new();
        let mut start = 0i64;
        for word in &words {
            let length = word.len() as i64;
            self.split.range("word", start, start + length - 1);
            start += length + 1;
            if !combiner {
                self.emit(m, word, 1);
                continue;
            }
            if let Some(found) = local_words.iter().position(|w| w == word) {
                local_counts[found] += 1;
            } else {
                local_words.push(word.clone());
                local_counts.push(1);
            }
        }
        self.split.range("word", 1, 0);
        if !combiner {
            return words.len() as i64;
        }
        for k in 0..local_words.len() {
            self.emit(m, &local_words[k], local_counts[k]);
        }
        local_words.len() as i64
    }

    /// Each map task runs on its own worker for words[m] * speeds[m] ticks. With backup tasks, once only
    /// one task is still running, the worker that finished first runs a second copy of it. Return the time
    /// the map phase ends.
    fn schedule_maps(&mut self, words: &[i64], speeds: &[i64], backup: bool) -> i64 {
        let mut finish = Vec::new();
        for m in 0..self.maps {
            finish.push(words[m] * speeds[m]);
        }
        for m in 0..self.maps {
            self.tasks.set(m, FINISH, finish[m]);
        }
        let end = *finish.iter().max().unwrap();
        if !backup || self.maps < 2 {
            return end;
        }
        let last = finish.iter().position(|&x| x == end).unwrap();
        let mut launch = 0; // when every task but the last has finished
        let mut idle = 0; // the worker that has been idle longest
        for m in 0..self.maps {
            if m != last {
                launch = launch.max(finish[m]);
            }
            if finish[m] < finish[idle] {
                idle = m;
            }
        }
        let copy = launch + words[last] * speeds[idle];
        let row = self.tasks.add_labelled_row(&format!("backup of M{}", last + 1));
        self.tasks.set(row, INPUT, words[last]);
        self.tasks.set(row, PER_ITEM, speeds[idle]);
        self.tasks.set(row, START, launch);
        self.tasks.set(row, FINISH, copy);
        if copy < end {
            self.tasks.mark(last, FINISH, "rejected");
            self.tasks.mark(row, FINISH, "done");
            self.t.note(format!(
                "At tick {launch} only M{} is still running: a backup copy on the worker that ran M{} finishes at {copy}, before the original would at {end}, so the original is killed",
                last + 1,
                idle + 1
            ));
            return copy;
        }
        self.tasks.mark(row, FINISH, "rejected");
        self.t.note(format!(
            "The backup copy of M{} would finish at {copy}, no sooner than the original: it is wasted work",
            last + 1
        ));
        end
    }

    /// Sort reducer r's pairs by word and add up each word's counts, one tick per pair. Return when the
    /// reducer finishes.
    fn reduce(&mut self, r: usize, start: i64) -> i64 {
        let pairs = &self.received[r];
        let n = pairs.len();
        let row = self.maps + r;
        self.shuffle.probe(r);
        self.tasks.set(row, START, start);
        self.tasks.set(row, FINISH, start + n as i64);
        let mut order: Vec<usize> = (0..n).collect();
        for i in 1..n {
            // insertion sort by word: stable, so equal words keep their order
            let mut j = i;
            while j > 0 && word_at(pairs, &order, j - 1) > word_at(pairs, &order, j) {
                order.swap(j - 1, j);
                j -= 1;
            }
        }
        let mut k = 0;
        while k < n {
            let word = word_at(pairs, &order, k).to_string();
            let mut total = 0;
            while k < n && word_at(pairs, &order, k) == word {
                let i = order[k];
                self.shuffle.key(r, i);
                total += pairs[i].1;
                k += 1;
            }
            let out = self.counts.add_labelled_row(&word);
            self.counts.set(out, 0, r);
            self.counts.set(out, 1, total);
            self.output.push((word, total));
        }
        self.shuffle.mark(r, "done");
        start + n as i64
    }

    /// Send a pair to the reducer its word belongs to. Its entry is keyed by the map task.
    fn emit(&mut self, m: usize, word: &str, count: i64) {
        let r = partition(word, self.shuffle.count());
        self.shuffle.put_value_labelled(r, m + 1, count, word);
        self.received[r].push((word.to_string(), count));
    }
}

/// Count the words of the documents. Return (word, count) for every word, reducer by reducer, each
/// reducer's words in sorted order.
fn mapreduce(
    documents: &[String],
    reducers: usize,
    combiner: bool,
    speeds: &[i64],
    backup: bool,
    t: &Tracer,
) -> Vec<(String, i64)> {
    let mut job = Job::new(documents, reducers, t);
    let mut words = Vec::new();
    let mut all_words = 0;
    for document in documents {
        words.push(split_words(document).len() as i64);
        all_words += words[words.len() - 1];
    }
    let mut shuffled = 0;
    for m in 0..job.maps() {
        t.set("task", format!("M{}", m + 1));
        job.tasks.set(m, INPUT, words[m]);
        job.tasks.set(m, PER_ITEM, speeds[m]);
        job.tasks.set(m, START, 0);
        shuffled += job.map_task(m, combiner);
        t.set("pairs shuffled", shuffled);
    }
    t.set("task", Json::Null);
    if combiner {
        t.note(format!("With the combiner {shuffled} pairs cross the network; without it there would be {all_words}"));
    }
    let map_end = job.schedule_maps(&words, speeds, backup);
    t.set("map phase ends", map_end);
    let mut heaviest = 0;
    for r in 0..reducers {
        let received = job.received(r);
        let maps = job.maps();
        job.tasks.set(maps + r, INPUT, received);
        job.tasks.set(maps + r, PER_ITEM, 1);
        if job.received(r) > job.received(heaviest) {
            heaviest = r;
        }
    }
    if 2 * job.received(heaviest) * reducers as i64 > 3 * shuffled {
        // more than half as much again as its fair share
        t.note(format!(
            "Reducer {heaviest} receives {} of the {shuffled} pairs: the job must wait for it",
            job.received(heaviest)
        ));
    }
    let mut job_end = map_end;
    for r in 0..reducers {
        job_end = job_end.max(job.reduce(r, map_end));
    }
    t.set("job ends", job_end);
    job.output().to_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Reduced");
    t.legend("rejected", "Killed");
    let documents = input["documents"].as_string_vec();
    mapreduce(
        &documents,
        input["reducers"].as_i64() as usize,
        input["combiner"].as_bool(),
        &input["speeds"].as_i64_vec(),
        input["backup"].as_bool(),
        t,
    );
}
