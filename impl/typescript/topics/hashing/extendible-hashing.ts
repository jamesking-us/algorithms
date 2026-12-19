// Extendible hashing: a directory of 2^g pointers to pages. A full page splits in two, and
// only when the page was the sole target of its pointers does the directory double.
import type { TracedBuckets, Tracer } from '#algoviz';

const MAX_DEPTH = 4; // the directory never grows past 2^4 = 16 slots
const PAGE_NAMES = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ';

/** The value in base 2, padded with zeros to at least `width` digits. */
function binary(value: number, width: number): string {
  let digits = '';
  while (value > 0 || digits.length < width) {
    digits = String(value % 2) + digits;
    value = Math.floor(value / 2);
  }
  return digits !== '' ? digits : '0';
}

/**
 * A set of non-negative integers kept in pages of `capacity` keys each.
 *
 * The directory has 2^depth slots. Slot s points to the page holding every key whose last
 * `depth` bits are s. A page with local depth d is shared by the 2^(depth - d) slots that
 * agree with it in their last d bits. The hash of a key is the key itself, so the bits that
 * choose a slot are plain to see.
 */
export class ExtendibleHashTable {
  private readonly t: Tracer;
  private readonly capacity: number;
  private depth = 1; // the global depth: the directory has 2^depth slots
  private readonly local: number[]; // the local depth of every page
  private used = 2; // pages A and B to start with; the rest are free
  private readonly directory: TracedBuckets;
  private readonly pages: TracedBuckets;

  constructor(t: Tracer, capacity: number, pages: number) {
    this.t = t;
    this.capacity = capacity;
    this.local = [1, 1, ...new Array<number>(Math.max(0, pages - 2)).fill(0)];
    this.directory = t.buckets('directory', 2);
    this.pages = t.buckets('pages', pages, Array.from({ length: pages }, (_, p) => PAGE_NAMES[p]));
    for (let slot = 0; slot < 2; slot++) {
      this.directory.put(slot, slot, 1, PAGE_NAMES[slot]);
    }
    t.set('global depth', this.depth);
  }

  /** The directory slot of a key: its last `depth` bits. */
  slotOf(key: number): number {
    return key % (1 << this.depth);
  }

  /** Follow the key's directory slot to its page. */
  private locate(key: number): number {
    const slot = this.slotOf(key);
    const bits = this.depth === 1 ? 'bit' : 'bits';
    this.t.set('hash', `${key} = ${binary(key, this.depth)}, last ${this.depth} ${bits} ${binary(slot, this.depth)} -> slot ${slot}`);
    this.directory.probe(slot);
    const page = this.directory.peekKey(slot, 0);
    this.pages.probe(page);
    return page;
  }

  /** Compare the key with every key in the page. */
  private findIn(page: number, key: number): boolean {
    for (let i = 0; i < this.pages.size(page); i++) {
      if (this.pages.key(page, i) === key) {
        return true;
      }
    }
    return false;
  }

  contains(key: number): boolean {
    return this.findIn(this.locate(key), key);
  }

  /** Add a key. Returns false if it was already there or there was no room to split. */
  add(key: number): boolean {
    while (true) {
      const page = this.locate(key);
      if (this.findIn(page, key)) {
        return false;
      }
      if (this.pages.size(page) < this.capacity) {
        this.pages.put(page, key);
        return true;
      }
      if (!this.split(page)) {
        return false;
      }
    }
  }

  /** Twice as many slots: slot s + 2^depth points where slot s does. */
  private double(): void {
    const old = 1 << this.depth;
    const targets: number[] = [];
    for (let slot = 0; slot < old; slot++) {
      targets.push(this.directory.peekKey(slot, 0));
    }
    this.depth += 1;
    this.t.note(`The page's local depth equals the global depth: double the directory to ${2 * old} slots`);
    this.directory.resize(2 * old);
    for (let slot = 0; slot < 2 * old; slot++) {
      const page = targets[slot % old];
      this.directory.put(slot, page, this.local[page], PAGE_NAMES[page]);
    }
    this.t.set('global depth', this.depth);
  }

  /** Split a full page in two by one more bit of its keys. Returns false if there is no room. */
  private split(page: number): boolean {
    if (this.local[page] === this.depth) {
      if (this.depth === MAX_DEPTH) {
        this.t.note(`Page ${PAGE_NAMES[page]} is full and the directory may not grow past ${1 << MAX_DEPTH} slots`);
        return false;
      }
      this.double();
    } else {
      this.t.note(
        `Page ${PAGE_NAMES[page]} has local depth ${this.local[page]}, less than the global depth ` +
          `${this.depth}: it splits without the directory growing`,
      );
    }
    if (this.used === this.pages.count()) {
      this.t.note(`Page ${PAGE_NAMES[page]} is full and there is no free page to split it into`);
      return false;
    }
    const fresh = this.used;
    this.used += 1;
    const bit = this.local[page]; // the bit that now tells the two pages apart
    this.local[page] = bit + 1;
    this.local[fresh] = bit + 1;
    this.t.note(
      `Split page ${PAGE_NAMES[page]}: keys with bit ${bit} set move to page ${PAGE_NAMES[fresh]}, ` +
        `and both have local depth ${bit + 1}`,
    );
    let i = 0;
    while (i < this.pages.size(page)) {
      const moving = this.pages.key(page, i);
      if ((moving >> bit) % 2 === 1) {
        this.pages.remove(page, i);
        this.pages.put(fresh, moving);
      } else {
        i += 1;
      }
    }
    // Of the slots that pointed to the old page, those with the new bit set now point to the new one.
    for (let slot = 0; slot < 1 << this.depth; slot++) {
      if (this.directory.peekKey(slot, 0) === page) {
        if ((slot >> bit) % 2 === 1) {
          this.directory.remove(slot, 0);
          this.directory.put(slot, fresh, bit + 1, PAGE_NAMES[fresh]);
        } else {
          this.directory.setValue(slot, 0, bit + 1);
        }
      }
    }
    return true;
  }

  /** Every key, page by page, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    for (let page = 0; page < this.used; page++) {
      for (let i = 0; i < this.pages.size(page); i++) {
        keys.push(this.pages.peekKey(page, i));
      }
    }
    return keys;
  }
}

export function run(input: { capacity: number; pages: number; operations: [string, number][] }, t: Tracer): void {
  const table = new ExtendibleHashTable(t, input.capacity, input.pages);
  for (const [name, key] of input.operations) {
    if (name === 'add') {
      table.add(key);
    } else if (name === 'contains') {
      table.contains(key);
    }
  }
}
