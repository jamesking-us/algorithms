// Sampling the next token: temperature reshapes the probabilities, top-k and top-p cut off the unlikely tail, and a random draw picks one.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The colours of the outlines drawn for the temperatures being compared.
const std::vector<std::string> COLOURS = {"tree", "pivot", "target", "visited"};

using Outline = std::vector<std::pair<double, double>>;

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::floor(std::fabs(value) * 100.0 + 0.5));
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// Scale what is left so that it adds up to 1 again.
std::vector<double> renormalise(const std::vector<double>& p) {
  double total = 0.0;
  for (double value : p) total += value;
  std::vector<double> scaled;
  for (double value : p) scaled.push_back(value / total);
  return scaled;
}

// Probabilities in proportion to e^(score / temperature). At temperature 0 the top score takes everything.
std::vector<double> softmax(const std::vector<double>& scores, double temperature) {
  std::size_t top = 0;
  for (std::size_t i = 1; i < scores.size(); i++) {
    if (scores[i] > scores[top]) top = i;
  }
  std::vector<double> raised;
  if (temperature <= 0.0) {
    for (std::size_t i = 0; i < scores.size(); i++) raised.push_back(i == top ? 1.0 : 0.0);
    return raised;
  }
  // Subtracting the largest score first keeps exp from overflowing; the common factor cancels in the division.
  for (double score : scores) raised.push_back(fmath::exp((score - scores[top]) / temperature));
  return renormalise(raised);
}

// The tokens that still have a chance, most likely first; equally likely ones in table order.
std::vector<int> ranked(const std::vector<double>& p) {
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(p.size()); i++) {
    if (p[i] > 0.0) {
      std::size_t at = order.size();
      while (at > 0 && p[order[at - 1]] < p[i]) at--;
      order.insert(order.begin() + static_cast<std::ptrdiff_t>(at), i);
    }
  }
  return order;
}

// Keep only the k most likely tokens.
std::vector<double> top_k(const std::vector<double>& p, int k) {
  std::vector<double> kept(p.size(), 0.0);
  const std::vector<int> order = ranked(p);
  for (int at = 0; at < k && at < static_cast<int>(order.size()); at++) kept[order[at]] = p[order[at]];
  return renormalise(kept);
}

// Keep the smallest set of most likely tokens whose probabilities add up to at least `mass` (the nucleus).
std::vector<double> top_p(const std::vector<double>& p, double mass) {
  std::vector<double> kept(p.size(), 0.0);
  double total = 0.0;
  for (int i : ranked(p)) {
    kept[i] = p[i];
    total += p[i];
    if (total >= mass) break;
  }
  return renormalise(kept);
}

// The token whose slice of the line from 0 to 1 holds `draw`: slices are laid end to end in table order.
int pick(const std::vector<double>& p, double draw) {
  int chosen = -1;
  double cumulative = 0.0;
  for (int i = 0; i < static_cast<int>(p.size()); i++) {
    if (p[i] > 0.0) {
      cumulative += p[i];
      chosen = i;
      if (draw < cumulative) break;
    }
  }
  return chosen;
}

// The probabilities as the outline of a bar chart: bar i stands on the stretch from i to i + 1.
Outline outline(const std::vector<double>& p) {
  Outline line = {{0.0, 0.0}};
  for (std::size_t i = 0; i < p.size(); i++) {
    line.emplace_back(static_cast<double>(i), p[i]);
    line.emplace_back(static_cast<double>(i + 1), p[i]);
  }
  line.emplace_back(static_cast<double>(p.size()), 0.0);
  return line;
}

// Add a row to the table for a distribution; a token that was cut off gets no number.
void show(TracedGrid& table, const std::string& label, const std::vector<double>& p) {
  const int row = table.add_row(label);
  for (int i = 0; i < static_cast<int>(p.size()); i++) {
    if (p[i] > 0.0) table.set_real(row, i, p[i]);
  }
}

// Mark the tokens that a cut-off removed.
void cut(TracedPlane& plane, const std::vector<int>& dots, const std::vector<double>& before,
         const std::vector<double>& after) {
  std::vector<int> gone;
  for (std::size_t i = 0; i < before.size(); i++) {
    if (before[i] > 0.0 && after[i] == 0.0) gone.push_back(dots[i]);
  }
  if (!gone.empty()) plane.mark_all(gone, "rejected");
}

void run(const Json& input, Tracer& t) {
  TracedGrid table = t.grid("scores", input["scores"]);
  std::vector<std::string> tokens;
  for (const Json& label : input["scores"]["col_labels"].as_array()) tokens.push_back(label.as_string());
  const int n = static_cast<int>(tokens.size());
  std::vector<double> scores;
  for (int i = 0; i < n; i++) scores.push_back(table.real_value(0, i));
  TracedPlane plane = t.plane("distribution", input["plane"]);
  std::vector<int> dots;
  for (int i = 0; i < n; i++) dots.push_back(plane.add(i + 0.5, 0.0, tokens[i]));
  t.legend("path", "Sampled from");
  t.legend("rejected", "Cut off");

  // The same scores at several temperatures: low sharpens the distribution, high flattens it.
  std::vector<double> compared;
  for (const Json& value : input["compare"].as_array()) compared.push_back(value.as_double());
  for (std::size_t k = 0; k < compared.size(); k++) {
    const std::string name = "T = " + decimal(compared[k]);
    const std::string& colour = COLOURS[k % COLOURS.size()];
    t.legend(colour, name);
    const std::vector<double> p = softmax(scores, compared[k]);
    show(table, name, p);
    plane.path(name, outline(p), false, colour);
  }

  // The distribution to draw from: the chosen temperature, then the cut-offs.
  const double temperature = input["temperature"].as_double();
  t.set("temperature", temperature);
  std::vector<double> p = softmax(scores, temperature);
  bool shown = false;
  for (double other : compared) shown = shown || other == temperature;
  if (!shown) show(table, "T = " + decimal(temperature), p);
  plane.path("sampled from", outline(p), false, "path");
  const int k = static_cast<int>(input["top_k"].as_int());
  if (0 < k && k < n) {
    t.set("top-k", k);
    const std::vector<double> kept = top_k(p, k);
    cut(plane, dots, p, kept);
    p = kept;
    show(table, "top-k " + std::to_string(k), p);
    plane.path("sampled from", outline(p), false, "path");
  }
  const double mass = input["top_p"].as_double();
  if (mass < 1.0) {
    t.set("top-p", mass);
    const std::vector<double> kept = top_p(p, mass);
    cut(plane, dots, p, kept);
    p = kept;
    show(table, "top-p " + decimal(mass), p);
    plane.path("sampled from", outline(p), false, "path");
  }

  // The same prompt, sampled again and again.
  const int draws = static_cast<int>(input["draws"].as_int());
  if (draws == 0) return;
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  std::vector<std::string> numbers;
  for (int d = 0; d < draws; d++) numbers.push_back(std::to_string(d + 1));
  TracedGrid outputs = t.table("outputs", {"token"}, numbers);
  const int tally = table.add_row("times drawn");
  std::vector<int> counts(tokens.size(), 0);
  for (int d = 0; d < draws; d++) {
    const double draw = prng.next_double();
    t.set("draw", draw);
    const int chosen = pick(p, draw);
    plane.probe(dots[chosen]);
    counts[chosen] += 1;
    table.set(tally, chosen, counts[chosen]);
    outputs.set_text(0, d, tokens[chosen]);
  }
  int different = 0;
  for (int count : counts) {
    if (count > 0) different++;
  }
  t.note(std::to_string(draws) + " draws from the same scores gave " + std::to_string(different) + " different token" +
         (different == 1 ? "" : "s"));
}

ALGOVIZ_TOPIC("language-models/temperature-sampling", run)

}  // namespace
