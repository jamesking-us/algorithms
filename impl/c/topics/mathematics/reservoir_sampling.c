// Reservoir sampling: keep a fair random sample of k items from a stream whose length is not known in advance.
#include "algoviz/topic.h"

// Return k items of the stream, read once from front to back, every item equally likely to be among them.
static const int *reservoir_sample(AvArray *stream, int k, AvPrng *prng, AvTracer *t) {
  AvArray *reservoir = av_array(t, "reservoir", AV_NEW(int, k), k);
  int *kept_from = AV_NEW(int, k);  // where in the stream each kept item came from, to colour the picture
  for (int s = 0; s < k; s++) kept_from[s] = -1;
  for (int i = 0; i < av_array_size(stream); i++) {
    av_array_pointer(stream, "item", i);
    const int item = av_array_get(stream, i);
    int slot;
    if (i < k) {
      slot = i;  // the first k items fill the reservoir
    } else {
      slot = av_prng_next_int(prng, i + 1);  // one of i + 1 positions: k of them are in the reservoir
      av_set(t, "random position", av_int(slot));
    }
    if (slot < k) {
      if (kept_from[slot] >= 0) {
        av_array_mark(stream, kept_from[slot], "rejected");  // the item that was there leaves the sample
      }
      av_array_set(reservoir, slot, item);
      kept_from[slot] = i;
      av_array_mark(stream, i, "path");
    } else {
      av_array_mark(stream, i, "rejected");
    }
  }
  av_array_pointer(stream, "item", -1);
  return av_array_values(reservoir);  // the first min(k, stream size) of them
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *stream = av_array_json(t, "stream", av_get(input, "stream"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  reservoir_sample(stream, (int)av_get_int(input, "k"), &prng, t);
}

ALGOVIZ_TOPIC("mathematics/reservoir-sampling", run);
