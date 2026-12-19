// Line blame: for every line of a file as it is now, find the commit that introduced it. Walk the
// history backwards. At each commit, line the file up with its parent's version: a line that the parent
// already has is passed on to the parent, at whatever position it has there, and a line with no partner
// was introduced by this commit and is settled. A commit can be ignored, as one that only reformats: the
// lines it changed are then passed on by position, so the blame falls on whoever wrote them before.
#include "algoviz/topic.h"

// Line `fresh` up with `old` along a longest common subsequence. Return, for each line of `fresh`, the
// line of `old` it is matched with, or -1 if it is not in `old`.
static int *align(const AvStrs *old, const AvStrs *fresh) {
  const int n = old->len;
  const int m = fresh->len;
  // longest[i][j]: the most lines old[i:] and fresh[j:] share
  int *longest = AV_NEW(int, (n + 1) * (m + 1));
#define LONGEST(i, j) longest[(i) * (m + 1) + (j)]
  for (int i = n; i-- > 0;) {
    for (int j = m; j-- > 0;) {
      if (strcmp(old->items[i], fresh->items[j]) == 0) {
        LONGEST(i, j) = LONGEST(i + 1, j + 1) + 1;
      } else {
        const int down = LONGEST(i + 1, j);
        const int across = LONGEST(i, j + 1);
        LONGEST(i, j) = down < across ? across : down;
      }
    }
  }
  int *match = AV_NEW(int, m + 1);
  for (int j = 0; j < m; j++) {
    match[j] = -1;
  }
  int i = 0;
  int j = 0;
  while (i < n && j < m) {
    if (strcmp(old->items[i], fresh->items[j]) == 0) {
      match[j] = i;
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

// For an ignored commit: where a run of lines replaced a run of the same length, pair them off in order,
// so that each changed line leads to the line it was before. Other runs stay unmatched.
static int *by_position(const int *match, int size, int old_count) {
  int *paired = AV_NEW(int, size + 1);
  memcpy(paired, match, sizeof(int) * (size_t)size);
  int before = -1;  // the last old line matched so far
  int j = 0;
  while (j < size) {
    if (match[j] >= 0) {
      before = match[j];
      j++;
      continue;
    }
    int end = j;
    while (end < size && match[end] < 0) {
      end++;
    }
    const int after = end < size ? match[end] : old_count;
    if (after - before - 1 == end - j) {
      for (int k = j; k < end; k++) {
        paired[k] = before + 1 + (k - j);
      }
    }
    j = end;
  }
  return paired;
}

// Return, for each line of the last version, the number of the commit that introduced it.
static int *blame(const AvStrs *versions, int nversions, const char *const *names, const bool *ignored, AvGrid *table,
                  AvTracer *t) {
  const int last = nversions - 1;
  const int lines = versions[last].len;
  int *where = AV_NEW(int, lines + 1);  // where each line is in the version being looked at, or -1 once it is settled
  for (int row = 0; row < lines; row++) {
    where[row] = row;
  }
  int *owner = AV_NEW(int, lines + 1);
  for (int row = 0; row < lines; row++) {
    owner[row] = -1;
  }
  int unsettled = lines;
  for (int c = last; c >= 0; c--) {
    if (unsettled == 0) {
      break;
    }
    av_set(t, "commit", av_str(names[c]));
    const int *match = NULL;    // for each line of this version, its line in the parent's version, or -1
    const int *through = NULL;  // the same, after pairing off what an ignored commit changed
    if (c > 0) {
      match = align(&versions[c - 1], &versions[c]);
      through = ignored[c] ? by_position(match, versions[c].len, versions[c - 1].len) : match;
      int same = 0;
      for (int k = 0; k < versions[c].len; k++) {
        if (match[k] >= 0) {
          same++;
        }
      }
      av_notef(t, "The diff of %s against %s: %d lines kept, %d added, %d removed%s", names[c], names[c - 1], same,
               versions[c].len - same, versions[c - 1].len - same, ignored[c] ? ". This commit is ignored" : "");
    }
    for (int row = 0; row < lines; row++) {
      if (where[row] < 0) {
        continue;
      }
      av_grid_set(table, row, c, where[row] + 1);
      if (c > 0 && through[where[row]] >= 0) {
        av_grid_mark(table, row, c, match[where[row]] >= 0 ? "frontier" : "visited");
        where[row] = through[where[row]];  // the parent has this line: the question passes to the parent
      } else {
        av_grid_mark(table, row, c, "done");  // no earlier version has it: this commit introduced the line
        owner[row] = c;
        where[row] = -1;
        unsettled--;
      }
    }
    av_set(t, "lines not settled", av_int(unsettled));
  }
  return owner;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "The parent has this line too: look there");
  av_legend(t, "done", "Introduced here: this commit is blamed");
  av_legend(t, "visited", "Changed by an ignored commit: passed on by position");
  const AvJson *commits = av_get(input, "commits");
  const int n = av_len(commits);
  const char **names = AV_NEW(const char *, n + 1);
  AvStrs *versions = AV_NEW(AvStrs, n + 1);
  for (int c = 0; c < n; c++) {
    const AvJson *commit = av_at(commits, c);
    names[c] = av_get_str(commit, "name");
    const AvJson *lines = av_get(commit, "lines");
    for (int k = 0; k < av_len(lines); k++) {
      av_push(&versions[c], av_at_str(lines, k));
    }
  }
  bool *ignored = AV_NEW(bool, n + 1);
  bool any_ignored = false;
  const AvJson *ignore = av_get(input, "ignore");
  for (int k = 0; k < av_len(ignore); k++) {
    for (int c = 0; c < n; c++) {
      if (strcmp(names[c], av_at_str(ignore, k)) == 0) {
        ignored[c] = true;
        any_ignored = true;
      }
    }
  }
  const AvStrs *latest = &versions[n - 1];
  static const char *const no_rows[] = {""};
  AvGrid *table =
      av_table(t, "history of each line", latest->len > 0 ? latest->items : no_rows, latest->len, names, n);
  const int *owner = blame(versions, n, names, ignored, table, t);
  int *counts = AV_NEW(int, n + 1);
  for (int row = 0; row < latest->len; row++) {
    counts[owner[row]]++;
  }
  const char *tally = "";
  const char *skipped = "";
  for (int c = 0; c < n; c++) {
    if (counts[c] > 0) {
      tally = av_format("%s%s%s %d", tally, tally[0] == '\0' ? "" : ", ", names[c], counts[c]);
    }
    if (ignored[c]) {
      skipped = av_format("%s%s%s", skipped, skipped[0] == '\0' ? "" : ", ", names[c]);
    }
  }
  if (any_ignored) {
    av_notef(t, "With %s ignored, the lines it only changed lead back to the commits that wrote them. Lines blamed: %s",
             skipped, tally);
  } else {
    av_notef(t,
             "Lines blamed: %s. Each line is blamed on the last commit that changed it, whatever the change was",
             tally);
  }
}

ALGOVIZ_TOPIC("developer-tools/blame", run);
