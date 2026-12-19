// Tower of Hanoi: move a tower of discs to another peg, one disc at a time, never onto a smaller disc.
#include "algoviz/topic.h"

static const char *const NAMES[] = {"A", "B", "C"};

// Move the top `discs` discs from `source` to `target`, resting discs on `spare` along the way.
static void hanoi(AvPegs *pegs, AvTracer *t, int discs, int source, int target, int spare) {
  if (discs == 0) return;
  av_enter_with(t, "hanoi", {"discs", av_int(discs)}, {"source", av_str(NAMES[source])},
                {"target", av_str(NAMES[target])});
  // Clear the way: everything above the largest of these discs goes to the spare peg.
  hanoi(pegs, t, discs - 1, source, spare, target);
  av_pegs_move(pegs, source, target);
  // Bring the smaller discs back on top of it.
  hanoi(pegs, t, discs - 1, spare, target, source);
  av_exit(t);
}

static void run(const AvJson *input, AvTracer *t) {
  int discs = (int)av_get_int(input, "discs");
  AvPegs *pegs = av_pegs(t, "towers", NAMES, 3, discs);
  hanoi(pegs, t, discs, 0, 2, 1);
}

ALGOVIZ_TOPIC("recursion/tower-of-hanoi", run);
