// SplitMix64, as specified in spec/trace-v1.md.
#include "algoviz/prng.h"

#include <string.h>

AvPrng av_prng(uint64_t seed) { return (AvPrng){seed}; }

uint64_t av_prng_next_u64(AvPrng *prng) {
  prng->state += 0x9E3779B97F4A7C15ULL;
  uint64_t z = prng->state;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

int av_prng_next_int(AvPrng *prng, int bound) { return (int)(av_prng_next_u64(prng) % (uint64_t)bound); }

double av_prng_next_double(AvPrng *prng) {
  return (double)(av_prng_next_u64(prng) >> 11) * (1.0 / 9007199254740992.0);
}

double av_prng_next_gaussian(AvPrng *prng) {
  double total = 0.0;
  for (int k = 0; k < 12; k++) total += av_prng_next_double(prng);
  return total - 6.0;
}

void av_prng_shuffle(AvPrng *prng, int *items, int n) {
  for (int i = n - 1; i > 0; i--) {
    int j = av_prng_next_int(prng, i + 1);
    int swap = items[i];
    items[i] = items[j];
    items[j] = swap;
  }
}

void av_prng_shuffle_any(AvPrng *prng, void *items, int n, size_t size) {
  unsigned char *bytes = items;
  unsigned char swap[256];
  for (int i = n - 1; i > 0; i--) {
    int j = av_prng_next_int(prng, i + 1);
    for (size_t done = 0; done < size; done += sizeof swap) {  // swap in pieces, for items of any size
      size_t piece = size - done < sizeof swap ? size - done : sizeof swap;
      memcpy(swap, bytes + (size_t)i * size + done, piece);
      memcpy(bytes + (size_t)i * size + done, bytes + (size_t)j * size + done, piece);
      memcpy(bytes + (size_t)j * size + done, swap, piece);
    }
  }
}
