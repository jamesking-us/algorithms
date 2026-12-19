// Regular expressions by backtracking: try one way to match, and when it fails, go back and try the next.
#include "algoviz/topic.h"

// Matches a whole text against an expression of characters, `.` and the repetitions `*`, `+` and `?`.
//
// A repetition applies to the single character or `.` before it. Repetitions are greedy:
// they try to take as many characters as they can, and give them back one at a time.
typedef struct {
  AvText *regex;
  AvText *text;
  AvTracer *t;
  int calls;
} Matcher;

// Does the character or `.` at regex[r] match text[i]?
static bool one(Matcher *m, int r, int i) {
  if (i >= av_text_size(m->text)) return false;
  if (av_text_peek(m->regex, r) == '.') return true;
  return av_text_equal(m->regex, r, m->text, i);
}

static bool attempt(Matcher *m, int r, int i);

// Does regex[r:] match all of text[i:]? Tries each choice in turn, most greedy first.
static bool match_here(Matcher *m, int r, int i) {
  m->calls++;
  av_enter_with(m->t, "match", {"r", av_int(r)}, {"i", av_int(i)});
  av_set(m->t, "calls", av_int(m->calls));
  av_text_pointer(m->regex, "r", r);
  av_text_pointer(m->text, "i", i);
  bool found = attempt(m, r, i);
  av_exit(m->t);
  return found;
}

static bool attempt(Matcher *m, int r, int i) {
  if (r == av_text_size(m->regex)) {
    return i == av_text_size(m->text);  // the expression is used up: the text must be too
  }
  char op = r + 1 < av_text_size(m->regex) ? av_text_peek(m->regex, r + 1) : '\0';
  if (op != '?' && op != '*' && op != '+') {  // a single character or `.`
    return one(m, r, i) && match_here(m, r + 1, i + 1);
  }
  // A repetition: the range named after it shows the characters it has taken.
  const char *piece = av_format("%c%c at %d", av_text_peek(m->regex, r), op, r);
  if (op == '?') {  // take one, or else take none
    if (one(m, r, i)) {
      av_text_range(m->text, piece, i, i);
      if (match_here(m, r + 2, i + 1)) return true;
      av_text_range(m->text, piece, i, i - 1);
    }
    return match_here(m, r + 2, i);
  }
  // * and +: take as many as possible, then give them back one at a time.
  int fewest = op == '+' ? 1 : 0;
  int most = 0;
  while (one(m, r, i + most)) most++;
  for (int taken = most; taken >= fewest; taken--) {
    av_text_range(m->text, piece, i, i + taken - 1);  // empty, and so not shown, when nothing is taken
    if (match_here(m, r + 2, i + taken)) return true;
  }
  if (fewest > 0) {
    av_text_range(m->text, piece, i, i - 1);  // + never tries taking none, so its range is still showing
  }
  return false;
}

static bool matches(Matcher *m) {
  bool found = match_here(m, 0, 0);
  av_text_pointer(m->regex, "r", -1);
  av_text_pointer(m->text, "i", -1);
  if (found) {
    av_text_range(m->text, "match", 0, av_text_size(m->text) - 1);
    av_notef(m->t, "It matches, after %d calls", m->calls);
  } else {
    av_notef(m->t, "Every choice has been tried, in %d calls: no match", m->calls);
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *regex = av_text(t, "regex", av_get_str(input, "regex"));
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  Matcher matcher = {regex, text, t, 0};
  matches(&matcher);
}

ALGOVIZ_TOPIC("strings/backtracking-regex", run);
