// Rebasing: move a branch so that it starts from another commit. Find the merge base, the nearest
// commit both lines of history share, by walking back through parents. Then replay each commit of the
// branch on top of the new base, oldest first: the change a commit made to its parent is applied to the new
// tip as a three-way merge, and the result is a new commit with a new parent and so a new id. A commit
// whose change is already there is dropped, and a conflict stops the replay. Merging the same two tips
// instead makes one commit with two parents and rewrites nothing. Every letter stands for one line.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::size_t at(int i) { return static_cast<std::size_t>(i); }
int length(const std::string& text) { return static_cast<int>(text.size()); }

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (const char ch : text) {
    h ^= static_cast<unsigned char>(ch);
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits.
std::string hex4(std::uint32_t h) {
  const std::uint32_t folded = (h >> 16) ^ (h % 65536);
  const std::string digits = "0123456789abcdef";
  std::string out;
  for (int shift = 12; shift >= 0; shift -= 4) out += digits[(folded >> shift) % 16];
  return out;
}

// Commits, each with one parent (-1 for the first), the file as it is at that commit, and an id that is
// the hash of the parent's id, the file and the message. A merge commit has a second parent.
class History {
 public:
  std::vector<std::string> names;
  std::vector<int> parent;
  std::vector<int> other;  // the second parent of a merge commit, or -1
  std::vector<std::string> files;
  std::vector<std::string> ids;
  TracedGraph* picture = nullptr;

  int size() const { return static_cast<int>(names.size()); }

  int add(const std::string& name, int above_commit, const std::string& file, const std::string& message,
          int second = -1) {
    std::string above = above_commit >= 0 ? ids[at(above_commit)] : "";
    if (second >= 0) above += "+" + ids[at(second)];
    names.push_back(name);
    parent.push_back(above_commit);
    other.push_back(second);
    files.push_back(file);
    ids.push_back(hex4(fnv1a(above + "|" + file + "|" + message)));
    return size() - 1;
  }

  int index(const std::string& name) const {
    for (int k = 0; k < size(); k++) {
      if (names[at(k)] == name) return k;
    }
    return -1;
  }

  void mark(int commit, const std::string& state) {
    if (picture != nullptr) picture->mark_node(commit, state);
  }
};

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

// A run of lines as it is named in a caption.
std::string show(const std::string& lines) { return lines.empty() ? "nothing" : lines; }

// Apply to `tip` the change that turns `before` into `after`: a three-way merge whose base is `before`.
// Return how many regions of the tip were changed, or -1 at a conflict.
int replay(TracedText& before, TracedText& after, TracedText& tip, Tracer& t) {
  const std::string base = before.str();
  const std::string theirs = after.str();
  const std::string ours = tip.str();
  const std::vector<int> in_ours = align(base, ours);
  const std::vector<int> in_theirs = align(base, theirs);
  const int n = length(base);
  int b = 0;  // how far the walk has come in the base, in the tip and in the commit
  int o = 0;
  int th = 0;
  int shift = 0;  // how much longer the tip has grown through the regions already applied
  int applied = 0;
  while (b < n || o < length(ours) || th < length(theirs)) {
    int end = b;
    while (end < n && (in_ours[at(end)] < 0 || in_theirs[at(end)] < 0)) end++;
    const int our_end = end < n ? in_ours[at(end)] : length(ours);
    const int their_end = end < n ? in_theirs[at(end)] : length(theirs);
    if (end == b && our_end == o && their_end == th) {  // a line all three have: step over it
      b++;
      o++;
      th++;
      continue;
    }
    const std::string was = base.substr(at(b), at(end - b));
    const std::string mine = ours.substr(at(o), at(our_end - o));
    const std::string changed = theirs.substr(at(th), at(their_end - th));
    if (changed != was) {  // the commit changed this region
      for (int k = th; k < their_end; k++) after.mark(k, "frontier");
      if (mine == was) {
        tip.splice(o + shift, our_end - o, changed);
        for (int k = 0; k < length(changed); k++) tip.mark(o + shift + k, "done");
        shift += length(changed) - (our_end - o);
        applied++;
      } else if (mine != changed) {
        for (int k = o + shift; k < our_end + shift; k++) tip.mark(k, "target");
        t.note("Conflict: the commit turns " + show(was) + " into " + show(changed) + ", but the new base has " +
               show(mine) + " there");
        return -1;
      }
    }
    b = end;
    o = our_end;
    th = their_end;
  }
  return applied;
}

// The nearest commit that both `a` and `b` descend from: mark every ancestor of `a`, then walk back
// from `b` to the first marked commit.
int merge_base(History& h, int a, int b) {
  std::vector<bool> seen(at(h.size()), false);
  int c = a;
  while (c >= 0) {
    seen[at(c)] = true;
    h.mark(c, "visited");
    c = h.parent[at(c)];
  }
  c = b;
  while (c >= 0 && !seen[at(c)]) {
    h.mark(c, "frontier");
    c = h.parent[at(c)];
  }
  if (c >= 0) h.mark(c, "pivot");
  return c;
}

// Show another version of the file on a strip.
void load(TracedText& strip, const std::string& file) { strip.splice(0, strip.size(), file); }

// Replay the commits that `branch` has and `onto` has not on top of `onto`. Return the new tip of the
// branch, or -1 if the replay stopped at a conflict.
int rebase(History& h, int branch, int onto, TracedText& before, TracedText& after, TracedText& tip, Tracer& t) {
  const int base = merge_base(h, onto, branch);
  t.set("merge base", base >= 0 ? h.names[at(base)] : "none");
  if (base == onto) {
    t.note(h.names[at(branch)] + " already starts from " + h.names[at(onto)] + ": there is nothing to replay");
    return branch;
  }
  std::vector<int> todo;  // the commits to replay, oldest first
  for (int c = branch; c != base; c = h.parent[at(c)]) todo.insert(todo.begin(), c);
  int last = onto;
  for (const int c : todo) {
    h.mark(c, "active");
    t.set("replaying", h.names[at(c)]);
    load(before, h.parent[at(c)] >= 0 ? h.files[at(h.parent[at(c)])] : "");
    load(after, h.files[at(c)]);
    const int applied = replay(before, after, tip, t);
    if (applied < 0) {
      h.mark(c, "target");
      return -1;
    }
    if (applied == 0) {
      h.mark(c, "tree");
      t.note("The change of " + h.names[at(c)] + " is already in the new base: it is dropped");
      continue;
    }
    last = h.add(h.names[at(c)] + "'", last, tip.str(), h.names[at(c)]);
    h.mark(last, "done");
    h.mark(c, "path");
    t.note(h.names[at(last)] + " makes the change of " + h.names[at(c)] + " on a new parent, so it is a new commit: id " +
           h.ids[at(last)] + ", where " + h.names[at(c)] + " is " + h.ids[at(c)]);
  }
  return last;
}

// Merge `branch` into `onto`: one three-way merge of the two tips with the merge base as the base.
// Return the merge commit, or -1 at a conflict.
int merge(History& h, int branch, int onto, TracedText& before, TracedText& after, TracedText& tip, Tracer& t) {
  const int base = merge_base(h, onto, branch);
  t.set("merge base", base >= 0 ? h.names[at(base)] : "none");
  if (base == onto || base == branch) {
    t.note("One tip is an ancestor of the other: there is nothing to merge");
    return base == onto ? branch : onto;
  }
  load(before, base >= 0 ? h.files[at(base)] : "");
  load(after, h.files[at(branch)]);
  if (replay(before, after, tip, t) < 0) {
    h.mark(branch, "target");
    return -1;
  }
  const int made = h.add("m", onto, tip.str(), "merge", branch);
  h.mark(made, "done");
  return made;
}

// The history as a picture: the line that leads to `onto`, and anything made by the run, in one row, and
// the other commits in a row below; a commit sits one column to the right of its parent.
Json drawing(const History& h, int onto, int first_new) {
  const int count = h.size();
  std::vector<bool> upper(at(count), false);
  for (int k = first_new; k < count; k++) upper[at(k)] = true;
  for (int c = onto; c >= 0; c = h.parent[at(c)]) upper[at(c)] = true;
  std::vector<int> column(at(count), 0);
  int columns = 1;
  for (int k = 0; k < count; k++) {
    if (h.parent[at(k)] >= 0) column[at(k)] = column[at(h.parent[at(k)])] + 1;
    columns = std::max(columns, column[at(k)] + 1);
  }
  Json::Array nodes;
  Json::Array edges;
  for (int k = 0; k < count; k++) {
    const double x = (2.0 * column[at(k)] + 1) / (2.0 * columns);
    nodes.push_back(Json(Json::Object{{"label", h.names[at(k)]}, {"x", x}, {"y", upper[at(k)] ? 0.25 : 0.8}}));
    if (h.parent[at(k)] >= 0) edges.push_back(Json(Json::Array{k, h.parent[at(k)]}));
    if (h.other[at(k)] >= 0) edges.push_back(Json(Json::Array{k, h.other[at(k)]}));
  }
  return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
}

History read(const Json& input) {
  History h;
  for (const Json& commit : input["commits"].as_array()) {
    const std::string above = commit["parent"].as_string();
    const std::string name = commit["name"].as_string();
    h.add(name, above.empty() ? -1 : h.index(above), commit["file"].as_string(), name);
  }
  return h;
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Not made yet");
  t.legend("visited", "Ancestor of the new base");
  t.legend("frontier", "On the branch only");
  t.legend("pivot", "Merge base");
  t.legend("active", "Being replayed");
  t.legend("done", "New commit, and the lines it changed");
  t.legend("path", "Replayed: the old commit is left behind");
  t.legend("tree", "Dropped: already in the new base");
  t.legend("target", "Conflict");
  const bool merging = input["mode"].as_string() == "merge";
  History h = read(input);
  const int originals = h.size();
  const int branch = h.index(input["branch"].as_string());
  const int onto = h.index(input["onto"].as_string());
  // A first run, not shown, finds out which commits will be made, so that the picture has a place for each.
  History plan = read(input);
  Tracer quiet = Tracer::none();
  TracedText quiet_before = quiet.text("parent", "");
  TracedText quiet_after = quiet.text("commit", "");
  TracedText quiet_tip = quiet.text("tip", plan.files[at(onto)]);
  if (merging) {
    merge(plan, branch, onto, quiet_before, quiet_after, quiet_tip, quiet);
  } else {
    rebase(plan, branch, onto, quiet_before, quiet_after, quiet_tip, quiet);
  }
  TracedGraph picture = t.graph("history", drawing(plan, onto, originals));
  h.picture = &picture;
  for (int k = originals; k < plan.size(); k++) h.mark(k, "rejected");
  TracedText before = t.text("parent", "");
  TracedText after = t.text("commit", "");
  TracedText tip = t.text("new tip", h.files[at(onto)]);
  if (merging) {
    const int made = merge(h, branch, onto, before, after, tip, t);
    if (made < 0) {
      t.note("The merge stops with a conflict left to resolve by hand");
    } else if (made >= originals) {
      t.note("One new commit, m, has two parents, " + h.names[at(onto)] + " and " + h.names[at(branch)] +
             ". Nothing was rewritten: every old commit is still in the history, and the history is no longer a line");
    }
    return;
  }
  const int made = rebase(h, branch, onto, before, after, tip, t);
  const int replayed = h.size() - originals;
  if (made < 0) {
    t.note("The replay stops after " + std::to_string(replayed) + " new commit" + (replayed != 1 ? "s" : "") +
           ". Someone has to resolve the conflict and continue, or give up and go back to " + h.names[at(branch)]);
  } else if (made >= originals) {
    t.note("The branch now ends at " + h.names[at(made)] + ", in one line after " + h.names[at(onto)] +
           ", as if the work had started there. The commits are new ones; the old ones are left behind with no branch " +
           "on them");
  } else if (made == onto) {
    t.note("Every change of the branch is already in " + h.names[at(onto)] + ": the branch now ends there");
  }
}

ALGOVIZ_TOPIC("developer-tools/rebase", run)

}  // namespace
