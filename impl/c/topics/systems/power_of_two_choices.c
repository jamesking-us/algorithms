// The power of two choices: balls (requests) are placed in bins (servers) one at a time. Placing each
// ball in a random bin leaves some bins far fuller than average. Looking at two random bins and taking
// the less loaded one brings the fullest bin down to near the average, almost as well as always taking
// the least loaded bin of all, which needs to know every load. When the loads a dispatcher sees are
// stale, refreshed only every few balls, "least loaded" sends a whole batch to the same bin, while two
// random choices spread it.
#include "algoviz/topic.h"

enum { STRATEGIES = 3 };
static const char *const strategies[STRATEGIES] = {"random", "two choices", "least loaded"};

// The bin with the smallest load; the first such bin on a tie.
static int least(const int *loads, int bins) {
  int best = 0;
  for (int b = 1; b < bins; b++) {
    if (loads[b] < loads[best]) best = b;
  }
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  const int bins = (int)av_get_int(input, "bins");
  const int balls = (int)av_get_int(input, "balls");
  const int stale = (int)av_get_int(input, "stale");  // loads are refreshed every `stale` balls; 1 is fresh
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  av_legend(t, "target", "Fullest bin");
  const char **labels = AV_NEW(const char *, bins);
  for (int b = 0; b < bins; b++) labels[b] = av_format("%d", b);
  int *zeros = AV_NEW(int, bins);
  AvArray *arrays[STRATEGIES];
  for (int s = 0; s < STRATEGIES; s++) arrays[s] = av_labelled_array(t, strategies[s], zeros, bins, labels);
  AvPlot *chart = av_plot_with(t, "fullest bin", strategies, STRATEGIES, "balls placed", "balls in the fullest bin",
                               ((AvPlotOptions){.steps = strategies, .step_count = STRATEGIES}));
  av_plot_reference(chart, "average at the end", (double)balls / bins);
  int *loads[STRATEGIES];
  int *seen[STRATEGIES];  // the loads as the dispatcher last saw them
  for (int s = 0; s < STRATEGIES; s++) {
    loads[s] = AV_NEW(int, bins);
    seen[s] = AV_NEW(int, bins);
  }
  int fullest[STRATEGIES] = {0, 0, 0};
  int top[STRATEGIES] = {-1, -1, -1};  // a bin holding that many, marked
  for (int s = 0; s < STRATEGIES; s++) av_plot_add(chart, strategies[s], 0, 0);
  for (int ball = 0; ball < balls; ball++) {
    if (ball % stale == 0) {
      if (ball == stale && stale > 1) {
        av_notef(t,
                 "The loads are refreshed. Until now least loaded sent every ball to bin %d: on loads up to %d balls old "
                 "it looked the emptiest every time",
                 least(seen[2], bins), stale);
      }
      for (int s = 0; s < STRATEGIES; s++) memcpy(seen[s], loads[s], sizeof(int) * (size_t)bins);
    }
    const int first = av_prng_next_int(&prng, bins);
    int second = av_prng_next_int(&prng, bins - 1);
    if (second >= first) second++;  // two different bins
    av_array_pointer(arrays[1], "first", first);
    av_array_pointer(arrays[1], "second", second);
    const int other = av_prng_next_int(&prng, bins);
    const int chosen[STRATEGIES] = {
        other,
        seen[1][first] <= seen[1][second] ? first : second,
        least(seen[2], bins),
    };
    for (int s = 0; s < STRATEGIES; s++) {
      const int b = chosen[s];
      loads[s][b]++;
      av_array_set(arrays[s], b, loads[s][b]);
      if (loads[s][b] > fullest[s]) {
        fullest[s] = loads[s][b];
        av_plot_add(chart, strategies[s], ball + 1, fullest[s]);
        if (top[s] != b) {
          if (top[s] >= 0) av_array_mark(arrays[s], top[s], "idle");
          av_array_mark(arrays[s], b, "target");
          top[s] = b;
        }
      }
    }
  }
  av_array_pointer(arrays[1], "first", -1);
  av_array_pointer(arrays[1], "second", -1);
  for (int s = 0; s < STRATEGIES; s++) av_plot_add(chart, strategies[s], balls, fullest[s]);
  av_notef(t, "%d balls in %d bins. Fullest bin: random %d, two choices %d, least loaded %d", balls, bins, fullest[0],
           fullest[1], fullest[2]);
}

ALGOVIZ_TOPIC("systems/power-of-two-choices", run);
