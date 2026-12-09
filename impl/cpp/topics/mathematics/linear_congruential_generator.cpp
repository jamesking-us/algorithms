// Linear congruential generator: pseudo-random numbers from one multiplication, one addition and one remainder.
#include <cstdint>
#include <optional>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Where the sequence starts to repeat: how many numbers come before the cycle, and how long the cycle is.
struct Cycle {
  int lead, period;
};

// The whole generator: each number is computed from the one before it and from nothing else.
// The product is taken in 64 bits, where two numbers below 2^31 cannot overflow.
int next_state(int state, std::int64_t multiplier, std::int64_t increment, int modulus) {
  return static_cast<int>((multiplier * state + increment) % modulus);
}

// Generate `count` numbers after the seed, watching for the first one that comes back.
// Return the cycle, or nothing if no number came back.
// The seed must be below the modulus, and the modulus, multiplier and increment below 2^31.
std::optional<Cycle> generate(int multiplier, int increment, int modulus, int seed, int count, Tracer& t) {
  std::vector<int> numbers(count + 1, 0);
  numbers[0] = seed;
  TracedArray sequence = t.array("sequence", numbers);
  std::vector<int> first_seen(modulus, -1);  // first_seen[x]: the position where x first appeared
  first_seen[seed] = 0;
  int lead = 0, period = 0;  // the period stays 0 until a number comes back
  int state = seed;
  for (int i = 1; i <= count; i++) {
    state = next_state(state, multiplier, increment, modulus);
    sequence.set(i, state);
    if (period > 0) {
      sequence.range("repeat", lead + period, i);
    } else if (first_seen[state] < 0) {
      first_seen[state] = i;
      sequence.range("generated", 0, i);
    } else {
      // The same number again. The next one depends only on this one, so everything repeats.
      lead = first_seen[state];
      period = i - lead;
      sequence.mark(lead, "active");
      sequence.mark(i, "active");
      sequence.range("generated", 0, -1);
      if (lead > 0) {
        sequence.range("lead-in", 0, lead - 1);
      }
      sequence.range("cycle", lead, i - 1);
      sequence.range("repeat", i, i);
      t.set("period", period);
    }
  }
  if (period == 0) {
    return std::nullopt;
  }
  return Cycle{lead, period};
}

void run(const Json& input, Tracer& t) {
  generate(static_cast<int>(input["multiplier"].as_int()), static_cast<int>(input["increment"].as_int()),
           static_cast<int>(input["modulus"].as_int()), static_cast<int>(input["seed"].as_int()),
           static_cast<int>(input["count"].as_int()), t);
}

ALGOVIZ_TOPIC("mathematics/linear-congruential-generator", run)

}  // namespace
