// Edit formats, search and replace: an agent changes a file by naming a piece of text that is in
// it and the text to put in its place. The edit is applied only if the search text occurs exactly
// once: no match means the file is not what the agent thinks it is, and two matches leave it unclear
// which one was meant.
//
// No language model runs here: the edits are scripted, where a real agent's model would write them.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Edit {
  std::string search;
  std::string replace;
};

// Where the search text occurs in the file. Stops at the second match: two is already too many.
std::vector<int> find_matches(TracedText& file, TracedText& search) {
  int n = file.size();
  int m = search.size();
  std::vector<int> matches;
  for (int start = 0; start <= n - m; start++) {
    search.align(file, start);
    int matched = 0;
    while (matched < m && file.equal(start + matched, search, matched)) {
      matched++;
    }
    if (matched == m) {
      matches.push_back(start);
      if (matches.size() == 2) break;
    }
  }
  return matches;
}

// Replace the one occurrence of the search text. Return where it matched (at most two places are
// reported); the file changes only if that is exactly one place.
std::vector<int> apply_edit(TracedText& file, TracedText& search, const std::string& replacement) {
  std::vector<int> matches = find_matches(file, search);
  if (matches.size() == 1) {
    int at = matches[0];
    search.align(file, at);
    file.splice(at, search.size(), replacement);
    for (int i = at; i < at + static_cast<int>(replacement.size()); i++) {
      file.mark(i, "done");
    }
  }
  return matches;
}

// Apply the edits one after another, each to the file the earlier ones left. Return the number of
// matches each edit found (2 stands for two or more).
std::vector<int> apply_all(TracedText& file, const std::vector<Edit>& edits, Tracer& t) {
  TracedText search = t.text("search", "");
  TracedText replace = t.text("replace", "");
  std::vector<int> counts;
  int applied = 0;
  for (int k = 0; k < static_cast<int>(edits.size()); k++) {
    const Edit& edit = edits[static_cast<std::size_t>(k)];
    if (!counts.empty() && counts.back() == 2) {
      file.range("first match", 0, -1);  // the refused edit's two matches are no longer shown
      file.range("second match", 0, -1);
    }
    search.splice(0, search.size(), edit.search);
    replace.splice(0, replace.size(), edit.replace);
    std::vector<int> matches = apply_edit(file, search, edit.replace);
    std::string name = "edit " + std::to_string(k + 1);
    if (matches.size() == 1) {
      applied++;
      t.set(name, "applied at position " + std::to_string(matches[0]));
    } else if (matches.empty()) {
      t.set(name, "refused, no match");
      t.note("Edit " + std::to_string(k + 1) +
             ": the search text is nowhere in the file. The file is not what the edit was written against, so the "
             "edit is refused and nothing changes");
    } else {
      file.range("first match", matches[0], matches[0] + search.size() - 1);
      file.range("second match", matches[1], matches[1] + search.size() - 1);
      t.set(name, "refused, more than one match");
      t.note("Edit " + std::to_string(k + 1) + ": the search text matches at position " + std::to_string(matches[0]) +
             " and again at " + std::to_string(matches[1]) +
             ", and nothing says which was meant. The edit is refused and nothing changes");
    }
    counts.push_back(static_cast<int>(matches.size()));
    t.set("edits applied", std::to_string(applied) + " of " + std::to_string(k + 1));
  }
  return counts;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Replaced");
  TracedText file = t.text("file", input["file"].as_string());
  std::vector<Edit> edits;
  for (const Json& item : input["edits"].as_array()) {
    edits.push_back({item["search"].as_string(), item["replace"].as_string()});
  }
  apply_all(file, edits, t);
}

ALGOVIZ_TOPIC("agents/search-replace-edit", run)

}  // namespace
