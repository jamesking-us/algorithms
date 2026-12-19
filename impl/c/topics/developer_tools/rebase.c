// Rebasing: move a branch so that it starts from another commit. Find the merge base, the nearest
// commit both lines of history share, by walking back through parents. Then replay each commit of the
// branch on top of the new base, oldest first: the change a commit made to its parent is applied to the new
// tip as a three-way merge, and the result is a new commit with a new parent and so a new id. A commit
// whose change is already there is dropped, and a conflict stops the replay. Merging the same two tips
// instead makes one commit with two parents and rewrites nothing. Every letter stands for one line.
#include <stdint.h>

#include "algoviz/topic.h"

static int length(const char *text) { return (int)strlen(text); }

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
static uint32_t fnv1a(const char *text) {
  uint32_t h = 2166136261u;
  for (const char *p = text; *p != '\0'; p++) {
    h ^= (unsigned char)*p;
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits.
static const char *hex4(uint32_t h) {
  const uint32_t folded = (h >> 16) ^ (h % 65536);
  const char *digits = "0123456789abcdef";
  char out[5];
  int n = 0;
  for (int shift = 12; shift >= 0; shift -= 4) {
    out[n++] = digits[(folded >> shift) % 16];
  }
  out[n] = '\0';
  return av_strdup(out);
}

// Commits, each with one parent (-1 for the first), the file as it is at that commit, and an id that is
// the hash of the parent's id, the file and the message. A merge commit has a second parent.
typedef struct {
  AvStrs names;
  AvInts parent;
  AvInts other;  // the second parent of a merge commit, or -1
  AvStrs files;
  AvStrs ids;
  AvGraph *picture;
} History;

static int history_size(const History *h) { return h->names.len; }

static int add_commit(History *h, const char *name, int above_commit, const char *file, const char *message,
                      int second) {
  const char *above = above_commit >= 0 ? h->ids.items[above_commit] : "";
  if (second >= 0) {
    above = av_format("%s+%s", above, h->ids.items[second]);
  }
  av_push(&h->names, name);
  av_push(&h->parent, above_commit);
  av_push(&h->other, second);
  av_push(&h->files, file);
  av_push(&h->ids, hex4(fnv1a(av_format("%s|%s|%s", above, file, message))));
  return history_size(h) - 1;
}

static int commit_index(const History *h, const char *name) { return av_strs_index(&h->names, name); }

static void mark(History *h, int commit, const char *state) {
  if (h->picture != NULL) {
    av_graph_mark_node(h->picture, commit, state);
  }
}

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

// A run of lines as it is named in a caption.
static const char *show(const char *lines) { return lines[0] == '\0' ? "nothing" : lines; }

static const char *slice(const char *text, int from, int count) { return av_format("%.*s", count, text + from); }

// Apply to `tip` the change that turns `before` into `after`: a three-way merge whose base is `before`.
// Return how many regions of the tip were changed, or -1 at a conflict.
static int replay(AvText *before, AvText *after, AvText *tip, AvTracer *t) {
  const char *base = av_strdup(av_text_str(before));
  const char *theirs = av_strdup(av_text_str(after));
  const char *ours = av_strdup(av_text_str(tip));
  const int *in_ours = align(base, ours);
  const int *in_theirs = align(base, theirs);
  const int n = length(base);
  int b = 0;  // how far the walk has come in the base, in the tip and in the commit
  int o = 0;
  int th = 0;
  int shift = 0;  // how much longer the tip has grown through the regions already applied
  int applied = 0;
  while (b < n || o < length(ours) || th < length(theirs)) {
    int end = b;
    while (end < n && (in_ours[end] < 0 || in_theirs[end] < 0)) {
      end++;
    }
    const int our_end = end < n ? in_ours[end] : length(ours);
    const int their_end = end < n ? in_theirs[end] : length(theirs);
    if (end == b && our_end == o && their_end == th) {  // a line all three have: step over it
      b++;
      o++;
      th++;
      continue;
    }
    const char *was = slice(base, b, end - b);
    const char *mine = slice(ours, o, our_end - o);
    const char *changed = slice(theirs, th, their_end - th);
    if (strcmp(changed, was) != 0) {  // the commit changed this region
      for (int k = th; k < their_end; k++) {
        av_text_mark(after, k, "frontier");
      }
      if (strcmp(mine, was) == 0) {
        av_text_splice(tip, o + shift, our_end - o, changed);
        for (int k = 0; k < length(changed); k++) {
          av_text_mark(tip, o + shift + k, "done");
        }
        shift += length(changed) - (our_end - o);
        applied++;
      } else if (strcmp(mine, changed) != 0) {
        for (int k = o + shift; k < our_end + shift; k++) {
          av_text_mark(tip, k, "target");
        }
        av_notef(t, "Conflict: the commit turns %s into %s, but the new base has %s there", show(was), show(changed),
                 show(mine));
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
static int merge_base(History *h, int a, int b) {
  bool *seen = AV_NEW(bool, history_size(h) + 1);
  int c = a;
  while (c >= 0) {
    seen[c] = true;
    mark(h, c, "visited");
    c = h->parent.items[c];
  }
  c = b;
  while (c >= 0 && !seen[c]) {
    mark(h, c, "frontier");
    c = h->parent.items[c];
  }
  if (c >= 0) {
    mark(h, c, "pivot");
  }
  return c;
}

// Show another version of the file on a strip.
static void load(AvText *strip, const char *file) { av_text_splice(strip, 0, av_text_size(strip), file); }

// Replay the commits that `branch` has and `onto` has not on top of `onto`. Return the new tip of the
// branch, or -1 if the replay stopped at a conflict.
static int rebase(History *h, int branch, int onto, AvText *before, AvText *after, AvText *tip, AvTracer *t) {
  const int base = merge_base(h, onto, branch);
  av_set(t, "merge base", av_str(base >= 0 ? h->names.items[base] : "none"));
  if (base == onto) {
    av_notef(t, "%s already starts from %s: there is nothing to replay", h->names.items[branch], h->names.items[onto]);
    return branch;
  }
  AvInts todo = {0};  // the commits to replay, oldest first
  for (int c = branch; c != base; c = h->parent.items[c]) {
    av_insert(&todo, 0, c);
  }
  int last = onto;
  for (int k = 0; k < todo.len; k++) {
    const int c = todo.items[k];
    mark(h, c, "active");
    av_set(t, "replaying", av_str(h->names.items[c]));
    load(before, h->parent.items[c] >= 0 ? h->files.items[h->parent.items[c]] : "");
    load(after, h->files.items[c]);
    const int applied = replay(before, after, tip, t);
    if (applied < 0) {
      mark(h, c, "target");
      return -1;
    }
    if (applied == 0) {
      mark(h, c, "tree");
      av_notef(t, "The change of %s is already in the new base: it is dropped", h->names.items[c]);
      continue;
    }
    last = add_commit(h, av_format("%s'", h->names.items[c]), last, av_strdup(av_text_str(tip)), h->names.items[c], -1);
    mark(h, last, "done");
    mark(h, c, "path");
    av_notef(t, "%s makes the change of %s on a new parent, so it is a new commit: id %s, where %s is %s",
             h->names.items[last], h->names.items[c], h->ids.items[last], h->names.items[c], h->ids.items[c]);
  }
  return last;
}

// Merge `branch` into `onto`: one three-way merge of the two tips with the merge base as the base.
// Return the merge commit, or -1 at a conflict.
static int merge(History *h, int branch, int onto, AvText *before, AvText *after, AvText *tip, AvTracer *t) {
  const int base = merge_base(h, onto, branch);
  av_set(t, "merge base", av_str(base >= 0 ? h->names.items[base] : "none"));
  if (base == onto || base == branch) {
    av_note(t, "One tip is an ancestor of the other: there is nothing to merge");
    return base == onto ? branch : onto;
  }
  load(before, base >= 0 ? h->files.items[base] : "");
  load(after, h->files.items[branch]);
  if (replay(before, after, tip, t) < 0) {
    mark(h, branch, "target");
    return -1;
  }
  const int made = add_commit(h, "m", onto, av_strdup(av_text_str(tip)), "merge", branch);
  mark(h, made, "done");
  return made;
}

// The history as a picture: the line that leads to `onto`, and anything made by the run, in one row, and
// the other commits in a row below; a commit sits one column to the right of its parent.
static AvJson *drawing(const History *h, int onto, int first_new) {
  const int count = history_size(h);
  bool *upper = AV_NEW(bool, count + 1);
  for (int k = first_new; k < count; k++) {
    upper[k] = true;
  }
  for (int c = onto; c >= 0; c = h->parent.items[c]) {
    upper[c] = true;
  }
  int *column = AV_NEW(int, count + 1);
  int columns = 1;
  for (int k = 0; k < count; k++) {
    if (h->parent.items[k] >= 0) {
      column[k] = column[h->parent.items[k]] + 1;
    }
    if (columns < column[k] + 1) {
      columns = column[k] + 1;
    }
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int k = 0; k < count; k++) {
    const double x = (2.0 * column[k] + 1) / (2.0 * columns);
    AvJson *node = av_json_push(nodes, av_json(av_json_object()));
    av_json_put(node, "label", av_str(h->names.items[k]));
    av_json_put(node, "x", av_real(x));
    av_json_put(node, "y", av_real(upper[k] ? 0.25 : 0.8));
    if (h->parent.items[k] >= 0) {
      const int pair[2] = {k, h->parent.items[k]};
      av_json_push(edges, av_int_list(pair, 2));
    }
    if (h->other.items[k] >= 0) {
      const int pair[2] = {k, h->other.items[k]};
      av_json_push(edges, av_int_list(pair, 2));
    }
  }
  return spec;
}

static History read_history(const AvJson *input) {
  History h = {0};
  const AvJson *commits = av_get(input, "commits");
  for (int k = 0; k < av_len(commits); k++) {
    const AvJson *commit = av_at(commits, k);
    const char *above = av_get_str(commit, "parent");
    const char *name = av_get_str(commit, "name");
    add_commit(&h, name, above[0] == '\0' ? -1 : commit_index(&h, above), av_get_str(commit, "file"), name, -1);
  }
  return h;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Not made yet");
  av_legend(t, "visited", "Ancestor of the new base");
  av_legend(t, "frontier", "On the branch only");
  av_legend(t, "pivot", "Merge base");
  av_legend(t, "active", "Being replayed");
  av_legend(t, "done", "New commit, and the lines it changed");
  av_legend(t, "path", "Replayed: the old commit is left behind");
  av_legend(t, "tree", "Dropped: already in the new base");
  av_legend(t, "target", "Conflict");
  const bool merging = strcmp(av_get_str(input, "mode"), "merge") == 0;
  History h = read_history(input);
  const int originals = history_size(&h);
  const int branch = commit_index(&h, av_get_str(input, "branch"));
  const int onto = commit_index(&h, av_get_str(input, "onto"));
  // A first run, not shown, finds out which commits will be made, so that the picture has a place for each.
  History plan = read_history(input);
  AvTracer *quiet = av_tracer_none();
  AvText *quiet_before = av_text(quiet, "parent", "");
  AvText *quiet_after = av_text(quiet, "commit", "");
  AvText *quiet_tip = av_text(quiet, "tip", plan.files.items[onto]);
  if (merging) {
    merge(&plan, branch, onto, quiet_before, quiet_after, quiet_tip, quiet);
  } else {
    rebase(&plan, branch, onto, quiet_before, quiet_after, quiet_tip, quiet);
  }
  AvGraph *picture = av_graph(t, "history", drawing(&plan, onto, originals), NULL);
  h.picture = picture;
  for (int k = originals; k < history_size(&plan); k++) {
    mark(&h, k, "rejected");
  }
  AvText *before = av_text(t, "parent", "");
  AvText *after = av_text(t, "commit", "");
  AvText *tip = av_text(t, "new tip", h.files.items[onto]);
  if (merging) {
    const int made = merge(&h, branch, onto, before, after, tip, t);
    if (made < 0) {
      av_note(t, "The merge stops with a conflict left to resolve by hand");
    } else if (made >= originals) {
      av_notef(t,
               "One new commit, m, has two parents, %s and %s. Nothing was rewritten: every old commit is still in "
               "the history, and the history is no longer a line",
               h.names.items[onto], h.names.items[branch]);
    }
    return;
  }
  const int made = rebase(&h, branch, onto, before, after, tip, t);
  const int replayed = history_size(&h) - originals;
  if (made < 0) {
    av_notef(t,
             "The replay stops after %d new commit%s. Someone has to resolve the conflict and continue, or give up and "
             "go back to %s",
             replayed, replayed != 1 ? "s" : "", h.names.items[branch]);
  } else if (made >= originals) {
    av_notef(t,
             "The branch now ends at %s, in one line after %s, as if the work had started there. The commits are new "
             "ones; the old ones are left behind with no branch on them",
             h.names.items[made], h.names.items[onto]);
  } else if (made == onto) {
    av_notef(t, "Every change of the branch is already in %s: the branch now ends there", h.names.items[onto]);
  }
}

ALGOVIZ_TOPIC("developer-tools/rebase", run);
