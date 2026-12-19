// Content-defined chunking: cut a stream of bytes into chunks where the content says so, not every
// so many bytes. A rolling hash of the last few bytes is kept as the scan moves along, and a chunk ends
// wherever the low bits of that hash are all zero, subject to a smallest and a largest chunk size. Chunks
// are stored under their hash, so a chunk seen before costs nothing. Insert one byte into the data and
// fixed-size chunks all shift and change; content-defined cuts stay where the bytes that caused them are,
// and only the chunk around the edit is new.
import type { TracedText, Tracer } from '#algoviz';

const BASE = 31; // the rolling hash treats the window as a number written in this base
const MODULUS = 65521; // and keeps it below this prime

/** 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. */
function fnv1a(text: string): number {
  let h = 2166136261;
  for (const ch of text) {
    h = (h ^ ch.codePointAt(0)!) >>> 0;
    h = Math.imul(h, 16777619) >>> 0;
  }
  return h;
}

/** A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits. */
function hex4(h: number): string {
  const folded = (h >>> 16) ^ (h % 65536);
  const digits = '0123456789abcdef';
  let out = '';
  for (let shift = 12; shift > -4; shift -= 4) {
    out += digits[(folded >> shift) % 16];
  }
  return out;
}

/** End a chunk: data[start:end]. On the strip a bar goes in after it; the strip already holds
 * one bar for every earlier chunk. */
function cut(strip: TracedText, chunks: string[], data: string, start: number, end: number): void {
  strip.insert(end + chunks.length, '|');
  chunks.push(data.slice(start, end));
}

/** Cut every `size` bytes. */
function fixedSize(data: string, size: number, strip: TracedText): string[] {
  const chunks: string[] = [];
  let start = 0;
  while (start < data.length) {
    const end = Math.min(start + size, data.length);
    cut(strip, chunks, data, start, end);
    start = end;
  }
  return chunks;
}

/** Cut after each byte at which the hash of the last `window` bytes has no bit of `mask` set,
 * but never before a chunk has `smallest` bytes, and always when it has `largest`. */
function contentDefined(data: string, window: number, mask: number, smallest: number, largest: number,
  strip: TracedText, t: Tracer): string[] {
  const chunks: string[] = [];
  let top = 1; // BASE to the power window - 1: the weight of the byte that leaves the window
  for (let k = 0; k < window - 1; k++) {
    top = (top * BASE) % MODULUS;
  }
  let h = 0;
  let start = 0;
  for (let i = 0; i < data.length; i++) {
    if (i >= window) { // the oldest byte leaves the window
      h = (h + MODULUS - (data.charCodeAt(i - window) * top) % MODULUS) % MODULUS;
    }
    h = (h * BASE + data.charCodeAt(i)) % MODULUS; // the new byte enters
    strip.range('window', Math.max(i - window + 1, start) + chunks.length, i + chunks.length);
    t.set('window hash', h);
    const length = i + 1 - start;
    if (length >= largest || (length >= smallest && (h & mask) === 0) || i + 1 === data.length) {
      cut(strip, chunks, data, start, i + 1);
      start = i + 1;
    }
  }
  strip.range('window', 0, -1);
  return chunks;
}

/** Look each chunk up in the store by its hash. Return how many bytes are in chunks the store
 * does not have, which is what a backup or a transfer of the new version costs. */
function storeAgain(chunks: string[], stored: number[], strip: TracedText, t: Tracer): number {
  let newBytes = 0;
  let at = 0; // where the chunk starts on the strip
  for (const chunk of chunks) {
    const h = fnv1a(chunk);
    t.set('chunk', chunk);
    t.set('chunk hash', hex4(h));
    const known = stored.includes(h);
    if (!known) {
      newBytes += chunk.length;
    }
    for (let k = 0; k < chunk.length; k++) {
      strip.mark(at + k, known ? 'done' : 'target');
    }
    at += chunk.length + 1;
  }
  return newBytes;
}

function newChunks(chunks: string[], stored: number[]): number {
  return chunks.filter((chunk) => !stored.includes(fnv1a(chunk))).length;
}

interface Input {
  before: string;
  after: string;
  fixed_size: number;
  window: number;
  mask: number;
  min_size: number;
  max_size: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Chunk already stored');
  t.legend('target', 'New chunk: has to be stored');
  const before = input.before;
  const after = input.after;
  const size = input.fixed_size;
  const window = input.window;
  const mask = input.mask;
  const smallest = input.min_size;
  const largest = input.max_size;
  const edited = after !== '';
  const fixedBefore = t.text('fixed, before', before);
  const fixedAfter = edited ? t.text('fixed, after', after) : null;
  const contentBefore = t.text('content, before', before);
  const contentAfter = edited ? t.text('content, after', after) : null;

  let chunks = fixedSize(before, size, fixedBefore);
  t.set('fixed-size chunks', chunks.length);
  let fixedCost = 0;
  if (fixedAfter !== null) {
    const stored = chunks.map((chunk) => fnv1a(chunk));
    const again = fixedSize(after, size, fixedAfter);
    fixedCost = storeAgain(again, stored, fixedAfter, t);
    const fixedNew = newChunks(again, stored);
    const fixedCount = again.length;
    t.note(`Cut every ${size} bytes, the store lacks ${fixedNew} of the ${fixedCount} chunks of the new version: `
      + `${fixedCost} of its ${after.length} bytes have to be stored again`);
  }

  chunks = contentDefined(before, window, mask, smallest, largest, contentBefore, t);
  t.set('content-defined chunks', chunks.length);
  if (contentAfter === null) {
    const forced = chunks.filter((chunk) => chunk.length === largest).length;
    const lengths = chunks.map((chunk) => chunk.length);
    const shortest = lengths.length > 0 ? Math.min(...lengths) : 0;
    const longest = lengths.length > 0 ? Math.max(...lengths) : 0;
    t.note(`The same ${before.length} bytes cut where the data says so: ${chunks.length} chunks, between `
      + `${shortest} and ${longest} bytes long. Chunks cut only because they reached the largest `
      + `size allowed, ${largest}: ${forced}`);
    return;
  }
  const stored = chunks.map((chunk) => fnv1a(chunk));
  const again = contentDefined(after, window, mask, smallest, largest, contentAfter, t);
  const cost = storeAgain(again, stored, contentAfter, t);
  const fresh = newChunks(again, stored);
  t.note(`Cut by content, the store lacks ${fresh} of the ${again.length} chunks: ${cost} of ${after.length} bytes have `
    + `to be stored again, against ${fixedCost} with fixed-size chunks`);
}
