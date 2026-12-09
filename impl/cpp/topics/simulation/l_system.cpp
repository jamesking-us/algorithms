// L-systems: rewrite every symbol of a word by its rule, generation after generation, then draw the word with a turtle.
//
// The rules are applied to all symbols at once; a symbol with no rule is copied. The turtle reads
// the final word: F and G draw a step forward, + and - turn left and right by a fixed angle,
// [ saves the turtle's position and heading on a stack and ] returns to the saved state, which
// is how a word draws branches. Other symbols only steer the rewriting.
#include <cmath>
#include <deque>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int LONGEST_SHOWN = 20;  // longer words are rewritten without being shown

using Rules = std::vector<std::pair<char, std::string>>;

// Round to nine decimals, so that 16.000000000000004 is 16 and the dust of cos(90°) does not pile up.
double snap(double v) { return std::floor(v * 1e9 + 0.5) / 1e9; }

std::string replacement(const Rules& rules, char symbol) {
  for (const auto& [from, to] : rules) {
    if (from == symbol) {
      return to;
    }
  }
  return std::string(1, symbol);
}

// One generation: every symbol replaced by its rule, all at once.
std::string rewrite(const std::string& word, const Rules& rules) {
  std::string out;
  for (char symbol : word) {
    out += replacement(rules, symbol);
  }
  return out;
}

// The same, symbol by symbol, on texts that are shown.
void rewrite_shown(TracedText& before, TracedText& after, const Rules& rules) {
  for (int i = 0; i < before.size(); i++) {
    const char symbol = before.get(i);
    after.append(replacement(rules, symbol));
  }
}

// Rewrite the axiom `generations` times. Returns the word; `shown` is left pointing at its text if
// it is short enough to be shown, or at nothing.
std::string grow(Tracer& t, std::deque<TracedText>& texts, TracedText*& shown, const std::string& axiom,
                 const Rules& rules, int generations) {
  TracedText& first = texts.emplace_back(t.text("generation 0", axiom));
  shown = &first;
  std::string word = axiom;
  for (int generation = 1; generation <= generations; generation++) {
    std::string after = rewrite(word, rules);
    if (shown != nullptr && static_cast<int>(after.size()) <= LONGEST_SHOWN) {
      TracedText& text = texts.emplace_back(t.text("generation " + std::to_string(generation), ""));
      text.align(first, 0);
      rewrite_shown(*shown, text, rules);
      shown = &text;
    } else if (shown != nullptr) {
      t.note("Generation " + std::to_string(generation) + " has " + std::to_string(after.size()) +
             " symbols: too long to show, so it is rewritten off screen.");
      shown = nullptr;
    }
    word = after;
    t.set("generation", generation);
    t.set("symbols", word.size());
  }
  return word;
}

// Walk the turtle along the word, one unit per step. Returns the number of steps drawn.
int draw(TracedPlane& plane, TracedStack& saved, const std::string& word, TracedText* text, double angle,
         double heading) {
  const double turn = angle * fmath::PI / 180.0;
  double direction = heading * fmath::PI / 180.0;
  double x = 0.0;  // the turtle is at the end of the line being drawn
  double y = 0.0;
  int stroke = 0;
  plane.extend("stroke 0", x, y);
  std::vector<std::tuple<double, double, double>> states;  // what each point on the saved stack stands for
  int steps = 0;
  for (int i = 0; i < static_cast<int>(word.size()); i++) {
    const char symbol = word[static_cast<std::size_t>(i)];
    if (text != nullptr) {
      text->pointer("turtle", i);
    }
    if (symbol == 'F' || symbol == 'G') {
      x = snap(x + fmath::cos(direction));
      y = snap(y + fmath::sin(direction));
      plane.extend("stroke " + std::to_string(stroke), x, y);
      steps++;
    } else if (symbol == '+') {
      direction += turn;  // turn left
    } else if (symbol == '-') {
      direction -= turn;  // turn right
    } else if (symbol == '[') {
      states.emplace_back(x, y, direction);
      saved.push(plane.add(x, y));  // a dot marks the saved position
    } else if (symbol == ']') {
      std::tie(x, y, direction) = states.back();
      states.pop_back();
      plane.remove(saved.pop());
      stroke++;  // the turtle jumped back: the next steps start a new line
      plane.extend("stroke " + std::to_string(stroke), x, y);
    }
  }
  if (text != nullptr) {
    text->pointer("turtle", -1);
  }
  return steps;
}

void run(const Json& input, Tracer& t) {
  Rules rules;
  for (const Json& rule : input["rules"].as_array()) {
    rules.emplace_back(rule[0].as_string()[0], rule[1].as_string());
  }
  std::deque<TracedText> texts;
  TracedText* shown = nullptr;
  const std::string word =
      grow(t, texts, shown, input["axiom"].as_string(), rules, static_cast<int>(input["generations"].as_int()));
  TracedPlane plane = t.plane("drawing", input["plane"]);
  TracedStack saved = t.stack("saved");
  const int steps = draw(plane, saved, word, shown, input["angle"].as_double(), input["heading"].as_double());
  t.set("steps drawn", steps);
}

ALGOVIZ_TOPIC("simulation/l-system", run)

}  // namespace
