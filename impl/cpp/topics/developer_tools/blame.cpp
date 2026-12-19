// Line blame: for every line of a file as it is now, find the commit that introduced it. Walk the
// history backwards. At each commit, line the file up with its parent's version: a line that the parent
// already has is passed on to the parent, at whatever position it has there, and a line with no partner
// was introduced by this commit and is settled. A commit can be ignored, as one that only reformats: the
// lines it changed are then passed on by position, so the blame falls on whoever wrote them before.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::size_t at(int i) { return static_cast<std::size_t>(i); }
int count(const std::vector<std::string>& lines) { return static_cast<int>(lines.size()); }

// Line `fresh` up with `old` along a longest common subsequence. Return, for each line of `fresh`, the
// line of `old` it is matched with, or -1 if it is not in `old`.
std::vector<int> align(const std::vector<std::string>& old, const std::vector<std::string>& fresh) {
  const std::size_t n = old.size();
  const std::size_t m = fresh.size();
  // longest[i][j]: the most lines old[i:] and fresh[j:] share
  std::vector<std::vector<int>> longest(n + 1, std::vector<int>(m + 1, 0));
  for (std::size_t i = n; i-- > 0;) {
    for (std::size_t j = m; j-- > 0;) {
      if (old[i] == fresh[j]) {
        longest[i][j] = longest[i + 1][j + 1] + 1;
      } else {
        longest[i][j] = std::max(longest[i + 1][j], longest[i][j + 1]);
      }
    }
  }
  std::vector<int> match(m, -1);
  std::size_t i = 0;
  std::size_t j = 0;
  while (i < n && j < m) {
    if (old[i] == fresh[j]) {
      match[j] = static_cast<int>(i);
      i++;
      j++;
    } else if (longest[i + 1][j] >= longest[i][j + 1]) {
      i++;
    } else {
      j++;
    }
  }
  return match;
}

// For an ignored commit: where a run of lines replaced a run of the same length, pair them off in order,
// so that each changed line leads to the line it was before. Other runs stay unmatched.
std::vector<int> by_position(const std::vector<int>& match, int old_count) {
  std::vector<int> paired = match;
  const int size = static_cast<int>(match.size());
  int before = -1;  // the last old line matched so far
  int j = 0;
  while (j < size) {
    if (match[at(j)] >= 0) {
      before = match[at(j)];
      j++;
      continue;
    }
    int end = j;
    while (end < size && match[at(end)] < 0) end++;
    const int after = end < size ? match[at(end)] : old_count;
    if (after - before - 1 == end - j) {
      for (int k = j; k < end; k++) paired[at(k)] = before + 1 + (k - j);
    }
    j = end;
  }
  return paired;
}

// Return, for each line of the last version, the number of the commit that introduced it.
std::vector<int> blame(const std::vector<std::vector<std::string>>& versions, const std::vector<std::string>& names,
                       const std::vector<bool>& ignored, TracedGrid& table, Tracer& t) {
  const int last = static_cast<int>(versions.size()) - 1;
  const int lines = count(versions[at(last)]);
  std::vector<int> where(at(lines));  // where each line is in the version being looked at, or -1 once it is settled
  for (int row = 0; row < lines; row++) where[at(row)] = row;
  std::vector<int> owner(at(lines), -1);
  int unsettled = lines;
  for (int c = last; c >= 0; c--) {
    if (unsettled == 0) break;
    t.set("commit", names[at(c)]);
    std::vector<int> match;  // for each line of this version, its line in the parent's version, or -1
    std::vector<int> through;  // the same, after pairing off what an ignored commit changed
    if (c > 0) {
      match = align(versions[at(c - 1)], versions[at(c)]);
      through = ignored[at(c)] ? by_position(match, count(versions[at(c - 1)])) : match;
      const int same = static_cast<int>(std::count_if(match.begin(), match.end(), [](int line) { return line >= 0; }));
      t.note("The diff of " + names[at(c)] + " against " + names[at(c - 1)] + ": " + std::to_string(same) + " lines kept, " +
             std::to_string(static_cast<int>(match.size()) - same) + " added, " +
             std::to_string(count(versions[at(c - 1)]) - same) + " removed" +
             (ignored[at(c)] ? ". This commit is ignored" : ""));
    }
    for (int row = 0; row < lines; row++) {
      if (where[at(row)] < 0) continue;
      table.set(row, c, where[at(row)] + 1);
      if (c > 0 && through[at(where[at(row)])] >= 0) {
        table.mark(row, c, match[at(where[at(row)])] >= 0 ? "frontier" : "visited");
        where[at(row)] = through[at(where[at(row)])];  // the parent has this line: the question passes to the parent
      } else {
        table.mark(row, c, "done");  // no earlier version has it: this commit introduced the line
        owner[at(row)] = c;
        where[at(row)] = -1;
        unsettled--;
      }
    }
    t.set("lines not settled", unsettled);
  }
  return owner;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "The parent has this line too: look there");
  t.legend("done", "Introduced here: this commit is blamed");
  t.legend("visited", "Changed by an ignored commit: passed on by position");
  std::vector<std::string> names;
  std::vector<std::vector<std::string>> versions;
  for (const Json& commit : input["commits"].as_array()) {
    names.push_back(commit["name"].as_string());
    std::vector<std::string> lines;
    for (const Json& line : commit["lines"].as_array()) lines.push_back(line.as_string());
    versions.push_back(lines);
  }
  std::vector<bool> ignored(names.size(), false);
  bool any_ignored = false;
  for (const Json& name : input["ignore"].as_array()) {
    for (std::size_t c = 0; c < names.size(); c++) {
      if (names[c] == name.as_string()) {
        ignored[c] = true;
        any_ignored = true;
      }
    }
  }
  TracedGrid table = t.table("history of each line", versions.back(), names);
  const std::vector<int> owner = blame(versions, names, ignored, table, t);
  std::vector<int> counts(names.size(), 0);
  for (const int c : owner) counts[at(c)]++;
  std::string tally;
  std::string skipped;
  for (std::size_t c = 0; c < names.size(); c++) {
    if (counts[c] > 0) tally += (tally.empty() ? "" : ", ") + names[c] + " " + std::to_string(counts[c]);
    if (ignored[c]) skipped += (skipped.empty() ? "" : ", ") + names[c];
  }
  if (any_ignored) {
    t.note("With " + skipped + " ignored, the lines it only changed lead back to the commits that wrote them. " +
           "Lines blamed: " + tally);
  } else {
    t.note("Lines blamed: " + tally + ". Each line is blamed on the last commit that changed it, whatever the " +
           "change was");
  }
}

ALGOVIZ_TOPIC("developer-tools/blame", run)

}  // namespace
