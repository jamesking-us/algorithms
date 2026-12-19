// Segmented sieve: find the primes from low to high one block at a time, crossing out multiples of the primes up to √high.
#include "algoviz/topic.h"

static int64_t min64(int64_t a, int64_t b) { return a < b ? a : b; }
static int64_t max64(int64_t a, int64_t b) { return a > b ? a : b; }

// The largest r with r·r <= n, by Newton's method in whole numbers. No floating point, so no rounding error.
static int integer_square_root(int n) {
  if (n < 2) {
    return n;
  }
  int64_t x = n;
  int64_t y = (x + 1) / 2;
  while (y < x) {  // each step comes down towards √n and stops at the first estimate that does not decrease
    x = y;
    y = (x + n / x) / 2;
  }
  return (int)x;
}

// The numbers first..last in reading order, `width` to a row; 0 and 1, which are not prime, are left blank.
static AvJson *number_table(int first, int last, int width) {
  int64_t count = (int64_t)last - first + 1;
  if (count < 0) count = 0;
  while (count % width != 0) count++;
  AvJson *spec = av_json_object();
  AvJson *rows = av_json_put(spec, "values", av_json(av_json_array()));
  for (int64_t k = 0; k < count; k += width) {
    AvJson *row = av_json_array();
    for (int64_t j = k; j < k + width; j++) {
      const int64_t number = first + j;
      av_json_push(row, number <= last && number >= 2 ? av_int(number) : av_null());
    }
    av_json_push(rows, av_json(row));
  }
  return spec;
}

// The primes up to limit, by the ordinary sieve of Eratosthenes.
static AvInts base_primes(int limit, AvTracer *t) {
  const int shown = limit > 1 ? limit : 1;  // the table has at least one cell, for 1
  AvGrid *base = av_grid(t, "base", number_table(1, shown, shown < 10 ? shown : 10));
  bool *crossed_out = AV_NEW(bool, limit + 1);
  AvInts primes = {0};
  for (int p = 2; p <= limit; p++) {
    if (crossed_out[p]) {
      continue;
    }
    av_push(&primes, p);
    av_grid_mark_cell(base, p - 1, "done");
    for (int multiple = p * p; multiple <= limit; multiple += p) {
      crossed_out[multiple] = true;
      av_grid_mark_cell(base, multiple - 1, "rejected");
    }
  }
  return primes;
}

// Return the primes from low to high, sieving `block` numbers at a time. 0 <= low <= high < 2^31.
static AvInts segmented_sieve(int low, int high, int block, AvTracer *t) {
  const int limit = integer_square_root(high);  // a composite up to high has a prime factor no larger than this
  av_set(t, "√high", av_int(limit));
  const AvInts primes = base_primes(limit, t);
  AvGrid *segments = av_grid(t, "segments", number_table(low, high, block));
  AvInts found = {0};
  bool *crossed_out = AV_NEW(bool, block);  // memory for one block only
  // Positions are 64-bit: near 2^31, lo + block and the multiples of p would overflow an int.
  for (int64_t lo = low; lo <= high; lo += block) {
    const int64_t hi = min64(lo + block - 1, high);
    av_enter_with(t, "segment", {"lo", av_int(lo)}, {"hi", av_int(hi)});
    memset(crossed_out, 0, sizeof(bool) * (size_t)block);
    for (int k = 0; k < primes.len; k++) {
      const int p = primes.items[k];
      if ((int64_t)p * p > hi) {
        break;  // this prime, and every later one, has no composite multiple to cross out here
      }
      // The first multiple of p in the block, but never p itself.
      const int64_t first = max64((int64_t)p * p, (lo + p - 1) / p * p);
      av_set(t, "p", av_int(p));
      av_set(t, "first multiple", av_int(first));
      for (int64_t multiple = first; multiple <= hi; multiple += p) {
        crossed_out[multiple - lo] = true;
        av_grid_mark_cell(segments, (int)(multiple - low), "rejected");
      }
    }
    for (int64_t k = lo; k <= hi; k++) {
      if (k >= 2 && !crossed_out[k - lo]) {
        av_push(&found, (int)k);
        av_grid_mark_cell(segments, (int)(k - low), "done");
      }
    }
    av_set(t, "p", av_null());
    av_set(t, "first multiple", av_null());
    av_exit(t);
  }
  av_notef(t, "%d primes from %d to %d, using %d base primes and %d flags at a time", found.len, low, high, primes.len,
           block);
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  segmented_sieve((int)av_get_int(input, "low"), (int)av_get_int(input, "high"), (int)av_get_int(input, "block"), t);
}

ALGOVIZ_TOPIC("mathematics/segmented-sieve", run);
