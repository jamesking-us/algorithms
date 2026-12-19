//! Extendible hashing: a directory of 2^g pointers to pages. A full page splits in two, and
//! only when the page was the sole target of its pointers does the directory double.

use algoviz::prelude::*;

const MAX_DEPTH: i64 = 4; // the directory never grows past 2^4 = 16 slots
const PAGE_NAMES: &[u8] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZ";

/// The value in base 2, padded with zeros to at least `width` digits.
fn binary(mut value: i64, width: i64) -> String {
    let mut digits = String::new();
    while value > 0 || (digits.len() as i64) < width {
        digits.insert(0, char::from(b'0' + value.rem_euclid(2) as u8));
        value = value.div_euclid(2);
    }
    if digits.is_empty() { "0".to_string() } else { digits }
}

fn page_name(page: i64) -> String {
    (PAGE_NAMES[page as usize] as char).to_string()
}

/// A set of non-negative integers kept in pages of `capacity` keys each.
///
/// The directory has 2^depth slots. Slot s points to the page holding every key whose last
/// `depth` bits are s. A page with local depth d is shared by the 2^(depth - d) slots that
/// agree with it in their last d bits. The hash of a key is the key itself, so the bits that
/// choose a slot are plain to see.
struct ExtendibleHashTable {
    t: Tracer,
    capacity: usize,
    depth: i64,      // the global depth: the directory has 2^depth slots
    local: Vec<i64>, // the local depth of every page
    used: i64,       // pages A and B to start with; the rest are free
    directory: TracedBuckets,
    pages: TracedBuckets,
}

impl ExtendibleHashTable {
    fn new(t: &Tracer, capacity: usize, pages: usize) -> ExtendibleHashTable {
        let names: Vec<String> = (0..pages as i64).map(page_name).collect();
        let mut table = ExtendibleHashTable {
            t: t.clone(),
            capacity,
            depth: 1,
            local: vec![0; pages],
            used: 2,
            directory: t.buckets("directory", 2),
            pages: t.labelled_buckets("pages", pages, &names),
        };
        table.local[0] = 1;
        table.local[1] = 1;
        for slot in 0..2i64 {
            table.directory.put_value_labelled(slot, slot, 1, &page_name(slot));
        }
        t.set("global depth", table.depth);
        table
    }

    /// The directory slot of a key: its last `depth` bits.
    fn slot_of(&self, key: i64) -> i64 {
        key.rem_euclid(1 << self.depth)
    }

    fn contains(&mut self, key: i64) -> bool {
        let page = self.locate(key);
        self.find_in(page, key)
    }

    /// Add a key. Returns false if it was already there or there was no room to split.
    fn add(&mut self, key: i64) -> bool {
        loop {
            let page = self.locate(key);
            if self.find_in(page, key) {
                return false;
            }
            if self.pages.size(page) < self.capacity {
                self.pages.put(page, key);
                return true;
            }
            if !self.split(page) {
                return false;
            }
        }
    }

    /// Follow the key's directory slot to its page.
    fn locate(&mut self, key: i64) -> i64 {
        let slot = self.slot_of(key);
        let depth = self.depth;
        let bits = if depth == 1 { "bit" } else { "bits" };
        self.t.set(
            "hash",
            format!("{key} = {}, last {depth} {bits} {} -> slot {slot}", binary(key, depth), binary(slot, depth)),
        );
        self.directory.probe(slot);
        let page = self.directory.peek_key(slot, 0);
        self.pages.probe(page);
        page
    }

    /// Compare the key with every key in the page.
    fn find_in(&self, page: i64, key: i64) -> bool {
        (0..self.pages.size(page)).any(|i| self.pages.key(page, i) == key)
    }

    /// Twice as many slots: slot s + 2^depth points where slot s does.
    fn double_directory(&mut self) {
        let old = 1i64 << self.depth;
        let targets: Vec<i64> = (0..old).map(|slot| self.directory.peek_key(slot, 0)).collect();
        self.depth += 1;
        self.t
            .note(format!("The page's local depth equals the global depth: double the directory to {} slots", 2 * old));
        self.directory.resize(2 * old);
        for slot in 0..2 * old {
            let page = targets[(slot % old) as usize];
            self.directory.put_value_labelled(slot, page, self.local[page as usize], &page_name(page));
        }
        self.t.set("global depth", self.depth);
    }

    /// Split a full page in two by one more bit of its keys. Returns false if there is no room.
    fn split(&mut self, page: i64) -> bool {
        let local = self.local[page as usize];
        if local == self.depth {
            if self.depth == MAX_DEPTH {
                self.t.note(format!(
                    "Page {} is full and the directory may not grow past {} slots",
                    page_name(page),
                    1 << MAX_DEPTH
                ));
                return false;
            }
            self.double_directory();
        } else {
            self.t.note(format!(
                "Page {} has local depth {local}, less than the global depth {}: it splits without the directory growing",
                page_name(page),
                self.depth
            ));
        }
        if self.used == self.pages.count() as i64 {
            self.t.note(format!("Page {} is full and there is no free page to split it into", page_name(page)));
            return false;
        }
        let fresh = self.used;
        self.used += 1;
        let bit = local; // the bit that now tells the two pages apart
        self.local[page as usize] = bit + 1;
        self.local[fresh as usize] = bit + 1;
        self.t.note(format!(
            "Split page {}: keys with bit {bit} set move to page {}, and both have local depth {}",
            page_name(page),
            page_name(fresh),
            bit + 1
        ));
        let mut i = 0;
        while i < self.pages.size(page) {
            let moving = self.pages.key(page, i);
            if (moving >> bit) % 2 == 1 {
                self.pages.remove(page, i);
                self.pages.put(fresh, moving);
            } else {
                i += 1;
            }
        }
        // Of the slots that pointed to the old page, those with the new bit set now point to the new one.
        for slot in 0..(1i64 << self.depth) {
            if self.directory.peek_key(slot, 0) == page {
                if (slot >> bit) % 2 == 1 {
                    self.directory.remove(slot, 0);
                    self.directory.put_value_labelled(slot, fresh, bit + 1, &page_name(fresh));
                } else {
                    self.directory.set_value(slot, 0, bit + 1);
                }
            }
        }
        true
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut table = ExtendibleHashTable::new(t, input["capacity"].as_usize(), input["pages"].as_usize());
    for operation in input["operations"].as_array() {
        let key = operation[1].as_i64();
        match operation[0].as_str() {
            "add" => {
                table.add(key);
            }
            "contains" => {
                table.contains(key);
            }
            _ => {}
        }
    }
}
