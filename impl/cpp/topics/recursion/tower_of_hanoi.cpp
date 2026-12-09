// Tower of Hanoi: move a tower of discs to another peg, one disc at a time, never onto a smaller disc.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> kNames = {"A", "B", "C"};

// Move the top `discs` discs from `source` to `target`, resting discs on `spare` along the way.
void hanoi(TracedPegs& pegs, Tracer& t, int discs, int source, int target, int spare) {
  if (discs == 0) return;
  t.enter("hanoi", {{"discs", discs},
                    {"source", kNames[static_cast<std::size_t>(source)]},
                    {"target", kNames[static_cast<std::size_t>(target)]}});
  // Clear the way: everything above the largest of these discs goes to the spare peg.
  hanoi(pegs, t, discs - 1, source, spare, target);
  pegs.move(source, target);
  // Bring the smaller discs back on top of it.
  hanoi(pegs, t, discs - 1, spare, target, source);
  t.exit();
}

void run(const Json& input, Tracer& t) {
  int discs = input["discs"].as_int();
  TracedPegs pegs = t.pegs("towers", kNames, discs);
  hanoi(pegs, t, discs, 0, 2, 1);
}

ALGOVIZ_TOPIC("recursion/tower-of-hanoi", run)

}  // namespace
