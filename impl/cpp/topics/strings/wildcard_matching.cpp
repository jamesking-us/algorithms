// Wildcard matching: does a pattern with ? (any one character) and * (any run of characters) match the whole text?
//
// Two ways: a table of every prefix of the pattern against every prefix of the text, or one pass
// with two pointers that backs up to the last * whenever the characters disagree.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// An empty label, then one label per character.
std::vector<std::string> labels(const std::string& s) {
  std::vector<std::string> out{""};
  for (char ch : s) out.emplace_back(1, ch);
  return out;
}

// Follow one way the pattern matches back from the corner, marking the cells it passes through.
void trace_back(TracedGrid& table, TracedText& pattern, TracedText& text) {
  int i = pattern.size();
  int j = text.size();
  table.mark(i, j, "path");
  while (i > 0 || j > 0) {
    if (i > 0 && pattern.peek(i - 1) == '*') {
      if (j > 0 && table.value(i, j - 1) == 1) {
        text.mark(j - 1, "visited");  // swallowed by the *
        j--;
      } else {
        i--;
      }
    } else {
      text.mark(j - 1, "done");  // matched by a letter or a ?
      i--;
      j--;
    }
    table.mark(i, j, "path");
  }
}

// Row i, column j of the table is 1 if the first i characters of the pattern match the first j of the text.
bool match_table(TracedText& text, TracedText& pattern, Tracer& t) {
  int n = text.size();
  int m = pattern.size();
  TracedGrid table = t.table("matches", labels(pattern.str()), labels(text.str()));
  table.set(0, 0, 1);  // the empty pattern matches the empty text
  for (int j = 1; j <= n; j++) {
    table.set(0, j, 0);  // and nothing longer
  }
  for (int i = 1; i <= m; i++) {
    char p = pattern.get(i - 1);
    for (int j = 0; j <= n; j++) {
      int value;
      if (p == '*') {
        // The * matches nothing (the row above), or one more character than it did to the left.
        int above = table.get(i - 1, j);
        if (above == 1) {
          value = 1;
        } else if (j > 0) {
          value = table.get(i, j - 1);
        } else {
          value = 0;
        }
      } else if (j == 0) {
        value = 0;  // a ? or a letter needs a character
      } else if (p == '?' || text.equal(j - 1, pattern, i - 1)) {
        value = table.get(i - 1, j - 1);  // this character matches: the rest must match without it
      } else {
        value = 0;
      }
      table.set(i, j, value);
    }
  }
  bool matched = table.value(m, n) == 1;
  if (matched) {
    trace_back(table, pattern, text);
  } else {
    table.mark(m, n, "rejected");
  }
  return matched;
}

// Match characters left to right. On a mismatch, let the last * swallow one more character and retry after it.
bool match_greedy(TracedText& text, TracedText& pattern, Tracer& t) {
  int n = text.size();
  int m = pattern.size();
  int i = 0;  // the next character of the text
  int j = 0;  // the next character of the pattern
  int star = -1;  // where the last * seen in the pattern is, or -1
  int star_from = 0;  // where in the text that * begins
  int resume = 0;  // where in the text the pattern after the * starts: the * swallowed the characters between
  while (i < n) {
    text.pointer("i", i);
    pattern.pointer("j", j);
    char p = j < m ? pattern.get(j) : '\0';
    if (p == '*') {
      if (resume > star_from) {
        text.range("star span", 0, -1);  // the earlier * is settled
      }
      star = j;  // try the * on nothing first
      star_from = i;
      resume = i;
      pattern.pointer("star", star);
      j++;
    } else if (p != '\0' && (p == '?' || text.equal(i, pattern, j))) {
      i++;
      j++;
    } else if (star >= 0) {
      // Back up: the last * swallows one more character, and the pattern after it starts again there.
      resume++;
      text.range("star span", star_from, resume - 1);
      i = resume;
      j = star + 1;
    } else {
      t.note("Text position " + std::to_string(i) + " cannot be matched and there is no * to fall back on");
      break;
    }
  }
  if (i == n) {
    while (j < m && pattern.get(j) == '*') {
      j++;  // a * left at the end matches nothing
    }
  }
  text.pointer("i", -1);
  pattern.pointer("j", j < m ? j : -1);
  return i == n && j == m;
}

void run(const Json& input, Tracer& t) {
  TracedText text = t.text("text", input["text"].as_string());
  TracedText pattern = t.text("pattern", input["pattern"].as_string());
  bool matched;
  if (input["method"].as_string() == "table") {
    t.legend("visited", "Swallowed by *");
    t.legend("done", "Matched");
    matched = match_table(text, pattern, t);
  } else {
    matched = match_greedy(text, pattern, t);
  }
  t.set("match", matched ? "yes" : "no");
}

ALGOVIZ_TOPIC("strings/wildcard-matching", run)

}  // namespace
