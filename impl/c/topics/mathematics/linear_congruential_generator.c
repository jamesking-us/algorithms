// Linear congruential generator: pseudo-random numbers from one multiplication, one addition and one remainder.
#include "algoviz/topic.h"

// Where the sequence starts to repeat: how many numbers come before the cycle, and how long the cycle is.
typedef struct {
  int lead, period;
} Cycle;

// The whole generator: each number is computed from the one before it and from nothing else.
// The product is taken in 64 bits, where two numbers below 2^31 cannot overflow.
static int next_state(int state, int64_t multiplier, int64_t increment, int modulus) {
  return (int)((multiplier * state + increment) % modulus);
}

// Generate `count` numbers after the seed, watching for the first one that comes back.
// Return the cycle, with a period of 0 if no number came back.
// The seed must be below the modulus, and the modulus, multiplier and increment below 2^31.
static Cycle generate(int multiplier, int increment, int modulus, int seed, int count, AvTracer *t) {
  int *numbers = AV_NEW(int, count + 1);
  numbers[0] = seed;
  AvArray *sequence = av_array(t, "sequence", numbers, count + 1);
  int *first_seen = AV_NEW(int, modulus);  // first_seen[x]: the position where x first appeared
  for (int x = 0; x < modulus; x++) first_seen[x] = -1;
  first_seen[seed] = 0;
  int lead = 0, period = 0;  // the period stays 0 until a number comes back
  int state = seed;
  for (int i = 1; i <= count; i++) {
    state = next_state(state, multiplier, increment, modulus);
    av_array_set(sequence, i, state);
    if (period > 0) {
      av_array_range(sequence, "repeat", lead + period, i);
    } else if (first_seen[state] < 0) {
      first_seen[state] = i;
      av_array_range(sequence, "generated", 0, i);
    } else {
      // The same number again. The next one depends only on this one, so everything repeats.
      lead = first_seen[state];
      period = i - lead;
      av_array_mark(sequence, lead, "active");
      av_array_mark(sequence, i, "active");
      av_array_range(sequence, "generated", 0, -1);
      if (lead > 0) {
        av_array_range(sequence, "lead-in", 0, lead - 1);
      }
      av_array_range(sequence, "cycle", lead, i - 1);
      av_array_range(sequence, "repeat", i, i);
      av_set(t, "period", av_int(period));
    }
  }
  return (Cycle){lead, period};
}

static void run(const AvJson *input, AvTracer *t) {
  generate((int)av_get_int(input, "multiplier"), (int)av_get_int(input, "increment"), (int)av_get_int(input, "modulus"),
           (int)av_get_int(input, "seed"), (int)av_get_int(input, "count"), t);
}

ALGOVIZ_TOPIC("mathematics/linear-congruential-generator", run);
