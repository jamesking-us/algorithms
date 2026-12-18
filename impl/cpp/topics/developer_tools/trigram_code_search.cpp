// Trigram index for code search: to find a string in many files without reading them all, index every
// file by the three-character pieces (trigrams) it contains. Each trigram has a posting list: the files it
// occurs in. A file that contains the query must contain every trigram of the query, so intersecting those
// posting lists gives the only files that can match. They are candidates, not answers: each is then read
// to confirm, because the trigrams may all be there without being next to each other.
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Index = std::map<std::string, std::vector<int>>;

// The distinct three-character pieces of a text, in order of first appearance.
std::vector<std::string> trigrams(const std::string& text) {
  std::vector<std::string> found;
  for (std::size_t i = 0; i + 3 <= text.size(); i++) {
    const std::string piece = text.substr(i, 3);
    if (std::find(found.begin(), found.end(), piece) == found.end()) found.push_back(piece);
  }
  return found;
}

// The posting list of every trigram: the numbers of the files that contain it, ascending.
Index build_index(const std::vector<std::string>& contents) {
  Index index;
  for (int file = 0; file < static_cast<int>(contents.size()); file++) {
    for (const std::string& piece : trigrams(contents[static_cast<std::size_t>(file)])) index[piece].push_back(file);
  }
  return index;
}

// The numbers in both of two ascending lists, found by walking the two together.
std::vector<int> intersect(const std::vector<int>& a, const std::vector<int>& b) {
  std::vector<int> both;
  std::size_t i = 0;
  std::size_t j = 0;
  while (i < a.size() && j < b.size()) {
    if (a[i] == b[j]) {
      both.push_back(a[i]);
      i++;
      j++;
    } else if (a[i] < b[j]) {
      i++;
    } else {
      j++;
    }
  }
  return both;
}

// Find the files that contain the query. Return the candidates the index gives and, of those, the
// files that really match.
std::pair<std::vector<int>, std::vector<int>> search(const std::string& query, const std::vector<std::string>& contents,
                                                     const Index& index, TracedGrid& lists, TracedGrid& files,
                                                     Tracer& t) {
  std::vector<int> candidates;  // without a trigram to look up, every file is a candidate
  for (int file = 0; file < static_cast<int>(contents.size()); file++) candidates.push_back(file);
  t.set("candidates", static_cast<int>(candidates.size()));
  for (const std::string& piece : trigrams(query)) {
    const int row = lists.add_row("\"" + piece + "\"");
    const auto entry = index.find(piece);
    const std::vector<int> posting = entry == index.end() ? std::vector<int>{} : entry->second;
    for (const int file : posting) lists.set_text(row, file, "x");
    candidates = intersect(candidates, posting);
    for (const int file : candidates) lists.mark(row, file, "frontier");
    t.set("candidates", static_cast<int>(candidates.size()));
    if (candidates.empty()) break;  // no file has every trigram so far: nothing can match
  }
  std::vector<int> matches;
  int scanned = 0;
  t.set("files read", scanned);
  for (const int file : candidates) {  // confirm each candidate by reading it
    files.mark(file, 0, "active");
    scanned++;
    t.set("files read", scanned);
    if (contents[static_cast<std::size_t>(file)].find(query) != std::string::npos) {
      matches.push_back(file);
      files.set_text(file, 0, "yes");
      files.mark(file, 0, "done");
    } else {
      files.set_text(file, 0, "no");
      files.mark(file, 0, "path");
    }
  }
  return {candidates, matches};
}

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_string());
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Still a candidate");
  t.legend("active", "Being read");
  t.legend("done", "Contains the query");
  t.legend("path", "Read for nothing");
  const std::vector<std::string> names = strings(input["names"]);
  const std::vector<std::string> contents = strings(input["contents"]);
  const std::string query = input["query"].as_string();
  const Index index = build_index(contents);
  t.set("query", "\"" + query + "\"");
  t.set("trigrams in the index", static_cast<int>(index.size()));
  std::vector<std::string> rows;
  for (std::size_t f = 0; f < names.size(); f++) rows.push_back(names[f] + ": " + contents[f]);
  TracedGrid files = t.table("files", rows, {"match"});
  TracedGrid lists = t.table("posting lists", {}, names);
  if (query.size() < 3) {
    t.note("The query is shorter than three characters and so has no trigram: the index cannot rule out "
           "any file, and every file must be read");
  }
  const auto [candidates, matches] = search(query, contents, index, lists, files, t);
  if (query.size() >= 3 && matches.size() < candidates.size()) {
    t.note(std::to_string(candidates.size() - matches.size()) + " of the " + std::to_string(candidates.size()) +
           " candidates had every trigram of the query but not the query: the trigrams were there, just not side "
           "by side");
  }
  t.note(std::to_string(matches.size()) + " of " + std::to_string(names.size()) + " files match, found by reading " +
         std::to_string(candidates.size()) + " of them");
}

ALGOVIZ_TOPIC("developer-tools/trigram-code-search", run)

}  // namespace
