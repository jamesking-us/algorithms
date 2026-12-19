//! Address translation with a two-level page table and a TLB. A virtual address splits into a
//! directory index, a table index and an offset. The TLB, a small cache of recent translations, is
//! checked first; on a miss the hardware walks the tables: the directory entry gives the frame that
//! holds a page table, and that table's entry gives the frame that holds the page. An empty entry is a
//! page fault: the operating system takes a free frame, fills the entry and the access is retried.

use algoviz::prelude::*;

const PAGE: usize = 0; // columns of the TLB
const FRAME: usize = 1;
const LAST_USE: usize = 2;

/// `value` written in binary with exactly `width` digits.
fn bits(value: i64, width: usize) -> String {
    (0..width).map(|k| if (value >> (width - 1 - k)) & 1 == 1 { '1' } else { '0' }).collect()
}

/// The number of bits needed to number `count` things.
fn width_of(count: i64) -> i64 {
    let mut width = 0;
    while (1i64 << width) < count {
        width += 1;
    }
    width
}

fn numbered(count: i64, prefix: &str) -> Vec<String> {
    (0..count).map(|k| format!("{prefix}{k}")).collect()
}

/// The virtual address, its bits split into the directory index, the table index and the offset.
fn split_address(t: &Tracer, dir_bits: i64, table_bits: i64, offset_bits: i64) -> TracedText {
    let va_width = dir_bits + table_bits + offset_bits;
    let text = t.text("virtual address", "0".repeat(va_width as usize));
    text.range("directory", 0, dir_bits - 1);
    text.range("table", dir_bits, dir_bits + table_bits - 1);
    text.range("offset", dir_bits + table_bits, va_width - 1);
    text
}

struct Mmu {
    table_bits: i64,
    offset_bits: i64,
    t: Tracer,
    virtual_address: TracedText,
    tlb: TracedGrid,
    directory: TracedGrid,
    tables: TracedGrid,
    memory: TracedGrid,
    physical: TracedText,
    tlb_page: Vec<i64>,
    tlb_last: Vec<i64>,
    dir_entry: Vec<i64>,
    table_entry: Vec<Vec<i64>>,
    used: Vec<bool>,
    hits: i64,
    misses: i64,
    faults: i64,
}

impl Mmu {
    fn new(dir_bits: i64, table_bits: i64, offset_bits: i64, frames: i64, tlb_size: i64, t: &Tracer) -> Mmu {
        let frame_bits = width_of(frames);
        let virtual_address = split_address(t, dir_bits, table_bits, offset_bits);
        let tlb = t.table("TLB", &numbered(tlb_size, ""), &["page", "frame", "last use"]);
        let directory = t.table("directory", &numbered(1 << dir_bits, ""), &["table in frame"]);
        let tables = t.table("page tables", &numbered(1 << dir_bits, "dir "), &numbered(1 << table_bits, ""));
        let mut memory = t.table("frames", &["holds"], &numbered(frames, ""));
        let physical = t.text("physical address", "0".repeat((frame_bits + offset_bits) as usize));
        physical.range("frame", 0, frame_bits - 1);
        physical.range("offset", frame_bits, frame_bits + offset_bits - 1);
        // What the tables hold, -1 for an empty entry or slot.
        let mut used = vec![false; frames as usize];
        used[0] = true; // frame 0 holds the directory
        memory.set_text(0, 0, "dir");
        Mmu {
            table_bits,
            offset_bits,
            t: t.clone(),
            virtual_address,
            tlb,
            directory,
            tables,
            memory,
            physical,
            tlb_page: vec![-1; tlb_size as usize],
            tlb_last: vec![0; tlb_size as usize],
            dir_entry: vec![-1; 1 << dir_bits],
            table_entry: vec![vec![-1; 1 << table_bits]; 1 << dir_bits],
            used,
            hits: 0,
            misses: 0,
            faults: 0,
        }
    }

    /// The physical address of a virtual address, or -1 if memory has run out.
    fn translate(&mut self, address: i64, now: i64) -> i64 {
        let offset_mask = (1i64 << self.offset_bits) - 1;
        let page = address >> self.offset_bits;
        let d = (page >> self.table_bits) as usize;
        let e = (page & ((1 << self.table_bits) - 1)) as usize;
        self.t.set("virtual page", page);
        let size = self.virtual_address.size();
        self.virtual_address.splice(0, size, &bits(address, size));

        let mut frame: i64 = -1;
        for r in 0..self.tlb_page.len() {
            // the TLB compares every entry at once; here, one by one
            if self.tlb_page[r] >= 0 && self.tlb.get(r, PAGE) == page {
                frame = self.tlb.get(r, FRAME);
                self.tlb_last[r] = now;
                self.tlb.set(r, LAST_USE, now);
                self.hits += 1;
                self.t.set("TLB hits", self.hits);
                break;
            }
        }
        if frame < 0 {
            self.misses += 1;
            self.t.set("TLB misses", self.misses);
            frame = self.walk(page, d, e);
            if frame < 0 {
                self.t.note("No frame is free: the access fails");
                return -1;
            }
            self.remember(page, frame, now);
        }

        let physical = (frame << self.offset_bits) | (address & offset_mask);
        let size = self.physical.size();
        self.physical.splice(0, size, &bits(physical, size));
        physical
    }

    /// The lowest free frame, now holding `holds`, or -1 if memory is full.
    fn free_frame(&mut self, holds: &str) -> i64 {
        for f in 0..self.used.len() {
            if !self.used[f] {
                self.used[f] = true;
                self.memory.set_text(0, f, holds);
                return f as i64;
            }
        }
        -1
    }

    fn fault(&mut self, what: &str) {
        self.faults += 1;
        self.t.set("page faults", self.faults);
        self.t.note(what);
    }

    /// Walk the two levels for a page, filling empty entries. Return its frame, or -1.
    fn walk(&mut self, page: i64, d: usize, e: usize) -> i64 {
        if self.dir_entry[d] < 0 {
            self.directory.get(d, 0);
            self.fault(&format!("Page fault: directory entry {d} is empty, so a frame is found for its page table"));
            let table_frame = self.free_frame(&format!("T{d}"));
            if table_frame < 0 {
                return -1;
            }
            self.dir_entry[d] = table_frame;
            self.directory.set(d, 0, table_frame);
        } else {
            self.directory.get(d, 0);
        }
        if self.table_entry[d][e] < 0 {
            self.tables.get(d, e);
            self.fault(&format!("Page fault: page {page} is not in memory, so a frame is found for it"));
            let frame = self.free_frame(&format!("p{page}"));
            if frame < 0 {
                return -1;
            }
            self.table_entry[d][e] = frame;
            self.tables.set(d, e, frame);
            return frame;
        }
        self.tables.get(d, e)
    }

    /// Put a translation in the TLB: in an empty entry, or over the least recently used one.
    fn remember(&mut self, page: i64, frame: i64, now: i64) {
        let mut slot = 0;
        for r in 0..self.tlb_page.len() {
            if self.tlb_page[r] < 0 {
                slot = r;
                break;
            }
            if self.tlb_last[r] < self.tlb_last[slot] {
                slot = r;
            }
        }
        self.tlb_page[slot] = page;
        self.tlb_last[slot] = now;
        self.tlb.set(slot, PAGE, page);
        self.tlb.set(slot, FRAME, frame);
        self.tlb.set(slot, LAST_USE, now);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut mmu = Mmu::new(
        input["dir_bits"].as_i64(),
        input["table_bits"].as_i64(),
        input["offset_bits"].as_i64(),
        input["frames"].as_i64(),
        input["tlb"].as_i64(),
        t,
    );
    let mut now = 0;
    for address in input["accesses"].as_array() {
        now += 1;
        t.set("access", now);
        if mmu.translate(address.as_i64(), now) < 0 {
            break;
        }
    }
}
