// SplitMix64, as specified in spec/trace-v1.md. The only source of randomness a topic may use.
#ifndef ALGOVIZ_PRNG_H
#define ALGOVIZ_PRNG_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint64_t state;
} AvPrng;

// A generator: AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
AvPrng av_prng(uint64_t seed);

uint64_t av_prng_next_u64(AvPrng *prng);
// An integer in [0, bound), bound >= 1.
int av_prng_next_int(AvPrng *prng, int bound);
// A double in [0, 1).
double av_prng_next_double(AvPrng *prng);
// Approximately standard normal: the sum of twelve next_double values, minus six.
double av_prng_next_gaussian(AvPrng *prng);
// Shuffle n ints in place: for i = n-1 down to 1, swap items[i] with items[next_int(i + 1)].
void av_prng_shuffle(AvPrng *prng, int *items, int n);
// The same shuffle for items of any type: av_prng_shuffle_any(&prng, cities, n, sizeof cities[0]).
void av_prng_shuffle_any(AvPrng *prng, void *items, int n, size_t size);

#endif
