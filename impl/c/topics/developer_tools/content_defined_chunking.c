// Content-defined chunking: cut a stream of bytes into chunks where the content says so, not every
// so many bytes. A rolling hash of the last few bytes is kept as the scan moves along, and a chunk ends
// wherever the low bits of that hash are all zero, subject to a smallest and a largest chunk size. Chunks
// are stored under their hash, so a chunk seen before costs nothing. Insert one byte into the data and
// fixed-size chunks all shift and change; content-defined cuts stay where the bytes that caused them are,
// and only the chunk around the edit is new.
#include <stdint.h>

#include "algoviz/topic.h"

enum { BASE = 31 };       // the rolling hash treats the window as a number written in this base
enum { MODULUS = 65521 };  // and keeps it below this prime

typedef AV_VEC(uint32_t) Hashes;

static int length(const char *text) { return (int)strlen(text); }
static int byte_at(const char *data, int i) { return (unsigned char)data[i]; }

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
static uint32_t fnv1a(const char *text) {
  uint32_t h = 2166136261u;
  for (const char *p = text; *p != '\0'; p++) {
    h ^= (unsigned char)*p;
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits.
static const char *hex4(uint32_t h) {
  const uint32_t folded = (h >> 16) ^ (h % 65536);
  const char *digits = "0123456789abcdef";
  char out[5];
  int n = 0;
  for (int shift = 12; shift >= 0; shift -= 4) {
    out[n++] = digits[(folded >> shift) % 16];
  }
  out[n] = '\0';
  return av_strdup(out);
}

// End a chunk: data[start:end]. On the strip a bar goes in after it; the strip already holds one bar for
// every earlier chunk.
static void cut(AvText *strip, AvStrs *chunks, const char *data, int start, int end) {
  av_text_insert(strip, end + chunks->len, "|");
  av_push(chunks, av_format("%.*s", end - start, data + start));
}

// Cut every `size` bytes.
static AvStrs fixed_size(const char *data, int size, AvText *strip) {
  AvStrs chunks = {0};
  int start = 0;
  while (start < length(data)) {
    const int end = start + size < length(data) ? start + size : length(data);
    cut(strip, &chunks, data, start, end);
    start = end;
  }
  return chunks;
}

// Cut after each byte at which the hash of the last `window` bytes has no bit of `mask` set, but never
// before a chunk has `smallest` bytes, and always when it has `largest`.
static AvStrs content_defined(const char *data, int window, int mask, int smallest, int largest, AvText *strip,
                              AvTracer *t) {
  AvStrs chunks = {0};
  int top = 1;  // BASE to the power window - 1: the weight of the byte that leaves the window
  for (int k = 0; k < window - 1; k++) {
    top = (top * BASE) % MODULUS;
  }
  int h = 0;
  int start = 0;
  for (int i = 0; i < length(data); i++) {
    if (i >= window) {  // the oldest byte leaves the window
      h = (h + MODULUS - (byte_at(data, i - window) * top) % MODULUS) % MODULUS;
    }
    h = (h * BASE + byte_at(data, i)) % MODULUS;  // the new byte enters
    const int from = i - window + 1 < start ? start : i - window + 1;
    av_text_range(strip, "window", from + chunks.len, i + chunks.len);
    av_set(t, "window hash", av_int(h));
    const int size = i + 1 - start;
    if (size >= largest || (size >= smallest && (h & mask) == 0) || i + 1 == length(data)) {
      cut(strip, &chunks, data, start, i + 1);
      start = i + 1;
    }
  }
  av_text_range(strip, "window", 0, -1);
  return chunks;
}

static bool holds(const Hashes *stored, uint32_t h) {
  for (int k = 0; k < stored->len; k++) {
    if (stored->items[k] == h) {
      return true;
    }
  }
  return false;
}

// Look each chunk up in the store by its hash. Return how many bytes are in chunks the store does not
// have, which is what a backup or a transfer of the new version costs.
static int store_again(const AvStrs *chunks, const Hashes *stored, AvText *strip, AvTracer *t) {
  int new_bytes = 0;
  int at = 0;  // where the chunk starts on the strip
  for (int c = 0; c < chunks->len; c++) {
    const char *chunk = chunks->items[c];
    const uint32_t h = fnv1a(chunk);
    av_set(t, "chunk", av_str(chunk));
    av_set(t, "chunk hash", av_str(hex4(h)));
    const bool known = holds(stored, h);
    if (!known) {
      new_bytes += length(chunk);
    }
    for (int k = 0; k < length(chunk); k++) {
      av_text_mark(strip, at + k, known ? "done" : "target");
    }
    at += length(chunk) + 1;
  }
  return new_bytes;
}

static int new_chunks(const AvStrs *chunks, const Hashes *stored) {
  int fresh = 0;
  for (int c = 0; c < chunks->len; c++) {
    if (!holds(stored, fnv1a(chunks->items[c]))) {
      fresh++;
    }
  }
  return fresh;
}

static Hashes hashes(const AvStrs *chunks) {
  Hashes stored = {0};
  for (int c = 0; c < chunks->len; c++) {
    av_push(&stored, fnv1a(chunks->items[c]));
  }
  return stored;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Chunk already stored");
  av_legend(t, "target", "New chunk: has to be stored");
  const char *before = av_get_str(input, "before");
  const char *after = av_get_str(input, "after");
  const int size = (int)av_get_int(input, "fixed_size");
  const int window = (int)av_get_int(input, "window");
  const int mask = (int)av_get_int(input, "mask");
  const int smallest = (int)av_get_int(input, "min_size");
  const int largest = (int)av_get_int(input, "max_size");
  const bool edited = after[0] != '\0';
  AvText *fixed_before = av_text(t, "fixed, before", before);
  AvText *fixed_after = NULL;
  if (edited) {
    fixed_after = av_text(t, "fixed, after", after);
  }
  AvText *content_before = av_text(t, "content, before", before);
  AvText *content_after = NULL;
  if (edited) {
    content_after = av_text(t, "content, after", after);
  }

  AvStrs chunks = fixed_size(before, size, fixed_before);
  av_set(t, "fixed-size chunks", av_int(chunks.len));
  int fixed_cost = 0;
  if (fixed_after != NULL) {
    const Hashes stored = hashes(&chunks);
    const AvStrs again = fixed_size(after, size, fixed_after);
    fixed_cost = store_again(&again, &stored, fixed_after, t);
    const int fixed_new = new_chunks(&again, &stored);
    av_notef(t,
             "Cut every %d bytes, the store lacks %d of the %d chunks of the new version: %d of its %d bytes have to "
             "be stored again",
             size, fixed_new, again.len, fixed_cost, length(after));
  }

  chunks = content_defined(before, window, mask, smallest, largest, content_before, t);
  av_set(t, "content-defined chunks", av_int(chunks.len));
  if (content_after == NULL) {
    int forced = 0;
    int shortest = length(before);  // no chunk is longer than the data, and with no data both are 0
    int longest = 0;
    for (int c = 0; c < chunks.len; c++) {
      const int n = length(chunks.items[c]);
      if (n == largest) {
        forced++;
      }
      if (n < shortest) {
        shortest = n;
      }
      if (longest < n) {
        longest = n;
      }
    }
    av_notef(t,
             "The same %d bytes cut where the data says so: %d chunks, between %d and %d bytes long. Chunks cut only "
             "because they reached the largest size allowed, %d: %d",
             length(before), chunks.len, shortest, longest, largest, forced);
    return;
  }
  const Hashes stored = hashes(&chunks);
  const AvStrs again = content_defined(after, window, mask, smallest, largest, content_after, t);
  const int cost = store_again(&again, &stored, content_after, t);
  const int fresh = new_chunks(&again, &stored);
  av_notef(t,
           "Cut by content, the store lacks %d of the %d chunks: %d of %d bytes have to be stored again, against %d "
           "with fixed-size chunks",
           fresh, again.len, cost, length(after), fixed_cost);
}

ALGOVIZ_TOPIC("developer-tools/content-defined-chunking", run);
