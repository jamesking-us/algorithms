// Naive pattern matching: try the pattern at every position of the text, one after another.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::string joined(const std::vector<int>& positions) {
  std::string out;
  for (int position : positions) {
    if (!out.empty()) out += ", ";
    out += std::to_string(position);
  }
  return out;
}

// Every position of the text at which the pattern occurs.
std::vector<int> find_all(TracedText& text, TracedText& pattern, Tracer& t) {
  int n = text.size();
  int m = pattern.size();
  std::vector<int> found;
  for (int start = 0; start + m <= n; start++) {
    pattern.align(text, start);
    int matched = 0;
    while (matched < m && text.equal(start + matched, pattern, matched)) matched++;
    if (matched == m) {
      found.push_back(start);
      for (int i = start; i < start + m; i++) text.mark(i, "done");
      t.set("matches", joined(found));
    }
  }
  return found;
}

void run(const Json& input, Tracer& t) {
  TracedText text = t.text("text", input["text"].as_string());
  TracedText pattern = t.text("pattern", input["pattern"].as_string());
  std::vector<int> found = find_all(text, pattern, t);
  if (found.empty()) t.note("The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/naive-pattern-matching", run)

}  // namespace
