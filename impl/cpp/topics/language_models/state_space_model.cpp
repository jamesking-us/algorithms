// A state-space layer: a fixed-size state updated once per token by a linear recurrence, h = a*h + b*u, where
// a says how much of the old state is kept and b how much of the token's input u is written. With a and b fixed,
// every channel forgets at its own steady rate whatever arrives. In the selective version a and b are computed
// from the token itself through gates, so a marked token can be written and then kept, and another token can wipe
// the state. The task is scripted: remember the value of the token marked with a star and give it at the "?".
// Causal attention over the same tokens is run for comparison: it finds the value too, but it keeps every token
// and reads all of them for every new one, while the state's work per token never grows.
//
// The channels, gate weights and attention scores are set by hand in the input: the recurrence and the gates
// are the real mechanism, at toy size.
#include <cmath>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kKeep = 0, kWrite = 1, kState = 2;  // the columns of the state table

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::fabs(value) * 100.0 + 0.5);
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// A token: a digit, a starred digit to remember ("*7"), a wipe ("x") or the question ("?").
struct Token {
  std::string text;
  bool star;
  bool wipe;
  bool query;
  int value;

  explicit Token(const std::string& word)
      : text(word), star(!word.empty() && word[0] == '*'), wipe(word == "x"), query(word == "?"),
        value(star ? std::stoi(word.substr(1)) : (wipe || query ? 0 : std::stoi(word))) {}
};

// A gate between 0 and 1: the sigmoid of a bias plus a weight for each feature the token has.
double gate(const std::vector<double>& weights, const Token& token) {
  double total = weights[0];
  if (token.star) total += weights[1];
  if (token.wipe) total += weights[2];
  return fmath::sigmoid(total);
}

// What the question asks for: the value of the last starred token, or 0 if a wipe came after it.
int recall_target(const std::vector<Token>& tokens) {
  int target = 0;
  for (const Token& token : tokens) {
    if (token.star) target = token.value;
    if (token.wipe) target = 0;
  }
  return target;
}

// Causal attention from position `upto` over every position up to it: the score of a starred token is
// `star_score`, of any other 0; the answer is the softmax-weighted sum of the values.
double attend(const std::vector<Token>& tokens, int upto, double star_score) {
  double top = 0.0;
  for (int i = 0; i <= upto; i++) {
    if (tokens[static_cast<std::size_t>(i)].star) top = star_score;
  }
  double total = 0.0;
  double mixed = 0.0;
  for (int i = 0; i <= upto; i++) {
    const Token& token = tokens[static_cast<std::size_t>(i)];
    const double weight = fmath::exp((token.star ? star_score : 0.0) - top);
    total += weight;
    mixed += weight * token.value;
  }
  return mixed / total;
}

// Fixed channels, each h = a*h + b*u with constant a and b, and optionally one selective channel whose
// a and b are gates computed from each token. The input u of every channel is the value of a starred token
// and 0 for any other: the projection that a real layer would learn, set by hand here.
class StateSpace {
 public:
  StateSpace(Tracer& t, std::vector<double> decays, bool selective, std::vector<double> keep, std::vector<double> write)
      : decays_(std::move(decays)), selective_(selective), keep_(std::move(keep)), write_(std::move(write)),
        names_(names_of(decays_, selective)), table_(t.table("state", names_, {"keep a", "write b", "h"})),
        h_(names_.size(), 0.0) {
    for (int c = 0; c < static_cast<int>(decays_.size()); c++) {
      table_.set_real(c, kKeep, decays_[static_cast<std::size_t>(c)]);
      table_.set_real(c, kWrite, 1.0);
      table_.set_real(c, kState, 0.0);
    }
    if (selective_) table_.set_real(static_cast<int>(decays_.size()), kState, 0.0);
  }

  const std::vector<std::string>& names() const { return names_; }
  double h(int c) const { return h_[static_cast<std::size_t>(c)]; }
  TracedGrid& table() { return table_; }

  // Update every channel with one token.
  void step(const Token& token) {
    const double u = token.star ? static_cast<double>(token.value) : 0.0;
    for (int c = 0; c < static_cast<int>(decays_.size()); c++) {
      double& h = h_[static_cast<std::size_t>(c)];
      h = decays_[static_cast<std::size_t>(c)] * h + u;
      table_.set_real(c, kState, h);
    }
    if (selective_) {
      const int c = static_cast<int>(decays_.size());
      const double a = gate(keep_, token);
      const double b = gate(write_, token);
      double& h = h_[static_cast<std::size_t>(c)];
      h = a * h + b * token.value;
      table_.set_real(c, kKeep, a);
      table_.set_real(c, kWrite, b);
      table_.set_real(c, kState, h);
      const std::string keep_mark = a < 0.5 ? "rejected" : "idle";  // a closed keep gate forgets
      const std::string write_mark = b > 0.5 ? "active" : "idle";   // an open write gate stores the token
      if (keep_mark != keep_mark_) {
        table_.mark(c, kKeep, keep_mark);
        keep_mark_ = keep_mark;
      }
      if (write_mark != write_mark_) {
        table_.mark(c, kWrite, write_mark);
        write_mark_ = write_mark;
      }
    }
  }

 private:
  static std::vector<std::string> names_of(const std::vector<double>& decays, bool selective) {
    std::vector<std::string> names;
    for (double a : decays) names.push_back("a=" + decimal(a));
    if (selective) names.push_back("selective");
    return names;
  }

  std::vector<double> decays_;
  bool selective_;
  std::vector<double> keep_;
  std::vector<double> write_;
  std::vector<std::string> names_;
  TracedGrid table_;
  std::vector<double> h_;
  std::string keep_mark_ = "idle";  // the marks the selective channel's gates show
  std::string write_mark_ = "idle";
};

std::vector<double> doubles_of(const Json& list) {
  std::vector<double> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_double());
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Marked to remember");
  t.legend("rejected", "Wipe / forget");
  t.legend("active", "Write");
  std::vector<Token> tokens;
  std::istringstream words(input["tokens"].as_string());
  for (std::string word; words >> word;) tokens.emplace_back(word);
  const int n = static_cast<int>(tokens.size());
  std::vector<int> values;
  std::vector<std::string> labels;
  for (const Token& token : tokens) {
    values.push_back(token.value);
    labels.push_back(token.text);
  }
  TracedArray strip = t.labelled_array("tokens", values, labels);
  for (int i = 0; i < n; i++) {
    if (tokens[static_cast<std::size_t>(i)].star) strip.mark(i, "target");
    if (tokens[static_cast<std::size_t>(i)].wipe) strip.mark(i, "rejected");
  }
  StateSpace model(t, doubles_of(input["decays"]), input["selective"].as_bool(), doubles_of(input["keep_gate"]),
                   doubles_of(input["write_gate"]));
  const std::vector<std::string>& names = model.names();
  TracedPlot memory = t.plot("memory", names, "token", "state h");
  std::optional<TracedPlot> cost;
  if (input["show_cost"].as_bool()) cost.emplace(t.plot("work per token", {"state", "attention"}, "token", "multiply-adds"));
  const int state_work = 2 * static_cast<int>(names.size());  // each channel: one multiply for a*h, one for b*u
  for (int i = 0; i < n; i++) {
    const Token& token = tokens[static_cast<std::size_t>(i)];
    strip.pointer("t", i);
    if (token.query) break;
    model.step(token);
    for (int c = 0; c < static_cast<int>(names.size()); c++) memory.add(names[static_cast<std::size_t>(c)], i + 1, model.h(c));
    if (token.star || token.wipe) memory.reference("to recall", token.value);
    if (cost) {
      cost->add("state", i + 1, state_work);
      cost->add("attention", i + 1, 2 * (i + 1));  // a score and a weighted value for every token so far
    }
  }
  const int end = tokens.back().query ? n - 1 : n;
  strip.pointer("t", -1);
  const int expected = recall_target(tokens);
  for (int c = 0; c < static_cast<int>(names.size()); c++) {
    const double answer = model.h(c);
    const bool right = std::fabs(answer - expected) < 0.5;
    model.table().mark(c, kState, right ? "done" : "rejected");
    t.note(names[static_cast<std::size_t>(c)] + " answers " + decimal(answer) + ": " + (right ? "right" : "wrong") +
           ", the value to recall is " + std::to_string(expected));
  }
  if (input["attention"].as_bool()) {
    const double answer = attend(tokens, end - 1, input["star_score"].as_double());
    const bool right = std::fabs(answer - expected) < 0.5;
    t.note("Attention over all " + std::to_string(end) + " tokens answers " + decimal(answer) + ": " +
           (right ? "right" : "wrong") + ". It kept " + std::to_string(end) + " keys and values; the state kept " +
           std::to_string(names.size()) + " number(s)");
  }
}

ALGOVIZ_TOPIC("language-models/state-space-model", run)

}  // namespace
