// Bogosort: shuffle the values at random until they happen to come out in order.
#include "algoviz/topic.h"

// Is every value at most the one after it? Stops at the first pair out of order.
static bool is_sorted(AvArray *a) {
  for (int i = 0; i < av_array_size(a) - 1; i++) {
    if (av_array_less(a, i + 1, i)) {
      return false;
    }
  }
  return true;
}

// Fisher-Yates, so every order is equally likely: position i swaps with a random position up to i.
static void shuffle(AvArray *a, AvPrng *prng) {
  for (int i = av_array_size(a) - 1; i > 0; i--) {
    int j = av_prng_next_int(prng, i + 1);
    if (j != i) {
      av_array_swap(a, i, j);
    }
  }
}

// Shuffle a until it is sorted, giving up after max_shuffles shuffles. Returns whether it is sorted.
static bool bogosort(AvArray *a, AvPrng *prng, AvTracer *t, int max_shuffles) {
  int shuffles = 0;
  while (!is_sorted(a)) {
    if (shuffles == max_shuffles) {
      av_notef(t, "Still not sorted after %d shuffles: giving up", max_shuffles);
      return false;
    }
    shuffle(a, prng);
    shuffles++;
    av_set(t, "shuffles", av_int(shuffles));
  }
  for (int i = 0; i < av_array_size(a); i++) {
    av_array_mark(a, i, "done");
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  bogosort(a, &prng, t, (int)av_get_int(input, "max_shuffles"));
}

ALGOVIZ_TOPIC("sorting/bogosort", run);
