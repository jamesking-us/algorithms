// Bogosort: shuffle the values at random until they happen to come out in order.
#include <cstdint>
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Is every value at most the one after it? Stops at the first pair out of order.
bool is_sorted(TracedArray& a) {
  for (int i = 0; i < a.size() - 1; ++i) {
    if (a.less(i + 1, i)) {
      return false;
    }
  }
  return true;
}

// Fisher-Yates, so every order is equally likely: position i swaps with a random position up to i.
void shuffle(TracedArray& a, Prng& prng) {
  for (int i = a.size() - 1; i > 0; --i) {
    int j = prng.next_int(i + 1);
    if (j != i) {
      a.swap(i, j);
    }
  }
}

// Shuffle a until it is sorted, giving up after max_shuffles shuffles. Returns whether it is sorted.
bool bogosort(TracedArray& a, Prng& prng, Tracer& t, int max_shuffles) {
  int shuffles = 0;
  while (!is_sorted(a)) {
    if (shuffles == max_shuffles) {
      t.note("Still not sorted after " + std::to_string(max_shuffles) + " shuffles: giving up");
      return false;
    }
    shuffle(a, prng);
    ++shuffles;
    t.set("shuffles", shuffles);
  }
  for (int i = 0; i < a.size(); ++i) {
    a.mark(i, "done");
  }
  return true;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  bogosort(a, prng, t, static_cast<int>(input["max_shuffles"].as_int()));
}

ALGOVIZ_TOPIC("sorting/bogosort", run)

}  // namespace
