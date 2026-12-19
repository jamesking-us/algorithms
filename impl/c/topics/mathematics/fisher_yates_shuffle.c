// Fisher-Yates shuffle: put the values in a uniformly random order with one pass of swaps.
#include "algoviz/topic.h"

// Shuffle the array in place so that every ordering is equally likely.
static void fisher_yates_shuffle(AvArray *a, AvPrng *prng) {
  for (int i = av_array_size(a) - 1; i > 0; i--) {
    av_array_range(a, "unshuffled part", 0, i);
    int j = av_prng_next_int(prng, i + 1);  // any position of the unshuffled part, i itself included
    av_array_pointer(a, "j", j);
    av_array_swap(a, i, j);
    av_array_mark(a, i, "done");
  }
  av_array_range(a, "unshuffled part", 0, -1);
  av_array_pointer(a, "j", -1);
  if (av_array_size(a) > 0) {
    av_array_mark(a, 0, "done");  // the one value left has nowhere else to go
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  fisher_yates_shuffle(a, &prng);
}

ALGOVIZ_TOPIC("mathematics/fisher-yates-shuffle", run);
