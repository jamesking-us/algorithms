// Typosquat check: before installing a package, compare its name with the names in a registry of known
// packages. A name that is in the registry passes. A name that is not, but is only an edit or two away from
// one that is, is probably a typo, or a trap registered by someone who counts on that typo. A name that is
// near nothing may have been made up. The edit distance is the classic dynamic programme; two cheap lower
// bounds on it, from the lengths and from the letter counts, skip most of the registry without it.
#include <stdlib.h>

#include "algoviz/topic.h"

enum { LENGTH_GAP = 0, LETTER_GAP = 1, DISTANCE = 2 };  // the columns of the registry table

// The difference in length. Every insertion or deletion changes the length by one, so the edit
// distance is at least this.
static int length_gap(const char *a, const char *b) { return abs((int)strlen(a) - (int)strlen(b)); }

// Count the letters that `a` has too many of and the letters it has too few of, compared with `b`. One
// edit can fix at most one of each, so the edit distance is at least the larger count.
static int letter_gap(const char *a, const char *b) {
  int counts[256] = {0};  // one counter per character
  for (const char *p = a; *p != '\0'; p++) {
    counts[(unsigned char)*p]++;
  }
  for (const char *p = b; *p != '\0'; p++) {
    counts[(unsigned char)*p]--;
  }
  int too_many = 0;
  int too_few = 0;
  for (int k = 0; k < 256; k++) {
    if (counts[k] > 0) {
      too_many += counts[k];
    } else {
      too_few -= counts[k];
    }
  }
  return too_many < too_few ? too_few : too_many;
}

// The fewest single-letter insertions, deletions and substitutions that turn `a` into `b`. Cell (i, j)
// holds the distance between the first i letters of `a` and the first j of `b`.
static int edit_distance(const char *a, const char *b, AvGrid *table) {
  const int n = (int)strlen(a);
  const int m = (int)strlen(b);
  for (int i = 0; i <= n; i++) {
    av_grid_set(table, i, 0, i);
  }
  for (int j = 1; j <= m; j++) {
    av_grid_set(table, 0, j, j);
  }
  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      const int change = a[i - 1] == b[j - 1] ? 0 : 1;
      int best = av_grid_value(table, i - 1, j - 1) + change;  // keep or substitute a letter
      const int deleted = av_grid_value(table, i - 1, j) + 1;  // delete a letter of a
      best = deleted < best ? deleted : best;
      const int inserted = av_grid_value(table, i, j - 1) + 1;  // insert a letter of b
      best = inserted < best ? inserted : best;
      av_grid_set(table, i, j, best);
    }
  }
  return av_grid_value(table, n, m);
}

// The row and column headings of a distance table: an empty one, then each letter.
static const char **letters(const char *name) {
  const int n = (int)strlen(name);
  const char **labels = AV_NEW(const char *, n + 1);
  labels[0] = "";
  for (int i = 0; i < n; i++) {
    labels[i + 1] = av_format("%c", name[i]);
  }
  return labels;
}

typedef struct {
  const char *kind;  // "known", "near" or "unknown"
  int nearest;       // the registry entry the name is or is nearest to, -1 if none is within the limit
  int distance;
} Verdict;

// Decide whether to trust a package name.
static Verdict check(const char *proposed, const char *const *registry, int nregistry, int limit, AvGrid *board,
                     AvTracer *t) {
  int nearest = -1;
  int best = limit + 1;
  int computed = 0;  // how many edit distances had to be worked out in full
  for (int k = 0; k < nregistry; k++) {
    const char *name = registry[k];
    if (strcmp(name, proposed) == 0) {
      av_grid_set(board, k, DISTANCE, 0);
      av_grid_mark(board, k, DISTANCE, "done");
      return (Verdict){"known", k, 0};
    }
    int gap = length_gap(proposed, name);
    av_grid_set(board, k, LENGTH_GAP, gap);
    if (gap > limit) {
      av_grid_mark(board, k, LENGTH_GAP, "rejected");
      continue;
    }
    gap = letter_gap(proposed, name);
    av_grid_set(board, k, LETTER_GAP, gap);
    if (gap > limit) {
      av_grid_mark(board, k, LETTER_GAP, "rejected");
      continue;
    }
    const int n = (int)strlen(proposed);
    const int m = (int)strlen(name);
    AvGrid *table = av_table(t, av_format("distance to %s", name), letters(proposed), n + 1, letters(name), m + 1);
    const int distance = edit_distance(proposed, name, table);
    computed++;
    av_set(t, "edit distances computed", av_int(computed));
    av_grid_set(board, k, DISTANCE, distance);
    if (distance <= limit) {
      av_grid_mark(table, n, m, "target");
      av_grid_mark(board, k, DISTANCE, "target");
    } else {
      av_grid_mark(table, n, m, "visited");
      av_grid_mark(board, k, DISTANCE, "visited");
    }
    if (distance < best) {
      best = distance;
      nearest = k;
    }
  }
  if (nearest >= 0) {
    return (Verdict){"near", nearest, best};
  }
  return (Verdict){"unknown", -1, best};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "The same name");
  av_legend(t, "rejected", "Too far already: skipped");
  av_legend(t, "target", "Near: probably the name that was meant");
  av_legend(t, "visited", "Not near");
  const char *proposed = av_get_str(input, "proposed");
  const int nregistry = av_len(av_get(input, "registry"));
  const char **registry = av_as_strs(av_get(input, "registry"));
  const int limit = (int)av_get_int(input, "max_distance");
  av_set(t, "proposed name", av_str(proposed));
  av_set(t, "edit distances computed", av_int(0));
  const char *columns[] = {"length gap", "letter gap", "distance"};
  AvGrid *board = av_table(t, "registry", registry, nregistry, columns, 3);
  const Verdict verdict = check(proposed, registry, nregistry, limit, board, t);
  if (strcmp(verdict.kind, "known") == 0) {
    av_set(t, "verdict", av_str("known"));
    av_notef(t, "%s is in the registry: install it", proposed);
  } else if (strcmp(verdict.kind, "near") == 0) {
    av_set(t, "verdict", av_str("likely typosquat"));
    av_notef(t,
             "%s is not in the registry, but %s is, %d edit%s away. Do not install it: this is what a typo, or a "
             "package planted to catch one, looks like",
             proposed, registry[verdict.nearest], verdict.distance, verdict.distance > 1 ? "s" : "");
  } else {
    av_set(t, "verdict", av_str("unknown name"));
    av_notef(t,
             "%s is not in the registry and is not within %d edits of any name in it: it may have been made up. Do "
             "not install it without checking where the name came from",
             proposed, limit);
  }
}

ALGOVIZ_TOPIC("developer-tools/typosquat-check", run);
