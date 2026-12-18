// Thompson sampling: run an A/B test by keeping a Beta distribution over each variant's unknown success
// rate, drawing one sample from each, showing the next visitor the variant whose draw is highest, and
// updating that variant's distribution with what the visitor did.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char* const kStates[] = {"target", "frontier", "path", "visited"};  // the curves of variants A, B, C, D
constexpr int kSamples = 40;  // each curve is drawn through kSamples + 1 points

// A sample from Beta(wins + 1, losses + 1), the belief about a rate after that many wins and losses.
//
// A sum of k exponential waits is a Gamma(k) sample, and X / (X + Y) for X ~ Gamma(a) and Y ~ Gamma(b) is
// a Beta(a, b) sample. An exponential wait is -log of a uniform number. This works for whole-number
// parameters, which is all a count of wins and losses can give.
double beta_draw(int wins, int losses, Prng& prng) {
  double x = 0.0;
  for (int k = 0; k < wins + 1; k++) {
    x -= fmath::log(1.0 - prng.next_double());
  }
  double y = 0.0;
  for (int k = 0; k < losses + 1; k++) {
    y -= fmath::log(1.0 - prng.next_double());
  }
  return x / (x + y);
}

// The density of Beta(wins + 1, losses + 1) at a rate: proportional to rate^wins * (1 - rate)^losses,
// scaled by (wins + losses + 1)! / (wins! losses!). Computed through logarithms so nothing overflows.
double beta_density(int wins, int losses, double rate) {
  if (rate <= 0.0) {
    return wins == 0 ? static_cast<double>(losses + 1) : 0.0;
  }
  if (rate >= 1.0) {
    return losses == 0 ? static_cast<double>(wins + 1) : 0.0;
  }
  double log_density = fmath::log(static_cast<double>(wins + losses + 1));
  for (int k = 1; k <= wins; k++) {  // the binomial coefficient, one factor at a time
    log_density += fmath::log(static_cast<double>(losses + k)) - fmath::log(static_cast<double>(k));
  }
  log_density += wins * fmath::log(rate) + losses * fmath::log(1.0 - rate);
  return fmath::exp(log_density);
}

// The belief about one variant as a line across the plane, scaled so that its peak is at height 1.
std::vector<std::pair<double, double>> curve(int wins, int losses) {
  std::vector<double> heights;
  double peak = 0.0;
  for (int k = 0; k <= kSamples; k++) {
    heights.push_back(beta_density(wins, losses, static_cast<double>(k) / kSamples));
    if (heights.back() > peak) {
      peak = heights.back();
    }
  }
  std::vector<std::pair<double, double>> points;
  for (int k = 0; k <= kSamples; k++) {
    points.push_back({static_cast<double>(k) / kSamples, heights[k] / peak});
  }
  return points;
}

// A rate as a whole number of percent, rounded to the nearest.
int percent(double rate) { return static_cast<int>(rate * 100.0 + 0.5); }

// A non-negative number to one decimal place.
std::string one_place(double value) {
  const int tenths = static_cast<int>(value * 10.0 + 0.5);
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}

std::string letter(int variant) { return std::string(1, static_cast<char>('A' + variant)); }

// Variants of a page with unknown success rates, and what has been seen of each so far.
class Experiment {
 public:
  Experiment(const std::vector<double>& rates, const std::string& strategy, Prng& prng, TracedPlane& plane, Tracer& t)
      : rates_(rates),
        strategy_(strategy),
        prng_(prng),
        plane_(plane),
        wins_(rates.size(), 0),
        losses_(rates.size(), 0),
        traffic_(t.array("traffic", std::vector<int>(rates.size(), 0))),
        draws_(rates.size(), 0.5) {
    for (int variant = 0; variant < count(); variant++) {
      const std::string name = letter(variant);
      t.legend(kStates[variant], "Variant " + name);
      traffic_.pointer(name, variant);
      // The true rate, which the algorithm never sees. Each variant's dot sits a little higher.
      const int truth = plane.add(rates[variant], 1.1 + 0.1 * variant,
                                  name + " is really " + std::to_string(percent(rates[variant])) + "%");
      plane.mark(truth, kStates[variant]);
      plane.path(name, curve(0, 0), false, kStates[variant]);
      if (strategy == "thompson") {
        const int marker = plane.add(0.5, 0.0, name, "diamond");
        plane.mark(marker, kStates[variant]);
        markers_.push_back(marker);
      }
    }
  }

  int count() const { return static_cast<int>(rates_.size()); }
  int visitors_of(int variant) const { return wins_[variant] + losses_[variant]; }

  // Choose a variant, show it to one visitor and update the belief about it. Returns the variant.
  int show_visitor() {
    const int variant = choose();
    const bool converted = prng_.next_double() < rates_[variant];
    shown_++;
    if (converted) {
      wins_[variant]++;
    } else {
      losses_[variant]++;
    }
    traffic_.set(variant, wins_[variant] + losses_[variant]);
    plane_.path(letter(variant), curve(wins_[variant], losses_[variant]), false, kStates[variant]);
    return variant;
  }

  // Bring the latest draws, the bars and the curves up to date, given the traffic the bars showed last.
  void redraw(std::vector<int>& drawn) {
    if (strategy_ == "thompson") {
      for (int variant = 0; variant < count(); variant++) {
        plane_.move(markers_[variant], draws_[variant], 0.0);
      }
      plane_.probe(markers_[winner_]);
    }
    for (int variant = 0; variant < count(); variant++) {
      const int visitors = wins_[variant] + losses_[variant];
      if (visitors != drawn[variant]) {
        drawn[variant] = visitors;
        traffic_.set(variant, visitors);
        plane_.path(letter(variant), curve(wins_[variant], losses_[variant]), false, kStates[variant]);
      }
    }
  }

 private:
  // Thompson sampling draws a rate for every variant from its belief and takes the highest draw.
  // The even split takes the variants in turn.
  int choose() {
    if (strategy_ == "split") {
      return shown_ % count();
    }
    winner_ = 0;
    for (int variant = 0; variant < count(); variant++) {
      draws_[variant] = beta_draw(wins_[variant], losses_[variant], prng_);
      plane_.move(markers_[variant], draws_[variant], 0.0);
      if (draws_[variant] > draws_[winner_]) {
        winner_ = variant;
      }
    }
    plane_.probe(markers_[winner_]);
    return winner_;
  }

  std::vector<double> rates_;
  std::string strategy_;
  Prng& prng_;
  TracedPlane& plane_;
  std::vector<int> wins_;
  std::vector<int> losses_;
  int shown_ = 0;  // visitors so far
  TracedArray traffic_;
  std::vector<int> markers_;   // one point per variant, moved to each draw
  std::vector<double> draws_;  // the latest draw for each variant
  int winner_ = 0;             // the variant whose latest draw was highest
};

// Show the page to `visitors` people. The first few are traced one by one; after that the picture is
// brought up to date every `report_every` visitors. Regret is the conversions lost, in expectation,
// against showing everyone the best variant. Returns how many visitors each variant got.
std::vector<int> run_test(const std::vector<double>& rates, const std::string& strategy, int visitors,
                          int shown_one_by_one, int report_every, std::uint64_t seed, TracedPlane& plane, Tracer& t) {
  Prng prng(seed);
  Experiment experiment(rates, strategy, prng, plane, t);
  const int count = static_cast<int>(rates.size());
  const std::string name = strategy == "split" ? "even split" : "Thompson sampling";
  TracedPlot chart = t.plot("regret",
                            strategy == "split" ? std::vector<std::string>{"even split"}
                                                : std::vector<std::string>{name, "even split"},
                            "visitors", "conversions lost");
  int best = 0;
  for (int variant = 1; variant < count; variant++) {
    if (rates[variant] > rates[best]) {
      best = variant;
    }
  }
  double regret = 0.0;
  double split_regret = 0.0;  // what taking the variants in turn would have lost by now
  std::vector<int> drawn(rates.size(), 0);
  if (shown_one_by_one == 0) {
    t.pause();
  }
  for (int visitor = 1; visitor <= visitors; visitor++) {
    if (visitor <= shown_one_by_one) {
      t.set("visitor", visitor);
    }
    const int variant = experiment.show_visitor();
    regret += rates[best] - rates[variant];
    split_regret += rates[best] - rates[(visitor - 1) % count];
    t.resume();  // if it was paused: what follows is recorded
    if (visitor == shown_one_by_one && visitor < visitors) {
      t.note("Later visitors are handled the same way. From here on the picture is brought up to date every " +
             std::to_string(report_every) + " visitors");
      for (int other = 0; other < count; other++) {
        drawn[other] = experiment.visitors_of(other);
      }
    }
    if (visitor % report_every == 0 || visitor == visitors) {
      if (visitor > shown_one_by_one) {
        t.set("visitor", visitor);
        experiment.redraw(drawn);
      }
      chart.add(name, visitor, regret);
      if (strategy != "split") {
        chart.add("even split", visitor, split_regret);
      }
    }
    if (visitor >= shown_one_by_one && visitor < visitors) {
      t.pause();  // the next visitor is handled, but not recorded step by step
    }
  }
  const int share = percent(static_cast<double>(experiment.visitors_of(best)) / visitors);
  t.note(name + ": the best variant, " + letter(best) + ", was shown to " + std::to_string(share) + "% of the " +
         std::to_string(visitors) + " visitors. Conversions lost to the other variants, in expectation: " +
         one_place(regret));
  std::vector<int> traffic;
  for (int variant = 0; variant < count; variant++) {
    traffic.push_back(experiment.visitors_of(variant));
  }
  return traffic;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("beliefs", input["plane"]);
  std::vector<double> rates;
  for (const Json& rate : input["rates"].as_array()) {
    rates.push_back(rate.as_double());
  }
  run_test(rates, input["strategy"].as_string(), static_cast<int>(input["visitors"].as_int()),
           static_cast<int>(input["shown"].as_int()), static_cast<int>(input["report_every"].as_int()),
           static_cast<std::uint64_t>(input["seed"].as_int()), plane, t);
}

ALGOVIZ_TOPIC("game-search/thompson-sampling", run)

}  // namespace
