// Three-way merge: two people (or two agents) each changed their own copy of a file, and the version
// both started from, the base, is still known. Line each copy up with the base, then walk the three
// together. Where all three agree the line is kept. Between such lines lies a region that someone changed:
// if only one side changed it, take that side; if both made the same change, take it once; if they differ,
// it is a conflict that the merge cannot decide. Every letter here stands for one line of the file.
#include "algoviz/topic.h"

// Line `side` up with `base` along a longest common subsequence. Return, for each line of the base, the
// line of `side` it is matched with, or -1 if the side changed or deleted it.
static int *align(const char *base, const char *side) {
  const int n = (int)strlen(base);
  const int m = (int)strlen(side);
  // longest[i][j]: the most lines base[i:] and side[j:] share
  int *longest = AV_NEW(int, (n + 1) * (m + 1));
#define LONGEST(i, j) longest[(i) * (m + 1) + (j)]
  for (int i = n; i-- > 0;) {
    for (int j = m; j-- > 0;) {
      if (base[i] == side[j]) {
        LONGEST(i, j) = LONGEST(i + 1, j + 1) + 1;
      } else {
        const int down = LONGEST(i + 1, j);
        const int across = LONGEST(i, j + 1);
        LONGEST(i, j) = down < across ? across : down;
      }
    }
  }
  int *match = AV_NEW(int, n + 1);
  for (int i = 0; i < n; i++) {
    match[i] = -1;
  }
  int i = 0;
  int j = 0;
  while (i < n && j < m) {
    if (base[i] == side[j]) {
      match[i] = j;
      i++;
      j++;
    } else if (LONGEST(i + 1, j) >= LONGEST(i, j + 1)) {
      i++;
    } else {
      j++;
    }
  }
#undef LONGEST
  return match;
}

// A region as it is named in a caption.
static const char *show(const char *lines) { return lines[0] == '\0' ? "nothing" : lines; }

static const char *slice(const char *text, int from, int count) { return av_format("%.*s", count, text + from); }

// Merge the changes of both sides into `merged`. Return the number of conflicts.
static int merge(AvText *base, AvText *ours, AvText *theirs, AvText *merged, AvTracer *t) {
  const char *base_lines = av_strdup(av_text_str(base));
  const char *our_lines = av_strdup(av_text_str(ours));
  const char *their_lines = av_strdup(av_text_str(theirs));
  const int *in_ours = align(base_lines, our_lines);
  const int *in_theirs = align(base_lines, their_lines);
  const int n = av_text_size(base);
  for (int i = 0; i < n; i++) {  // a base line that both sides kept is stable: the walk synchronises on these
    if (in_ours[i] >= 0 && in_theirs[i] >= 0) {
      av_text_mark(base, i, "visited");
      av_text_mark(ours, in_ours[i], "visited");
      av_text_mark(theirs, in_theirs[i], "visited");
    }
  }
  int conflicts = 0;
  int b = 0;  // how far the walk has come in the base, in ours and in theirs
  int o = 0;
  int th = 0;
  while (b < n || o < av_text_size(ours) || th < av_text_size(theirs)) {
    // The region runs up to the next stable line; if that line is next in all three, the region is
    // instead the run of stable lines that starts there.
    int end = b;
    while (end < n && (in_ours[end] < 0 || in_theirs[end] < 0)) {
      end++;
    }
    int our_end = end < n ? in_ours[end] : av_text_size(ours);
    int their_end = end < n ? in_theirs[end] : av_text_size(theirs);
    const bool stable = end == b && our_end == o && their_end == th;
    if (stable) {
      while (end < n && in_ours[end] == our_end && in_theirs[end] == their_end) {
        end++;
        our_end++;
        their_end++;
      }
    }
    av_text_range(base, "region", b, end - 1);
    av_text_range(ours, "region", o, our_end - 1);
    av_text_range(theirs, "region", th, their_end - 1);
    const char *was = slice(base_lines, b, end - b);
    const char *mine = slice(our_lines, o, our_end - o);
    const char *yours = slice(their_lines, th, their_end - th);
    const char *taken = was;  // what goes into the merged file for this region
    const char *state = "";
    if (stable) {
      // nothing changed here
    } else if (strcmp(mine, yours) == 0) {
      taken = mine;
      state = "done";
      av_notef(t, "Both sides turned %s into %s: the same change, taken once", show(was), show(mine));
    } else if (strcmp(mine, was) == 0) {
      taken = yours;
      state = "path";
      av_notef(t, "Only theirs changed this region, %s into %s: take theirs", show(was), show(yours));
    } else if (strcmp(yours, was) == 0) {
      taken = mine;
      state = "frontier";
      av_notef(t, "Only ours changed this region, %s into %s: take ours", show(was), show(mine));
    } else {
      conflicts++;
      taken = av_format("<%s|%s>", mine, yours);
      state = "target";
      av_set(t, "conflicts", av_int(conflicts));
      av_notef(t,
               "Conflict: the base had %s, ours has %s and theirs has %s. Both are written out between markers for "
               "someone to choose",
               show(was), show(mine), show(yours));
    }
    const int start = av_text_size(merged);
    if (taken[0] != '\0') {
      av_text_append(merged, taken);
    }
    if (state[0] != '\0') {
      for (int k = start; k < av_text_size(merged); k++) {
        av_text_mark(merged, k, state);
      }
    }
    b = end;
    o = our_end;
    th = their_end;
  }
  av_text_range(base, "region", 0, -1);
  av_text_range(ours, "region", 0, -1);
  av_text_range(theirs, "region", 0, -1);
  return conflicts;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Stable: the same line in all three");
  av_legend(t, "frontier", "Taken from ours");
  av_legend(t, "path", "Taken from theirs");
  av_legend(t, "done", "Same change on both sides");
  av_legend(t, "target", "Conflict");
  AvText *ours = av_text(t, "ours", av_get_str(input, "ours"));
  AvText *base = av_text(t, "base", av_get_str(input, "base"));
  AvText *theirs = av_text(t, "theirs", av_get_str(input, "theirs"));
  AvText *merged = av_text(t, "merged", "");
  av_set(t, "conflicts", av_int(0));
  const int conflicts = merge(base, ours, theirs, merged, t);
  if (conflicts == 0) {
    av_notef(t, "A clean merge: %s holds every change from both sides", av_text_str(merged));
  } else {
    av_notef(t, "The merge stops with %d conflict%s left to resolve by hand", conflicts, conflicts > 1 ? "s" : "");
  }
}

ALGOVIZ_TOPIC("developer-tools/three-way-merge", run);
