// Fisher-Yates shuffle: put the values in a uniformly random order with one pass of swaps.
#include <cstdint>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Shuffle the array in place so that every ordering is equally likely.
void fisher_yates_shuffle(TracedArray& a, Prng& prng) {
  for (int i = a.size() - 1; i > 0; i--) {
    a.range("unshuffled part", 0, i);
    int j = prng.next_int(i + 1);  // any position of the unshuffled part, i itself included
    a.pointer("j", j);
    a.swap(i, j);
    a.mark(i, "done");
  }
  a.range("unshuffled part", 0, -1);
  a.pointer("j", -1);
  if (a.size() > 0) {
    a.mark(0, "done");  // the one value left has nowhere else to go
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  fisher_yates_shuffle(a, prng);
}

ALGOVIZ_TOPIC("mathematics/fisher-yates-shuffle", run)

}  // namespace
