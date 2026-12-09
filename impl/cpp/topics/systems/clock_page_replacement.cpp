// Clock page replacement: the frames form a circle with a hand. Each frame has a reference bit
// that a use sets; to find a victim the hand sweeps round, clearing set bits, and evicts the first
// page whose bit is already clear.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The faults LRU takes on the same references, for comparison. Untraced.
int lru_faults(const std::vector<int>& references, int frame_count) {
  std::vector<int> recent;  // least recently used first
  int faults = 0;
  for (int page : references) {
    auto found = std::find(recent.begin(), recent.end(), page);
    if (found != recent.end()) {
      recent.erase(found);
    } else {
      faults++;
      if (static_cast<int>(recent.size()) == frame_count) recent.erase(recent.begin());
    }
    recent.push_back(page);
  }
  return faults;
}

// Serve every reference with the clock policy. Pages are numbered 0 to 9, so the
// references can be shown as a string of digits. Return the number of faults.
int clock(const std::vector<int>& references, int frame_count, Tracer& t) {
  std::string digits;
  for (int page : references) digits += std::to_string(page);
  TracedText trace = t.text("references", digits);
  TracedArray frames = t.array("frames", std::vector<int>(static_cast<std::size_t>(frame_count), 0));
  TracedArray bits = t.array("reference bits", std::vector<int>(static_cast<std::size_t>(frame_count), 0));
  frames.extent(0, frame_count);  // every frame starts empty
  bits.extent(0, frame_count);
  int hand = 0;
  int loaded = 0;
  int faults = 0;
  frames.pointer("hand", hand);
  bits.pointer("hand", hand);
  for (int now = 0; now < static_cast<int>(references.size()); now++) {
    trace.pointer("now", now);
    int page = trace.get(now) - '0';
    int frame = -1;
    for (int f = 0; f < loaded; f++) {
      if (frames.peek(f) == page) {
        frame = f;
        break;
      }
    }
    if (frame >= 0) {
      bits.set(frame, 1);  // a hit only sets the bit: no list to reorder, unlike LRU
      trace.mark(now, "target");
      continue;
    }

    faults++;
    t.set("faults", faults);
    trace.mark(now, "frontier");
    if (loaded < frame_count) {
      loaded++;  // an empty frame is still free: the hand is on it
    } else {
      while (bits.get(hand) == 1) {
        bits.set(hand, 0);  // a second chance: clear the bit and move on
        hand = (hand + 1) % frame_count;
        frames.pointer("hand", hand);
        bits.pointer("hand", hand);
      }
      t.note("Evict page " + std::to_string(frames.peek(hand)) + ": its reference bit is clear");
    }
    frames.set(hand, page);
    bits.set(hand, 1);
    hand = (hand + 1) % frame_count;
    frames.pointer("hand", hand);
    bits.pointer("hand", hand);
  }
  trace.pointer("now", -1);
  return faults;
}

void run(const Json& input, Tracer& t) {
  std::vector<int> references = input["references"].as_int_vector();
  int frame_count = static_cast<int>(input["frames"].as_int());
  t.set("LRU faults", lru_faults(references, frame_count));
  clock(references, frame_count, t);
}

ALGOVIZ_TOPIC("systems/clock-page-replacement", run)

}  // namespace
