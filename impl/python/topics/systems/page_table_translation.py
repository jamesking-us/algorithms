"""Address translation with a two-level page table and a TLB. A virtual address splits into a
directory index, a table index and an offset. The TLB, a small cache of recent translations, is
checked first; on a miss the hardware walks the tables: the directory entry gives the frame that
holds a page table, and that table's entry gives the frame that holds the page. An empty entry is a
page fault: the operating system takes a free frame, fills the entry and the access is retried."""

from algoviz import TracedGrid, TracedText, Tracer

PAGE, FRAME, LAST_USE = 0, 1, 2  # columns of the TLB


def bits(value: int, width: int) -> str:
    """`value` written in binary with exactly `width` digits."""
    return "".join("1" if value >> (width - 1 - k) & 1 else "0" for k in range(width))


def width_of(count: int) -> int:
    """The number of bits needed to number `count` things."""
    width = 0
    while (1 << width) < count:
        width += 1
    return width


class Mmu:
    def __init__(self, dir_bits: int, table_bits: int, offset_bits: int, frames: int, tlb_size: int, t: Tracer) -> None:
        self.dir_bits, self.table_bits, self.offset_bits = dir_bits, table_bits, offset_bits
        self.frame_bits = width_of(frames)
        self.t = t
        va_width = dir_bits + table_bits + offset_bits
        self.virtual: TracedText = t.text("virtual address", "0" * va_width)
        self.virtual.range("directory", 0, dir_bits - 1)
        self.virtual.range("table", dir_bits, dir_bits + table_bits - 1)
        self.virtual.range("offset", dir_bits + table_bits, va_width - 1)
        self.tlb: TracedGrid = t.table("TLB", [str(r) for r in range(tlb_size)], ["page", "frame", "last use"])
        self.directory = t.table("directory", [str(d) for d in range(1 << dir_bits)], ["table in frame"])
        self.tables = t.table("page tables", [f"dir {d}" for d in range(1 << dir_bits)], [str(e) for e in range(1 << table_bits)])
        self.memory = t.table("frames", ["holds"], [str(f) for f in range(frames)])
        self.physical = t.text("physical address", "0" * (self.frame_bits + offset_bits))
        self.physical.range("frame", 0, self.frame_bits - 1)
        self.physical.range("offset", self.frame_bits, self.frame_bits + offset_bits - 1)
        # What the tables hold, -1 for an empty entry or slot.
        self.tlb_page = [-1] * tlb_size
        self.tlb_last = [0] * tlb_size
        self.dir_entry = [-1] * (1 << dir_bits)
        self.table_entry = [[-1] * (1 << table_bits) for _ in range(1 << dir_bits)]
        self.used = [False] * frames
        self.used[0] = True  # frame 0 holds the directory
        self.memory.set_text(0, 0, "dir")
        self.hits = self.misses = self.faults = 0

    def free_frame(self, holds: str) -> int:
        """The lowest free frame, now holding `holds`, or -1 if memory is full."""
        for f in range(len(self.used)):
            if not self.used[f]:
                self.used[f] = True
                self.memory.set_text(0, f, holds)
                return f
        return -1

    def fault(self, what: str) -> None:
        self.faults += 1
        self.t.set("page faults", self.faults)
        self.t.note(what)

    def translate(self, address: int, now: int) -> int:
        """The physical address of a virtual address, or -1 if memory has run out."""
        offset_mask = (1 << self.offset_bits) - 1
        page = address >> self.offset_bits
        d = page >> self.table_bits
        e = page & ((1 << self.table_bits) - 1)
        self.t.set("virtual page", page)
        self.virtual.splice(0, self.virtual.size(), bits(address, self.virtual.size()))

        frame = -1
        for r in range(len(self.tlb_page)):  # the TLB compares every entry at once; here, one by one
            if self.tlb_page[r] >= 0 and self.tlb.get(r, PAGE) == page:
                frame = self.tlb.get(r, FRAME)
                self.tlb_last[r] = now
                self.tlb.set(r, LAST_USE, now)
                self.hits += 1
                self.t.set("TLB hits", self.hits)
                break
        if frame < 0:
            self.misses += 1
            self.t.set("TLB misses", self.misses)
            frame = self.walk(page, d, e)
            if frame < 0:
                self.t.note("No frame is free: the access fails")
                return -1
            self.remember(page, frame, now)

        physical = frame << self.offset_bits | address & offset_mask
        self.physical.splice(0, self.physical.size(), bits(physical, self.physical.size()))
        return physical

    def walk(self, page: int, d: int, e: int) -> int:
        """Walk the two levels for a page, filling empty entries. Return its frame, or -1."""
        if self.dir_entry[d] < 0:
            self.directory.get(d, 0)
            self.fault(f"Page fault: directory entry {d} is empty, so a frame is found for its page table")
            table_frame = self.free_frame(f"T{d}")
            if table_frame < 0:
                return -1
            self.dir_entry[d] = table_frame
            self.directory.set(d, 0, table_frame)
        else:
            self.directory.get(d, 0)
        if self.table_entry[d][e] < 0:
            self.tables.get(d, e)
            self.fault(f"Page fault: page {page} is not in memory, so a frame is found for it")
            frame = self.free_frame(f"p{page}")
            if frame < 0:
                return -1
            self.table_entry[d][e] = frame
            self.tables.set(d, e, frame)
            return frame
        return self.tables.get(d, e)

    def remember(self, page: int, frame: int, now: int) -> None:
        """Put a translation in the TLB: in an empty entry, or over the least recently used one."""
        slot = 0
        for r in range(len(self.tlb_page)):
            if self.tlb_page[r] < 0:
                slot = r
                break
            if self.tlb_last[r] < self.tlb_last[slot]:
                slot = r
        self.tlb_page[slot] = page
        self.tlb_last[slot] = now
        self.tlb.set(slot, PAGE, page)
        self.tlb.set(slot, FRAME, frame)
        self.tlb.set(slot, LAST_USE, now)


def run(input: dict, t: Tracer) -> None:
    mmu = Mmu(input["dir_bits"], input["table_bits"], input["offset_bits"], input["frames"], input["tlb"], t)
    for now, address in enumerate(input["accesses"], start=1):
        t.set("access", now)
        if mmu.translate(address, now) < 0:
            break
