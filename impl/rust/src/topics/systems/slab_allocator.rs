//! Slab allocator: memory for small objects of a few fixed sizes. Each size has a cache, and a
//! cache takes whole pages, called slabs, each cut into equal slots for its objects. A cache keeps its
//! slabs on three lists: full, partial and empty. An allocation uses a partial slab first, then an
//! empty one, and only then takes a new page; a free can move a slab from full to partial or from
//! partial to empty. Empty slabs stay with their cache, ready for reuse, until a reclaim gives their
//! pages back.

use std::collections::BTreeMap;

use algoviz::prelude::*;

// the lists of each cache
const FULL: usize = 0;
const PARTIAL: usize = 1;
const EMPTY: usize = 2;
const SIZE: usize = 0; // column 0 of the pages table shows which cache owns the page

struct Slab {
    page: usize,
    objects: Vec<String>, // the object in each slot, "" if it is free
}

impl Slab {
    fn in_use(&self) -> i64 {
        self.objects.iter().filter(|name| !name.is_empty()).count() as i64
    }

    fn full(&self) -> bool {
        !self.objects.iter().any(|name| name.is_empty())
    }
}

/// One row of buckets per kind of list, with a bucket for each cache.
fn list_views(t: &Tracer, sizes: &[i64]) -> Vec<TracedBuckets> {
    let sizes_shown: Vec<String> = sizes.iter().map(|size| size.to_string()).collect();
    ["full", "partial", "empty"]
        .iter()
        .map(|kind| t.labelled_buckets(&format!("{kind} slabs"), sizes.len(), &sizes_shown))
        .collect()
}

fn page_labels(pages: i64) -> Vec<String> {
    (0..pages).map(|p| format!("page {p}")).collect()
}

fn slot_labels(most: i64) -> Vec<String> {
    let mut labels = vec!["size".to_string()];
    for s in 0..most {
        labels.push(s.to_string());
    }
    labels
}

/// Where an object is: its slab, slot and cache.
#[derive(Clone, Copy)]
struct Place {
    slab: usize,
    slot: usize,
    cache: usize,
}

struct SlabAllocator {
    sizes: Vec<i64>,
    page_size: i64,
    t: Tracer,
    views: Vec<TracedBuckets>, // full, partial and empty slabs
    pages: TracedGrid,
    lists: Vec<[Vec<usize>; 3]>, // cache -> list -> slabs, as on screen
    owner: Vec<Option<usize>>,   // the cache that owns each page, None if it is free
    slabs: Vec<Slab>,
    places: BTreeMap<String, Place>, // object -> its slab, slot and cache
}

impl SlabAllocator {
    fn new(sizes: Vec<i64>, page_size: i64, pages: i64, t: &Tracer) -> SlabAllocator {
        let views = list_views(t, &sizes);
        let table = t.table("pages", &page_labels(pages), &slot_labels(page_size / sizes[0]));
        let caches = sizes.len();
        SlabAllocator {
            sizes,
            page_size,
            t: t.clone(),
            views,
            pages: table,
            lists: (0..caches).map(|_| [Vec::new(), Vec::new(), Vec::new()]).collect(),
            owner: vec![None; pages as usize],
            slabs: Vec::new(),
            places: BTreeMap::new(),
        }
    }

    /// Place an object of `size` bytes in the smallest cache that fits it.
    fn alloc(&mut self, name: &str, size: i64) -> bool {
        let mut cache = 0;
        while cache < self.sizes.len() && self.sizes[cache] < size {
            cache += 1;
        }
        if cache == self.sizes.len() {
            self.t.note(format!("No cache holds objects of {size} bytes: {name} fails"));
            return false;
        }
        self.t.set("cache", self.sizes[cache]);
        self.views[PARTIAL].probe(cache);
        let slab = if !self.lists[cache][PARTIAL].is_empty() {
            self.lists[cache][PARTIAL][0]
        } else {
            self.views[EMPTY].probe(cache);
            if self.lists[cache][EMPTY].is_empty() && self.new_slab(cache).is_none() {
                self.t.note(format!(
                    "Every page belongs to a slab and the {}-byte cache has no free slot: {name} fails",
                    self.sizes[cache]
                ));
                return false;
            }
            let slab = self.lists[cache][EMPTY][0];
            self.move_slab(slab, cache, EMPTY, PARTIAL);
            slab
        };
        let slot = self.slabs[slab].objects.iter().position(|name| name.is_empty()).unwrap();
        self.slabs[slab].objects[slot] = name.to_string();
        let page = self.slabs[slab].page;
        self.pages.set_text(page, slot + 1, name);
        self.pages.mark(page, slot + 1, "done");
        self.places.insert(name.to_string(), Place { slab, slot, cache });
        if self.slabs[slab].full() {
            self.move_slab(slab, cache, PARTIAL, FULL);
        } else {
            self.show_count(slab, cache, PARTIAL);
        }
        true
    }

    /// Give an object's slot back to its slab. A name that holds no object is ignored.
    fn free(&mut self, name: &str) {
        let Some(Place { slab, slot, cache }) = self.places.remove(name) else {
            return;
        };
        let was_full = self.slabs[slab].full();
        self.slabs[slab].objects[slot] = String::new();
        let page = self.slabs[slab].page;
        self.pages.clear(page, slot + 1);
        self.pages.mark(page, slot + 1, "frontier");
        if was_full {
            self.move_slab(slab, cache, FULL, PARTIAL);
        }
        if self.slabs[slab].in_use() == 0 {
            self.move_slab(slab, cache, PARTIAL, EMPTY);
        } else if !was_full {
            self.show_count(slab, cache, PARTIAL);
        }
    }

    /// Give the pages of every empty slab back. Return how many were freed.
    fn reclaim(&mut self) -> i64 {
        let mut freed = 0;
        for cache in 0..self.sizes.len() {
            self.views[EMPTY].probe(cache);
            while !self.lists[cache][EMPTY].is_empty() {
                let slab = self.lists[cache][EMPTY].remove(0);
                self.views[EMPTY].remove(cache, 0);
                let page = self.slabs[slab].page;
                self.pages.clear(page, SIZE);
                for slot in 0..self.slabs[slab].objects.len() {
                    self.pages.mark(page, slot + 1, "idle");
                }
                self.owner[page] = None;
                freed += 1;
            }
        }
        self.t.note(format!("Reclaim: {freed} empty slabs give their pages back"));
        freed
    }

    fn index_of(&self, slab: usize, cache: usize, kind: usize) -> usize {
        self.lists[cache][kind].iter().position(|&s| s == slab).unwrap()
    }

    /// Move a slab from one of its cache's lists to the end of another.
    fn move_slab(&mut self, slab: usize, cache: usize, source: usize, target: usize) {
        let index = self.index_of(slab, cache, source);
        self.lists[cache][source].remove(index);
        self.views[source].remove(cache, index);
        self.lists[cache][target].push(slab);
        let page = self.slabs[slab].page;
        let in_use = self.slabs[slab].in_use();
        self.views[target].put_value_labelled(cache, page, in_use, &format!("p{page}"));
    }

    /// Update the count of objects in use shown beside a slab on its list.
    fn show_count(&mut self, slab: usize, cache: usize, kind: usize) {
        let index = self.index_of(slab, cache, kind);
        let in_use = self.slabs[slab].in_use();
        self.views[kind].set_value(cache, index, in_use);
    }

    /// Take the lowest free page and cut it into slots for the cache's objects.
    fn new_slab(&mut self, cache: usize) -> Option<usize> {
        let page = self.owner.iter().position(|o| o.is_none())?;
        self.owner[page] = Some(cache);
        let slots = (self.page_size / self.sizes[cache]) as usize;
        self.slabs.push(Slab { page, objects: vec![String::new(); slots] });
        let slab = self.slabs.len() - 1;
        self.pages.set(page, SIZE, self.sizes[cache]);
        for slot in 0..slots {
            self.pages.mark(page, slot + 1, "frontier"); // a free slot
        }
        self.lists[cache][EMPTY].push(slab);
        self.views[EMPTY].put_value_labelled(cache, page, 0, &format!("p{page}"));
        Some(slab)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Free slot");
    t.legend("done", "In use");
    let mut allocator =
        SlabAllocator::new(input["sizes"].as_i64_vec(), input["page_size"].as_i64(), input["pages"].as_i64(), t);
    for op in input["ops"].as_array() {
        let kind = op[0].as_str();
        if kind == "alloc" {
            allocator.alloc(op[1].as_str(), op[2].as_i64());
        } else if kind == "free" {
            allocator.free(op[1].as_str());
        } else {
            allocator.reclaim();
        }
    }
}
