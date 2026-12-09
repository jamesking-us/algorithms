// Reservoir sampling: keep a fair random sample of k items from a stream whose length is not known in advance.
#include <algorithm>
#include <cstdint>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return k items of the stream, read once from front to back, every item equally likely to be among them.
std::vector<int> reservoir_sample(TracedArray& stream, int k, Prng& prng, Tracer& t) {
  TracedArray reservoir = t.array("reservoir", std::vector<int>(k, 0));
  std::vector<int> kept_from(k, -1);  // where in the stream each kept item came from, to colour the picture
  for (int i = 0; i < stream.size(); i++) {
    stream.pointer("item", i);
    const int item = stream.get(i);
    int slot;
    if (i < k) {
      slot = i;  // the first k items fill the reservoir
    } else {
      slot = prng.next_int(i + 1);  // one of i + 1 positions: k of them are in the reservoir
      t.set("random position", slot);
    }
    if (slot < k) {
      if (kept_from[slot] >= 0) {
        stream.mark(kept_from[slot], "rejected");  // the item that was there leaves the sample
      }
      reservoir.set(slot, item);
      kept_from[slot] = i;
      stream.mark(i, "path");
    } else {
      stream.mark(i, "rejected");
    }
  }
  stream.pointer("item", -1);
  const std::vector<int>& kept = reservoir.to_vector();
  return {kept.begin(), kept.begin() + std::min(k, stream.size())};
}

void run(const Json& input, Tracer& t) {
  TracedArray stream = t.array("stream", input["stream"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  reservoir_sample(stream, static_cast<int>(input["k"].as_int()), prng, t);
}

ALGOVIZ_TOPIC("mathematics/reservoir-sampling", run)

}  // namespace
