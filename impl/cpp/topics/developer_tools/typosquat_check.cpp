// Typosquat check: before installing a package, compare its name with the names in a registry of known
// packages. A name that is in the registry passes. A name that is not, but is only an edit or two away from
// one that is, is probably a typo, or a trap registered by someone who counts on that typo. A name that is
// near nothing may have been made up. The edit distance is the classic dynamic programme; two cheap lower
// bounds on it, from the lengths and from the letter counts, skip most of the registry without it.
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int LENGTH_GAP = 0;  // the columns of the registry table
constexpr int LETTER_GAP = 1;
constexpr int DISTANCE = 2;

// The difference in length. Every insertion or deletion changes the length by one, so the edit
// distance is at least this.
int length_gap(const std::string& a, const std::string& b) {
  return std::abs(static_cast<int>(a.size()) - static_cast<int>(b.size()));
}

// Count the letters that `a` has too many of and the letters it has too few of, compared with `b`. One
// edit can fix at most one of each, so the edit distance is at least the larger count.
int letter_gap(const std::string& a, const std::string& b) {
  std::vector<int> counts(128, 0);  // one counter per ASCII character
  for (const char ch : a) counts[static_cast<unsigned char>(ch)]++;
  for (const char ch : b) counts[static_cast<unsigned char>(ch)]--;
  int too_many = 0;
  int too_few = 0;
  for (const int count : counts) {
    if (count > 0) {
      too_many += count;
    } else {
      too_few -= count;
    }
  }
  return std::max(too_many, too_few);
}

// The fewest single-letter insertions, deletions and substitutions that turn `a` into `b`. Cell (i, j)
// holds the distance between the first i letters of `a` and the first j of `b`.
int edit_distance(const std::string& a, const std::string& b, TracedGrid& table) {
  const int n = static_cast<int>(a.size());
  const int m = static_cast<int>(b.size());
  for (int i = 0; i <= n; i++) table.set(i, 0, i);
  for (int j = 1; j <= m; j++) table.set(0, j, j);
  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      const int change = a[static_cast<std::size_t>(i - 1)] == b[static_cast<std::size_t>(j - 1)] ? 0 : 1;
      int best = table.value(i - 1, j - 1) + change;  // keep or substitute a letter
      best = std::min(best, table.value(i - 1, j) + 1);  // delete a letter of a
      best = std::min(best, table.value(i, j - 1) + 1);  // insert a letter of b
      table.set(i, j, best);
    }
  }
  return table.value(n, m);
}

// The row and column headings of a distance table: an empty one, then each letter.
std::vector<std::string> letters(const std::string& name) {
  std::vector<std::string> labels = {""};
  for (const char ch : name) labels.push_back(std::string(1, ch));
  return labels;
}

struct Verdict {
  std::string kind;  // "known", "near" or "unknown"
  int nearest;  // the registry entry the name is or is nearest to, -1 if none is within the limit
  int distance;
};

// Decide whether to trust a package name.
Verdict check(const std::string& proposed, const std::vector<std::string>& registry, int limit, TracedGrid& board,
              Tracer& t) {
  int nearest = -1;
  int best = limit + 1;
  int computed = 0;  // how many edit distances had to be worked out in full
  for (int k = 0; k < static_cast<int>(registry.size()); k++) {
    const std::string& name = registry[static_cast<std::size_t>(k)];
    if (name == proposed) {
      board.set(k, DISTANCE, 0);
      board.mark(k, DISTANCE, "done");
      return {"known", k, 0};
    }
    int gap = length_gap(proposed, name);
    board.set(k, LENGTH_GAP, gap);
    if (gap > limit) {
      board.mark(k, LENGTH_GAP, "rejected");
      continue;
    }
    gap = letter_gap(proposed, name);
    board.set(k, LETTER_GAP, gap);
    if (gap > limit) {
      board.mark(k, LETTER_GAP, "rejected");
      continue;
    }
    TracedGrid table = t.table("distance to " + name, letters(proposed), letters(name));
    const int distance = edit_distance(proposed, name, table);
    computed++;
    t.set("edit distances computed", computed);
    board.set(k, DISTANCE, distance);
    if (distance <= limit) {
      table.mark(static_cast<int>(proposed.size()), static_cast<int>(name.size()), "target");
      board.mark(k, DISTANCE, "target");
    } else {
      table.mark(static_cast<int>(proposed.size()), static_cast<int>(name.size()), "visited");
      board.mark(k, DISTANCE, "visited");
    }
    if (distance < best) {
      best = distance;
      nearest = k;
    }
  }
  if (nearest >= 0) return {"near", nearest, best};
  return {"unknown", -1, best};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "The same name");
  t.legend("rejected", "Too far already: skipped");
  t.legend("target", "Near: probably the name that was meant");
  t.legend("visited", "Not near");
  const std::string proposed = input["proposed"].as_string();
  std::vector<std::string> registry;
  for (const Json& name : input["registry"].as_array()) registry.push_back(name.as_string());
  const int limit = static_cast<int>(input["max_distance"].as_int());
  t.set("proposed name", proposed);
  t.set("edit distances computed", 0);
  TracedGrid board = t.table("registry", registry, {"length gap", "letter gap", "distance"});
  const Verdict verdict = check(proposed, registry, limit, board, t);
  if (verdict.kind == "known") {
    t.set("verdict", "known");
    t.note(proposed + " is in the registry: install it");
  } else if (verdict.kind == "near") {
    t.set("verdict", "likely typosquat");
    t.note(proposed + " is not in the registry, but " + registry[static_cast<std::size_t>(verdict.nearest)] + " is, " +
           std::to_string(verdict.distance) + " edit" + (verdict.distance > 1 ? "s" : "") +
           " away. Do not install it: this is what a typo, or a package planted to catch one, looks like");
  } else {
    t.set("verdict", "unknown name");
    t.note(proposed + " is not in the registry and is not within " + std::to_string(limit) +
           " edits of any name in it: it may have been made up. Do not install it without checking where the name "
           "came from");
  }
}

ALGOVIZ_TOPIC("developer-tools/typosquat-check", run)

}  // namespace
