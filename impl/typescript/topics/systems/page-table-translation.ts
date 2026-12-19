// Address translation with a two-level page table and a TLB. A virtual address splits into a
// directory index, a table index and an offset. The TLB, a small cache of recent translations, is
// checked first; on a miss the hardware walks the tables: the directory entry gives the frame that
// holds a page table, and that table's entry gives the frame that holds the page. An empty entry is a
// page fault: the operating system takes a free frame, fills the entry and the access is retried.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

const PAGE = 0; // columns of the TLB
const FRAME = 1;
const LAST_USE = 2;

/** `value` written in binary with exactly `width` digits. */
function bits(value: number, width: number): string {
  let text = '';
  for (let k = 0; k < width; k++) {
    text += (value >> (width - 1 - k)) & 1 ? '1' : '0';
  }
  return text;
}

/** The number of bits needed to number `count` things. */
function widthOf(count: number): number {
  let width = 0;
  while (1 << width < count) {
    width += 1;
  }
  return width;
}

class Mmu {
  private readonly tableBits: number;
  private readonly offsetBits: number;
  private readonly frameBits: number;
  private readonly t: Tracer;
  private readonly virtual: TracedText;
  private readonly tlb: TracedGrid;
  private readonly directory: TracedGrid;
  private readonly tables: TracedGrid;
  private readonly memory: TracedGrid;
  private readonly physical: TracedText;
  // What the tables hold, -1 for an empty entry or slot.
  private readonly tlbPage: number[];
  private readonly tlbLast: number[];
  private readonly dirEntry: number[];
  private readonly tableEntry: number[][];
  private readonly used: boolean[];
  private hits = 0;
  private misses = 0;
  private faults = 0;

  constructor(dirBits: number, tableBits: number, offsetBits: number, frames: number, tlbSize: number, t: Tracer) {
    this.tableBits = tableBits;
    this.offsetBits = offsetBits;
    this.frameBits = widthOf(frames);
    this.t = t;
    const vaWidth = dirBits + tableBits + offsetBits;
    this.virtual = t.text('virtual address', '0'.repeat(vaWidth));
    this.virtual.range('directory', 0, dirBits - 1);
    this.virtual.range('table', dirBits, dirBits + tableBits - 1);
    this.virtual.range('offset', dirBits + tableBits, vaWidth - 1);
    this.tlb = t.table(
      'TLB',
      Array.from({ length: tlbSize }, (_, r) => String(r)),
      ['page', 'frame', 'last use'],
    );
    this.directory = t.table(
      'directory',
      Array.from({ length: 1 << dirBits }, (_, d) => String(d)),
      ['table in frame'],
    );
    this.tables = t.table(
      'page tables',
      Array.from({ length: 1 << dirBits }, (_, d) => `dir ${d}`),
      Array.from({ length: 1 << tableBits }, (_, e) => String(e)),
    );
    this.memory = t.table(
      'frames',
      ['holds'],
      Array.from({ length: frames }, (_, f) => String(f)),
    );
    this.physical = t.text('physical address', '0'.repeat(this.frameBits + offsetBits));
    this.physical.range('frame', 0, this.frameBits - 1);
    this.physical.range('offset', this.frameBits, this.frameBits + offsetBits - 1);
    this.tlbPage = new Array<number>(tlbSize).fill(-1);
    this.tlbLast = new Array<number>(tlbSize).fill(0);
    this.dirEntry = new Array<number>(1 << dirBits).fill(-1);
    this.tableEntry = Array.from({ length: 1 << dirBits }, () => new Array<number>(1 << tableBits).fill(-1));
    this.used = new Array<boolean>(frames).fill(false);
    this.used[0] = true; // frame 0 holds the directory
    this.memory.setText(0, 0, 'dir');
  }

  /** The lowest free frame, now holding `holds`, or -1 if memory is full. */
  private freeFrame(holds: string): number {
    for (let f = 0; f < this.used.length; f++) {
      if (!this.used[f]) {
        this.used[f] = true;
        this.memory.setText(0, f, holds);
        return f;
      }
    }
    return -1;
  }

  private fault(what: string): void {
    this.faults += 1;
    this.t.set('page faults', this.faults);
    this.t.note(what);
  }

  /** The physical address of a virtual address, or -1 if memory has run out. */
  translate(address: number, now: number): number {
    const offsetMask = (1 << this.offsetBits) - 1;
    const page = address >> this.offsetBits;
    const d = page >> this.tableBits;
    const e = page & ((1 << this.tableBits) - 1);
    this.t.set('virtual page', page);
    this.virtual.splice(0, this.virtual.size(), bits(address, this.virtual.size()));

    let frame = -1;
    for (let r = 0; r < this.tlbPage.length; r++) {
      // the TLB compares every entry at once; here, one by one
      if (this.tlbPage[r] >= 0 && this.tlb.get(r, PAGE) === page) {
        frame = this.tlb.get(r, FRAME);
        this.tlbLast[r] = now;
        this.tlb.set(r, LAST_USE, now);
        this.hits += 1;
        this.t.set('TLB hits', this.hits);
        break;
      }
    }
    if (frame < 0) {
      this.misses += 1;
      this.t.set('TLB misses', this.misses);
      frame = this.walk(page, d, e);
      if (frame < 0) {
        this.t.note('No frame is free: the access fails');
        return -1;
      }
      this.remember(page, frame, now);
    }

    const physical = (frame << this.offsetBits) | (address & offsetMask);
    this.physical.splice(0, this.physical.size(), bits(physical, this.physical.size()));
    return physical;
  }

  /** Walk the two levels for a page, filling empty entries. Return its frame, or -1. */
  private walk(page: number, d: number, e: number): number {
    if (this.dirEntry[d] < 0) {
      this.directory.get(d, 0);
      this.fault(`Page fault: directory entry ${d} is empty, so a frame is found for its page table`);
      const tableFrame = this.freeFrame(`T${d}`);
      if (tableFrame < 0) {
        return -1;
      }
      this.dirEntry[d] = tableFrame;
      this.directory.set(d, 0, tableFrame);
    } else {
      this.directory.get(d, 0);
    }
    if (this.tableEntry[d][e] < 0) {
      this.tables.get(d, e);
      this.fault(`Page fault: page ${page} is not in memory, so a frame is found for it`);
      const frame = this.freeFrame(`p${page}`);
      if (frame < 0) {
        return -1;
      }
      this.tableEntry[d][e] = frame;
      this.tables.set(d, e, frame);
      return frame;
    }
    return this.tables.get(d, e);
  }

  /** Put a translation in the TLB: in an empty entry, or over the least recently used one. */
  private remember(page: number, frame: number, now: number): void {
    let slot = 0;
    for (let r = 0; r < this.tlbPage.length; r++) {
      if (this.tlbPage[r] < 0) {
        slot = r;
        break;
      }
      if (this.tlbLast[r] < this.tlbLast[slot]) {
        slot = r;
      }
    }
    this.tlbPage[slot] = page;
    this.tlbLast[slot] = now;
    this.tlb.set(slot, PAGE, page);
    this.tlb.set(slot, FRAME, frame);
    this.tlb.set(slot, LAST_USE, now);
  }
}

interface Input {
  dir_bits: number;
  table_bits: number;
  offset_bits: number;
  frames: number;
  tlb: number;
  accesses: number[];
}

export function run(input: Input, t: Tracer): void {
  const mmu = new Mmu(input.dir_bits, input.table_bits, input.offset_bits, input.frames, input.tlb, t);
  for (let k = 0; k < input.accesses.length; k++) {
    const now = k + 1;
    t.set('access', now);
    if (mmu.translate(input.accesses[k], now) < 0) {
      break;
    }
  }
}
