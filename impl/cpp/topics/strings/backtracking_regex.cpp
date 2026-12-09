// Regular expressions by backtracking: try one way to match, and when it fails, go back and try the next.
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Matches a whole text against an expression of characters, `.` and the repetitions `*`, `+` and `?`.
//
// A repetition applies to the single character or `.` before it. Repetitions are greedy:
// they try to take as many characters as they can, and give them back one at a time.
class Matcher {
 public:
  Matcher(TracedText& regex, TracedText& text, Tracer& t) : regex_(regex), text_(text), t_(t) {}

  bool matches() {
    bool found = match_here(0, 0);
    regex_.pointer("r", -1);
    text_.pointer("i", -1);
    if (found) {
      text_.range("match", 0, text_.size() - 1);
      t_.note("It matches, after " + std::to_string(calls_) + " calls");
    } else {
      t_.note("Every choice has been tried, in " + std::to_string(calls_) + " calls: no match");
    }
    return found;
  }

 private:
  // Does the character or `.` at regex[r] match text[i]?
  bool one(int r, int i) {
    if (i >= text_.size()) return false;
    if (regex_.peek(r) == '.') return true;
    return regex_.equal(r, text_, i);
  }

  // Does regex[r:] match all of text[i:]? Tries each choice in turn, most greedy first.
  bool match_here(int r, int i) {
    calls_++;
    t_.enter("match", {{"r", r}, {"i", i}});
    t_.set("calls", calls_);
    regex_.pointer("r", r);
    text_.pointer("i", i);
    bool found = attempt(r, i);
    t_.exit();
    return found;
  }

  bool attempt(int r, int i) {
    if (r == regex_.size()) {
      return i == text_.size();  // the expression is used up: the text must be too
    }
    char op = r + 1 < regex_.size() ? regex_.peek(r + 1) : '\0';
    if (op != '?' && op != '*' && op != '+') {  // a single character or `.`
      return one(r, i) && match_here(r + 1, i + 1);
    }
    // A repetition: the range named after it shows the characters it has taken.
    std::string piece = std::string(1, regex_.peek(r)) + op + " at " + std::to_string(r);
    if (op == '?') {  // take one, or else take none
      if (one(r, i)) {
        text_.range(piece, i, i);
        if (match_here(r + 2, i + 1)) return true;
        text_.range(piece, i, i - 1);
      }
      return match_here(r + 2, i);
    }
    // * and +: take as many as possible, then give them back one at a time.
    int fewest = op == '+' ? 1 : 0;
    int most = 0;
    while (one(r, i + most)) most++;
    for (int taken = most; taken >= fewest; taken--) {
      text_.range(piece, i, i + taken - 1);  // empty, and so not shown, when nothing is taken
      if (match_here(r + 2, i + taken)) return true;
    }
    if (fewest > 0) {
      text_.range(piece, i, i - 1);  // + never tries taking none, so its range is still showing
    }
    return false;
  }

  TracedText& regex_;
  TracedText& text_;
  Tracer& t_;
  int calls_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedText regex = t.text("regex", input["regex"].as_string());
  TracedText text = t.text("text", input["text"].as_string());
  Matcher(regex, text, t).matches();
}

ALGOVIZ_TOPIC("strings/backtracking-regex", run)

}  // namespace
