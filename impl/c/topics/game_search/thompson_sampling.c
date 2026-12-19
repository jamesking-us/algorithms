// Thompson sampling: run an A/B test by keeping a Beta distribution over each variant's unknown success
// rate, drawing one sample from each, showing the next visitor the variant whose draw is highest, and
// updating that variant's distribution with what the visitor did.
#include "algoviz/topic.h"

static const char *const kStates[] = {"target", "frontier", "path", "visited"};  // the curves of variants A, B, C, D
enum { kSamples = 40 };  // each curve is drawn through kSamples + 1 points

// A sample from Beta(wins + 1, losses + 1), the belief about a rate after that many wins and losses.
//
// A sum of k exponential waits is a Gamma(k) sample, and X / (X + Y) for X ~ Gamma(a) and Y ~ Gamma(b) is
// a Beta(a, b) sample. An exponential wait is -log of a uniform number. This works for whole-number
// parameters, which is all a count of wins and losses can give.
static double beta_draw(int wins, int losses, AvPrng *prng) {
  double x = 0.0;
  for (int k = 0; k < wins + 1; k++) {
    x -= av_log(1.0 - av_prng_next_double(prng));
  }
  double y = 0.0;
  for (int k = 0; k < losses + 1; k++) {
    y -= av_log(1.0 - av_prng_next_double(prng));
  }
  return x / (x + y);
}

// The density of Beta(wins + 1, losses + 1) at a rate: proportional to rate^wins * (1 - rate)^losses,
// scaled by (wins + losses + 1)! / (wins! losses!). Computed through logarithms so nothing overflows.
static double beta_density(int wins, int losses, double rate) {
  if (rate <= 0.0) {
    return wins == 0 ? (double)(losses + 1) : 0.0;
  }
  if (rate >= 1.0) {
    return losses == 0 ? (double)(wins + 1) : 0.0;
  }
  double log_density = av_log((double)(wins + losses + 1));
  for (int k = 1; k <= wins; k++) {  // the binomial coefficient, one factor at a time
    log_density += av_log((double)(losses + k)) - av_log((double)k);
  }
  log_density += wins * av_log(rate) + losses * av_log(1.0 - rate);
  return av_exp(log_density);
}

// The belief about one variant as a line across the plane, scaled so that its peak is at height 1:
// kSamples + 1 points as x0, y0, x1, y1, ...
static const double *curve(int wins, int losses) {
  double heights[kSamples + 1];
  double peak = 0.0;
  for (int k = 0; k <= kSamples; k++) {
    heights[k] = beta_density(wins, losses, (double)k / kSamples);
    if (heights[k] > peak) {
      peak = heights[k];
    }
  }
  double *points = AV_NEW(double, 2 * (kSamples + 1));
  for (int k = 0; k <= kSamples; k++) {
    points[2 * k] = (double)k / kSamples;
    points[2 * k + 1] = heights[k] / peak;
  }
  return points;
}

// A rate as a whole number of percent, rounded to the nearest.
static int percent(double rate) { return (int)(rate * 100.0 + 0.5); }

// A non-negative number to one decimal place.
static const char *one_place(double value) {
  const int tenths = (int)(value * 10.0 + 0.5);
  return av_format("%d.%d", tenths / 10, tenths % 10);
}

static const char *letter(int variant) { return av_format("%c", (char)('A' + variant)); }

// Variants of a page with unknown success rates, and what has been seen of each so far.
typedef struct {
  const double *rates;
  int count;
  bool split;  // the strategy is "split"
  bool thompson;  // the strategy is "thompson"
  AvPrng *prng;
  AvPlane *plane;
  int *wins;
  int *losses;
  int shown;  // visitors so far
  AvArray *traffic;
  AvInts markers;  // one point per variant, moved to each draw
  double *draws;   // the latest draw for each variant
  int winner;      // the variant whose latest draw was highest
} Experiment;

static Experiment new_experiment(const double *rates, int count, const char *strategy, AvPrng *prng, AvPlane *plane,
                                 AvTracer *t) {
  Experiment e = {rates, count, strcmp(strategy, "split") == 0, strcmp(strategy, "thompson") == 0, prng, plane,
                  AV_NEW(int, count), AV_NEW(int, count), 0, NULL, {0}, AV_NEW(double, count), 0};
  e.traffic = av_array(t, "traffic", AV_NEW(int, count), count);
  for (int variant = 0; variant < count; variant++) e.draws[variant] = 0.5;
  for (int variant = 0; variant < count; variant++) {
    const char *name = letter(variant);
    av_legend(t, kStates[variant], av_format("Variant %s", name));
    av_array_pointer(e.traffic, name, variant);
    // The true rate, which the algorithm never sees. Each variant's dot sits a little higher.
    const int truth = av_plane_add_labelled(plane, rates[variant], 1.1 + 0.1 * variant,
                                            av_format("%s is really %d%%", name, percent(rates[variant])), "dot");
    av_plane_mark(plane, truth, kStates[variant]);
    av_plane_path(plane, name, curve(0, 0), kSamples + 1, false, kStates[variant]);
    if (e.thompson) {
      const int marker = av_plane_add_labelled(plane, 0.5, 0.0, name, "diamond");
      av_plane_mark(plane, marker, kStates[variant]);
      av_push(&e.markers, marker);
    }
  }
  return e;
}

static int visitors_of(const Experiment *e, int variant) { return e->wins[variant] + e->losses[variant]; }

// Thompson sampling draws a rate for every variant from its belief and takes the highest draw.
// The even split takes the variants in turn.
static int choose(Experiment *e) {
  if (e->split) {
    return e->shown % e->count;
  }
  e->winner = 0;
  for (int variant = 0; variant < e->count; variant++) {
    e->draws[variant] = beta_draw(e->wins[variant], e->losses[variant], e->prng);
    av_plane_move(e->plane, e->markers.items[variant], e->draws[variant], 0.0);
    if (e->draws[variant] > e->draws[e->winner]) {
      e->winner = variant;
    }
  }
  av_plane_probe(e->plane, e->markers.items[e->winner]);
  return e->winner;
}

// Choose a variant, show it to one visitor and update the belief about it. Returns the variant.
static int show_visitor(Experiment *e) {
  const int variant = choose(e);
  const bool converted = av_prng_next_double(e->prng) < e->rates[variant];
  e->shown++;
  if (converted) {
    e->wins[variant]++;
  } else {
    e->losses[variant]++;
  }
  av_array_set(e->traffic, variant, e->wins[variant] + e->losses[variant]);
  av_plane_path(e->plane, letter(variant), curve(e->wins[variant], e->losses[variant]), kSamples + 1, false,
                kStates[variant]);
  return variant;
}

// Bring the latest draws, the bars and the curves up to date, given the traffic the bars showed last.
static void redraw(Experiment *e, int *drawn) {
  if (e->thompson) {
    for (int variant = 0; variant < e->count; variant++) {
      av_plane_move(e->plane, e->markers.items[variant], e->draws[variant], 0.0);
    }
    av_plane_probe(e->plane, e->markers.items[e->winner]);
  }
  for (int variant = 0; variant < e->count; variant++) {
    const int visitors = e->wins[variant] + e->losses[variant];
    if (visitors != drawn[variant]) {
      drawn[variant] = visitors;
      av_array_set(e->traffic, variant, visitors);
      av_plane_path(e->plane, letter(variant), curve(e->wins[variant], e->losses[variant]), kSamples + 1, false,
                    kStates[variant]);
    }
  }
}

// Show the page to `visitors` people. The first few are traced one by one; after that the picture is
// brought up to date every `report_every` visitors. Regret is the conversions lost, in expectation,
// against showing everyone the best variant. Returns how many visitors each variant got.
static int *run_test(const double *rates, int count, const char *strategy, int visitors, int shown_one_by_one,
                     int report_every, uint64_t seed, AvPlane *plane, AvTracer *t) {
  AvPrng prng = av_prng(seed);
  Experiment experiment = new_experiment(rates, count, strategy, &prng, plane, t);
  const bool split = strcmp(strategy, "split") == 0;
  const char *name = split ? "even split" : "Thompson sampling";
  const char *series[] = {name, "even split"};
  AvPlot *chart = av_plot(t, "regret", series, split ? 1 : 2, "visitors", "conversions lost");
  int best = 0;
  for (int variant = 1; variant < count; variant++) {
    if (rates[variant] > rates[best]) {
      best = variant;
    }
  }
  double regret = 0.0;
  double split_regret = 0.0;  // what taking the variants in turn would have lost by now
  int *drawn = AV_NEW(int, count);
  if (shown_one_by_one == 0) {
    av_pause(t);
  }
  for (int visitor = 1; visitor <= visitors; visitor++) {
    if (visitor <= shown_one_by_one) {
      av_set(t, "visitor", av_int(visitor));
    }
    const int variant = show_visitor(&experiment);
    regret += rates[best] - rates[variant];
    split_regret += rates[best] - rates[(visitor - 1) % count];
    av_resume(t);  // if it was paused: what follows is recorded
    if (visitor == shown_one_by_one && visitor < visitors) {
      av_notef(t, "Later visitors are handled the same way. From here on the picture is brought up to date every %d "
                  "visitors",
               report_every);
      for (int other = 0; other < count; other++) {
        drawn[other] = visitors_of(&experiment, other);
      }
    }
    if (visitor % report_every == 0 || visitor == visitors) {
      if (visitor > shown_one_by_one) {
        av_set(t, "visitor", av_int(visitor));
        redraw(&experiment, drawn);
      }
      av_plot_add(chart, name, visitor, regret);
      if (!split) {
        av_plot_add(chart, "even split", visitor, split_regret);
      }
    }
    if (visitor >= shown_one_by_one && visitor < visitors) {
      av_pause(t);  // the next visitor is handled, but not recorded step by step
    }
  }
  const int share = percent((double)visitors_of(&experiment, best) / visitors);
  av_notef(t,
           "%s: the best variant, %s, was shown to %d%% of the %d visitors. Conversions lost to the other variants, "
           "in expectation: %s",
           name, letter(best), share, visitors, one_place(regret));
  int *traffic = AV_NEW(int, count);
  for (int variant = 0; variant < count; variant++) {
    traffic[variant] = visitors_of(&experiment, variant);
  }
  return traffic;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "beliefs", av_get(input, "plane"));
  const AvJson *rates = av_get(input, "rates");
  run_test(av_as_reals(rates), av_len(rates), av_get_str(input, "strategy"), (int)av_get_int(input, "visitors"),
           (int)av_get_int(input, "shown"), (int)av_get_int(input, "report_every"), (uint64_t)av_get_int(input, "seed"),
           plane, t);
}

ALGOVIZ_TOPIC("game-search/thompson-sampling", run);
