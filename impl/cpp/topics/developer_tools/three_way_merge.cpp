// Three-way merge: two people (or two agents) each changed their own copy of a file, and the version
// both started from, the base, is still known. Line each copy up with the base, then walk the three
// together. Where all three agree the line is kept. Between such lines lies a region that someone changed:
// if only one side changed it, take that side; if both made the same change, take it once; if they differ,
// it is a conflict that the merge cannot decide. Every letter here stands for one line of the file.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Line `side` up with `base` along a longest common subsequence. Return, for each line of the base, the
// line of `side` it is matched with, or -1 if the side changed or deleted it.
std::vector<int> align(const std::string& base, const std::string& side) {
  const std::size_t n = base.size();
  const std::size_t m = side.size();
  // longest[i][j]: the most lines base[i:] and side[j:] share
  std::vector<std::vector<int>> longest(n + 1, std::vector<int>(m + 1, 0));
  for (std::size_t i = n; i-- > 0;) {
    for (std::size_t j = m; j-- > 0;) {
      if (base[i] == side[j]) {
        longest[i][j] = longest[i + 1][j + 1] + 1;
      } else {
        longest[i][j] = std::max(longest[i + 1][j], longest[i][j + 1]);
      }
    }
  }
  std::vector<int> match(n, -1);
  std::size_t i = 0;
  std::size_t j = 0;
  while (i < n && j < m) {
    if (base[i] == side[j]) {
      match[i] = static_cast<int>(j);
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

// A region as it is named in a caption.
std::string show(const std::string& lines) { return lines.empty() ? "nothing" : lines; }

// Merge the changes of both sides into `merged`. Return the number of conflicts.
int merge(TracedText& base, TracedText& ours, TracedText& theirs, TracedText& merged, Tracer& t) {
  const std::string base_lines = base.str();
  const std::string our_lines = ours.str();
  const std::string their_lines = theirs.str();
  const std::vector<int> in_ours = align(base_lines, our_lines);
  const std::vector<int> in_theirs = align(base_lines, their_lines);
  const int n = base.size();
  const auto at = [](int i) { return static_cast<std::size_t>(i); };
  for (int i = 0; i < n; i++) {  // a base line that both sides kept is stable: the walk synchronises on these
    if (in_ours[at(i)] >= 0 && in_theirs[at(i)] >= 0) {
      base.mark(i, "visited");
      ours.mark(in_ours[at(i)], "visited");
      theirs.mark(in_theirs[at(i)], "visited");
    }
  }
  int conflicts = 0;
  int b = 0;  // how far the walk has come in the base, in ours and in theirs
  int o = 0;
  int th = 0;
  while (b < n || o < ours.size() || th < theirs.size()) {
    // The region runs up to the next stable line; if that line is next in all three, the region is
    // instead the run of stable lines that starts there.
    int end = b;
    while (end < n && (in_ours[at(end)] < 0 || in_theirs[at(end)] < 0)) end++;
    int our_end = end < n ? in_ours[at(end)] : ours.size();
    int their_end = end < n ? in_theirs[at(end)] : theirs.size();
    const bool stable = end == b && our_end == o && their_end == th;
    if (stable) {
      while (end < n && in_ours[at(end)] == our_end && in_theirs[at(end)] == their_end) {
        end++;
        our_end++;
        their_end++;
      }
    }
    base.range("region", b, end - 1);
    ours.range("region", o, our_end - 1);
    theirs.range("region", th, their_end - 1);
    const std::string was = base_lines.substr(at(b), at(end - b));
    const std::string mine = our_lines.substr(at(o), at(our_end - o));
    const std::string yours = their_lines.substr(at(th), at(their_end - th));
    std::string taken = was;  // what goes into the merged file for this region
    std::string state;
    if (stable) {
      // nothing changed here
    } else if (mine == yours) {
      taken = mine;
      state = "done";
      t.note("Both sides turned " + show(was) + " into " + show(mine) + ": the same change, taken once");
    } else if (mine == was) {
      taken = yours;
      state = "path";
      t.note("Only theirs changed this region, " + show(was) + " into " + show(yours) + ": take theirs");
    } else if (yours == was) {
      taken = mine;
      state = "frontier";
      t.note("Only ours changed this region, " + show(was) + " into " + show(mine) + ": take ours");
    } else {
      conflicts++;
      taken = "<" + mine + "|" + yours + ">";
      state = "target";
      t.set("conflicts", conflicts);
      t.note("Conflict: the base had " + show(was) + ", ours has " + show(mine) + " and theirs has " + show(yours) +
             ". Both are written out between markers for someone to choose");
    }
    const int start = merged.size();
    if (!taken.empty()) merged.append(taken);
    if (!state.empty()) {
      for (int k = start; k < merged.size(); k++) merged.mark(k, state);
    }
    b = end;
    o = our_end;
    th = their_end;
  }
  base.range("region", 0, -1);
  ours.range("region", 0, -1);
  theirs.range("region", 0, -1);
  return conflicts;
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Stable: the same line in all three");
  t.legend("frontier", "Taken from ours");
  t.legend("path", "Taken from theirs");
  t.legend("done", "Same change on both sides");
  t.legend("target", "Conflict");
  TracedText ours = t.text("ours", input["ours"].as_string());
  TracedText base = t.text("base", input["base"].as_string());
  TracedText theirs = t.text("theirs", input["theirs"].as_string());
  TracedText merged = t.text("merged", "");
  t.set("conflicts", 0);
  const int conflicts = merge(base, ours, theirs, merged, t);
  if (conflicts == 0) {
    t.note("A clean merge: " + merged.str() + " holds every change from both sides");
  } else {
    t.note("The merge stops with " + std::to_string(conflicts) + " conflict" + (conflicts > 1 ? "s" : "") +
           " left to resolve by hand");
  }
}

ALGOVIZ_TOPIC("developer-tools/three-way-merge", run)

}  // namespace
