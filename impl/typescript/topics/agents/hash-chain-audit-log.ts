// Tamper-evident audit log: every record stores the hash of the record before it, and its own hash covers
// that stored hash together with its content. Changing an old record changes its hash, which breaks the link
// from the next record, so checking the chain from the start finds the first record that cannot be trusted.
// The last hash, kept somewhere the log's writer cannot reach, vouches for the whole log.
import type { TracedGrid, Tracer } from '#algoviz';

const PREVIOUS = 0; // the columns of the log
const CONTENT = 1;
const HASH = 2;
const GENESIS = 0; // what the first record stores as its previous hash

/** 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. */
function fnv1a(text: string): number {
  let h = 2166136261;
  for (let i = 0; i < text.length; i++) {
    h = (h ^ text.charCodeAt(i)) >>> 0;
    h = Math.imul(h, 16777619) >>> 0;
  }
  return h;
}

/** Fold a 32-bit hash to 16 bits by xoring its two halves, so that it fits in a cell of the table. */
function fold16(h: number): number {
  return (h >>> 16) ^ (h % 65536);
}

/** A 16-bit hash as four hexadecimal digits. */
function hex4(h: number): string {
  const digits = '0123456789abcdef';
  let out = '';
  for (let shift = 12; shift > -4; shift -= 4) {
    out += digits[(h >> shift) % 16];
  }
  return out;
}

/** A record's hash covers the previous record's hash and its own content. */
function recordHash(previous: number, content: string): number {
  return fold16(fnv1a(hex4(previous) + '|' + content));
}

class AuditLog {
  readonly table: TracedGrid;
  readonly previous: number[] = []; // what each row stores, column by column
  readonly content: string[] = [];
  readonly hash: number[] = [];

  constructor(t: Tracer) {
    this.table = t.table('log', [], ['previous hash', 'record', 'hash']); // grows a row per record
  }

  /** Add a record that points back at the current last record. Return the new head hash. */
  append(content: string): number {
    const previous = this.hash.length > 0 ? this.hash[this.hash.length - 1] : GENESIS;
    const h = recordHash(previous, content);
    const row = this.table.addRow(String(this.hash.length + 1));
    this.table.setText(row, PREVIOUS, hex4(previous));
    this.table.setText(row, CONTENT, content);
    this.table.setText(row, HASH, hex4(h));
    this.previous.push(previous);
    this.content.push(content);
    this.hash.push(h);
    return h;
  }

  /** Someone with write access changes the content of one record, and then recomputes the hashes of
   * `rehash` records from there on, to cover the change. */
  tamper(row: number, content: string, rehash: number): void {
    this.content[row] = content;
    this.table.setText(row, CONTENT, content);
    this.table.mark(row, CONTENT, 'pivot');
    for (let r = row; r < Math.min(row + rehash, this.hash.length); r++) {
      if (r > row) {
        this.previous[r] = this.hash[r - 1];
        this.table.setText(r, PREVIOUS, hex4(this.previous[r]));
        this.table.mark(r, PREVIOUS, 'pivot');
      }
      this.hash[r] = recordHash(this.previous[r], this.content[r]);
      this.table.setText(r, HASH, hex4(this.hash[r]));
      this.table.mark(r, HASH, 'pivot');
    }
  }

  /** Walk the chain from the first record. Return the row of the first record that cannot be trusted,
   * or the number of records if the chain is whole. */
  verify(t: Tracer): number {
    let expected = GENESIS; // the hash the next record must point back to
    for (let row = 0; row < this.hash.length; row++) {
      this.table.mark(row, PREVIOUS, 'active');
      if (this.previous[row] !== expected) {
        t.note(
          `Record ${row + 1} points back at ${hex4(this.previous[row])}, but record ${row} now ` +
            `hashes to ${hex4(expected)}: record ${row} was changed after record ${row + 1} was written`,
        );
        return this.distrust(row - 1);
      }
      this.table.mark(row, HASH, 'active');
      const computed = recordHash(this.previous[row], this.content[row]);
      if (computed !== this.hash[row]) {
        t.note(
          `Record ${row + 1} hashes to ${hex4(computed)}, not the ${hex4(this.hash[row])} stored ` +
            'with it: its content was changed',
        );
        return this.distrust(row);
      }
      for (const column of [PREVIOUS, CONTENT, HASH]) {
        this.table.mark(row, column, 'done');
      }
      expected = this.hash[row];
    }
    return this.hash.length;
  }

  /** Nothing from the first bad record on can be trusted. */
  distrust(first: number): number {
    for (let row = first; row < this.hash.length; row++) {
      for (const column of [PREVIOUS, CONTENT, HASH]) {
        this.table.mark(row, column, 'rejected');
      }
    }
    return first;
  }
}

interface Input {
  records: string[];
  tamper?: { row: number; content: string; rehash: number };
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Verified');
  t.legend('rejected', 'Not trusted');
  t.legend('pivot', 'Changed');
  const log = new AuditLog(t);
  let head = GENESIS;
  for (const content of input.records) {
    head = log.append(content);
  }
  t.set('head hash, kept elsewhere', hex4(head));
  const records = input.records.length;
  let changed = records; // the row that was changed, if any
  if (input.tamper !== undefined) {
    const change = input.tamper;
    changed = change.row;
    log.tamper(changed, change.content, change.rehash);
  }
  const good = log.verify(t);
  const last = log.hash[log.hash.length - 1];
  if (good < records && good > changed) {
    t.note(
      `The chain breaks at record ${good + 1}, but the change was made in record ${changed + 1}: ` +
        'recomputing the hashes after it moved the break later and did not remove it',
    );
  } else if (good === 0) {
    t.note(`The first record was changed, so none of the ${records} records can be trusted`);
  } else if (good < records) {
    t.note(`Records 1 to ${good} are intact; records ${good + 1} to ${records} cannot be trusted`);
  } else if (last !== head) {
    t.set('head hash now', hex4(last));
    log.table.mark(records - 1, HASH, 'rejected');
    t.note(
      `Every link checks out, but the last hash is ${hex4(last)}, not the ${hex4(head)} kept ` +
        'elsewhere: the chain was rewritten from the change to the end',
    );
  } else {
    t.note(`All ${records} records verify, and the last hash matches the copy kept elsewhere`);
  }
}
