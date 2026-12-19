// HyperLogLog: estimate how many different items a stream holds from a few small registers,
// each remembering the longest run of leading zeros seen among the hashes sent to it.
#include "algoviz/topic.h"

enum { HASH_BITS = 16 };  // every item is hashed to this many bits

// A 16-bit hash of a non-negative integer, scrambled so that every bit looks like a coin toss.
static int hash_of(int item) {
  uint32_t h = (uint32_t)item + 0x9E3779B9u;  // unsigned arithmetic keeps 32 bits
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return (int)(h >> 16);  // the top 16 of the 32 bits
}

// A number written in binary with exactly `width` digits.
static const char *bits(int value, int width) {
  char *text = AV_NEW(char, width + 1);
  for (int k = width - 1; k >= 0; --k) {
    text[width - 1 - k] = ((value >> k) & 1) == 1 ? '1' : '0';
  }
  return text;
}

// The constant that corrects the bias of the harmonic mean for m registers.
static double alpha(int m) {
  if (m == 16) {
    return 0.673;
  }
  if (m == 32) {
    return 0.697;
  }
  if (m == 64) {
    return 0.709;
  }
  return 0.7213 / (1.0 + 1.079 / m);
}

// A counter of distinct items with 2^index_bits registers, for index_bits from 4 to 8.
typedef struct {
  AvTracer *t;
  int index_bits;
  int rest_bits;
  AvArray *registers;
} HyperLogLog;

// Which register an item is sent to: the first index_bits bits of its hash.
static int register_of(const HyperLogLog *counter, int item) { return hash_of(item) >> counter->rest_bits; }

// Where the first 1 is among the remaining bits of the hash, counting from 1.
//
// A hash whose remaining bits are all 0 gets one more than their number.
static int rank_of(const HyperLogLog *counter, int item) {
  int rest = hash_of(item) & ((1 << counter->rest_bits) - 1);
  int rank = 1;
  int probe = 1 << (counter->rest_bits - 1);
  while (probe > 0 && (rest & probe) == 0) {
    rank += 1;
    probe >>= 1;
  }
  return rank;
}

// Whether adding the item would change a register. Untraced.
static bool raises(const HyperLogLog *counter, int item) {
  return rank_of(counter, item) > av_array_peek(counter->registers, register_of(counter, item));
}

// Take one item of the stream into account.
static void add(HyperLogLog *counter, int item) {
  int h = hash_of(item);
  int reg = register_of(counter, item);
  int rank = rank_of(counter, item);
  int rest = h & ((1 << counter->rest_bits) - 1);
  av_set(counter->t, "hash",
         av_str(av_format("%d: %s | %s", item, bits(reg, counter->index_bits), bits(rest, counter->rest_bits))));
  av_array_pointer(counter->registers, "register", reg);
  av_set(counter->t, "rank", av_int(rank));
  if (rank > av_array_get(counter->registers, reg)) {
    av_array_set(counter->registers, reg, rank);  // a register keeps the largest rank it has seen
  }
}

// About how many different items have been added.
static int estimate(HyperLogLog *counter) {
  int m = av_array_size(counter->registers);
  double total = 0.0;  // the sum of 2^-register over all registers
  int zeros = 0;
  for (int j = 0; j < m; ++j) {
    int value = av_array_peek(counter->registers, j);
    total += 1.0 / (1 << value);
    if (value == 0) {
      zeros += 1;
    }
  }
  int raw = (int)(alpha(m) * m * m / total);
  av_set(counter->t, "zero registers", av_int(zeros));
  av_set(counter->t, "raw estimate", av_int(raw));
  int result = raw;
  if (raw <= 5 * m / 2 && zeros > 0) {
    // Few items and registers still untouched: counting the untouched ones is more accurate.
    result = (int)(m * av_log((double)m / zeros));
    av_notef(counter->t, "The raw estimate %d is small and %d of the %d registers are still zero: use %d × ln(%d/%d) instead",
             raw, zeros, m, m, m, zeros);
  }
  av_set(counter->t, "estimate", av_int(result));
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  int index_bits = (int)av_get_int(input, "index_bits");
  HyperLogLog counter = {t, index_bits, HASH_BITS - index_bits, NULL};
  counter.registers = av_array(t, "registers", AV_NEW(int, 1 << index_bits), 1 << index_bits);
  int shown = (int)av_get_int(input, "shown");  // this many items are shown in full; after that, only those that raise a register
  AvInts seen = {0};  // the exact answer, which costs the memory the registers save
  int added = 0;
  const AvJson *streams = av_get(input, "streams");
  for (int s = 0; s < av_len(streams); s++) {
    const AvJson *stream = av_at(streams, s);
    for (int k = 0; k < av_len(stream); k++) {
      int item = (int)av_at_int(stream, k);
      if (added == shown) {
        av_note(t, "From here on, only the items that raise a register are shown");
      }
      bool quiet = added >= shown && !raises(&counter, item);
      if (quiet) {
        av_pause(t);
      }
      add(&counter, item);
      if (quiet) {
        av_resume(t);
      }
      if (!av_ints_contains(&seen, item)) {
        av_push(&seen, item);
      }
      added += 1;
    }
    int result = estimate(&counter);
    av_notef(t, "After %d items the estimate is %d distinct items. The true count is %d", added, result, seen.len);
  }
}

ALGOVIZ_TOPIC("hashing/hyperloglog", run);
