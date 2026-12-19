// Dependency resolution: choose one version of every package that is needed so that each range
// written by a chosen version is met. Backtracking does it: take the next package something needs, try its
// versions newest first, and go back when none fits. Conflict learning makes it bearable: at a dead end,
// write down which earlier choices caused it. Those choices can never appear together in a solution, so
// the search jumps straight back to one of them and never walks into the same dead end again.
#include "algoviz/topic.h"

// One need of a version: a package, and the lowest and highest version of it that is accepted.
typedef struct {
  int package;
  int lowest;
  int highest;
} Need;
typedef AV_VEC(Need) Needs;
typedef AV_VEC(Needs) NeedsList;

// A choice: a package and the place of one of its versions.
typedef struct {
  int package;
  int place;
} Choice;
typedef AV_VEC(Choice) Choices;
typedef AV_VEC(Choices) Conflicts;

// What can be installed: packages, their versions (newest first), and for each version the packages it
// needs, each with the lowest and highest version it accepts.
typedef struct {
  AvStrs names;
  AvInts *versions;
  NeedsList *needs;  // needs[p].items[i]: what version number i of package p needs
  int size;
} Registry;

static int count(const Registry *registry, int package) { return registry->versions[package].len; }

static int newest(const Registry *registry) {
  int best = 0;
  for (int p = 0; p < registry->size; p++) {
    if (registry->versions[p].items[0] > best) best = registry->versions[p].items[0];
  }
  return best;
}

static int index_of(const Registry *registry, const char *name) {
  for (int p = 0; p < registry->size; p++) {
    if (strcmp(registry->names.items[p], name) == 0) return p;
  }
  return -1;
}

static Registry *make_registry(const AvJson *packages) {
  Registry *registry = AV_NEW(Registry, 1);
  const int n = av_len(packages);
  for (int k = 0; k < n; k++) av_push(&registry->names, av_get_str(av_at(packages, k), "name"));
  registry->size = n;
  registry->versions = AV_NEW(AvInts, n + 1);
  registry->needs = AV_NEW(NeedsList, n + 1);
  for (int k = 0; k < n; k++) {
    const AvJson *package = av_at(packages, k);
    AvInts listed = {0};
    NeedsList wanted = {0};
    const AvJson *releases = av_get(package, "versions");
    for (int r = 0; r < av_len(releases); r++) {
      const AvJson *release = av_at(releases, r);
      Needs wants = {0};
      const AvJson *needs = av_get(release, "needs");
      for (int w = 0; w < av_len(needs); w++) {
        const AvJson *need = av_at(needs, w);
        Need one = {index_of(registry, av_as_str(av_at(need, 0))), (int)av_as_int(av_at(need, 1)),
                    (int)av_as_int(av_at(need, 2))};
        av_push(&wants, one);
      }
      const int version = (int)av_get_int(release, "version");
      int place = 0;  // keep the versions in falling order: an insertion sort
      while (place < listed.len && listed.items[place] > version) place++;
      av_insert(&listed, place, version);
      av_insert(&wanted, place, wants);
    }
    registry->versions[k] = listed;
    registry->needs[k] = wanted;
  }
  return registry;
}

typedef struct {
  const Registry *registry;
  bool learn;
  AvGrid *table;
  AvGrid *learned;
  AvTracer *t;
  int *chosen;     // for each package the place of its chosen version, or -1
  AvInts order;    // the packages in the order they were chosen
  Conflicts conflicts;  // learned: choices that cannot all be made together
  AvInts used;     // how often each learned conflict has ruled a version out
  int attempts;
} Resolver;

static int version_of(const Resolver *r, int package) {
  return r->registry->versions[package].items[r->chosen[package]];
}

// The column of the table that shows version number i of a package.
static int column(const Resolver *r, int package, int i) {
  return newest(r->registry) - r->registry->versions[package].items[i];
}

// The first package that a chosen version needs and that has no version chosen yet, and the package
// that needs it; (-1, -1) when every need is met. The first package of all is the root.
static void next_needed(const Resolver *r, int *package, int *by) {
  *package = -1;
  *by = -1;
  if (r->order.len == 0) {
    *package = 0;
    return;
  }
  for (int k = 0; k < r->order.len; k++) {
    const int q = r->order.items[k];
    const Needs *needs = &r->registry->needs[q].items[r->chosen[q]];
    for (int w = 0; w < needs->len; w++) {
      if (r->chosen[needs->items[w].package] < 0) {
        *package = needs->items[w].package;
        *by = q;
        return;
      }
    }
  }
}

// A chosen package whose range version i of package p breaks, or that breaks a range of that version;
// -1 if it fits with every choice made so far.
static int clash(const Resolver *r, int p, int i) {
  const int v = r->registry->versions[p].items[i];
  for (int k = 0; k < r->order.len; k++) {
    const int q = r->order.items[k];
    const Needs *theirs = &r->registry->needs[q].items[r->chosen[q]];
    for (int w = 0; w < theirs->len; w++) {
      const Need need = theirs->items[w];
      if (need.package == p && (v < need.lowest || v > need.highest)) return q;
    }
    const Needs *mine = &r->registry->needs[p].items[i];
    for (int w = 0; w < mine->len; w++) {
      const Need need = mine->items[w];
      if (need.package == q && (version_of(r, q) < need.lowest || version_of(r, q) > need.highest)) return q;
    }
  }
  return -1;
}

// A learned conflict that choosing version i of package p would complete, or -1.
static int ruled_out(const Resolver *r, int p, int i) {
  for (int k = 0; k < r->conflicts.len; k++) {
    bool complete = true;
    const Choices *conflict = &r->conflicts.items[k];
    for (int c = 0; c < conflict->len; c++) {
      const Choice choice = conflict->items[c];
      const bool made = choice.package == p ? choice.place == i : r->chosen[choice.package] == choice.place;
      if (!made) complete = false;
    }
    if (complete) return k;
  }
  return -1;
}

// Record that the choices blamed leave package p without a version.
static void learn_conflict(Resolver *r, const bool *blame, int p) {
  Choices conflict = {0};
  const char *text = "";
  for (int k = 0; k < r->order.len; k++) {
    const int q = r->order.items[k];
    if (!blame[q]) continue;
    Choice choice = {q, r->chosen[q]};
    av_push(&conflict, choice);
    text = av_format("%s%s%s %d", text, text[0] == '\0' ? "" : " + ", r->registry->names.items[q], version_of(r, q));
  }
  av_push(&r->conflicts, conflict);
  av_push(&r->used, 0);
  if (r->learned != NULL) {
    const int row = av_grid_add_row(
        r->learned, av_format("%s: no %s", text[0] == '\0' ? "whatever is chosen" : text, r->registry->names.items[p]));
    av_grid_set(r->learned, row, 0, 0);
  }
}

// Going back past package p: what was found out about its versions held only for the choices made
// before it.
static void forget(Resolver *r, int p) {
  for (int i = 0; i < count(r->registry, p); i++) av_grid_mark(r->table, p, column(r, p, i), "idle");
}

// Choose versions until nothing more is needed. Return NULL on success. On failure return the
// packages whose present choices are to blame: with those choices there is no solution.
static bool *solve(Resolver *r) {
  int p;
  int by;
  next_needed(r, &p, &by);
  if (p < 0) return NULL;
  const int n = r->registry->size;
  bool *blame = AV_NEW(bool, n + 1);
  if (by >= 0) blame[by] = true;
  for (int i = 0; i < count(r->registry, p); i++) {
    const int q = clash(r, p, i);
    if (q >= 0) {
      blame[q] = true;
      av_grid_mark(r->table, p, column(r, p, i), "target");
      continue;
    }
    const int known = r->learn ? ruled_out(r, p, i) : -1;
    if (known >= 0) {
      const Choices *conflict = &r->conflicts.items[known];
      for (int c = 0; c < conflict->len; c++) {
        if (conflict->items[c].package != p) blame[conflict->items[c].package] = true;
      }
      av_grid_mark(r->table, p, column(r, p, i), "visited");
      r->used.items[known]++;
      if (r->learned != NULL) av_grid_set(r->learned, known, 0, r->used.items[known]);
      continue;
    }
    r->chosen[p] = i;
    av_push(&r->order, p);
    r->attempts++;
    av_set(r->t, "versions tried", av_int(r->attempts));
    av_grid_mark(r->table, p, column(r, p, i), "done");
    bool *below = solve(r);
    if (below == NULL) return NULL;
    (void)av_pop(&r->order);
    r->chosen[p] = -1;
    av_grid_mark(r->table, p, column(r, p, i), "frontier");
    if (r->learn && !below[p]) {
      forget(r, p);
      return below;  // the dead end did not depend on p at all: no other version of p can help
    }
    for (int other = 0; other < n; other++) {
      if (below[other] && other != p) blame[other] = true;
    }
  }
  forget(r, p);
  if (r->learn) learn_conflict(r, blame, p);
  return blame;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Chosen");
  av_legend(t, "target", "Clashes with a choice already made");
  av_legend(t, "frontier", "Tried: led to a dead end");
  av_legend(t, "visited", "Skipped: a learned conflict rules it out");
  const Registry *registry = make_registry(av_get(input, "packages"));
  const bool learn = av_get_bool(input, "learn");
  const int top = newest(registry);
  AvStrs columns = {0};
  for (int c = 0; c < top; c++) av_push(&columns, av_format("v%d", top - c));
  AvGrid *table = av_table(t, "versions", registry->names.items, registry->names.len, columns.items, columns.len);
  for (int p = 0; p < registry->size; p++) {
    for (int k = 0; k < registry->versions[p].len; k++) {
      const int v = registry->versions[p].items[k];
      av_grid_set(table, p, top - v, v);
    }
  }
  AvGrid *learned = NULL;
  if (learn) {
    static const char *const no_rows[] = {""};
    static const char *const learned_columns[] = {"times used"};
    learned = av_table(t, "learned conflicts", no_rows, 0, learned_columns, 1);
  }
  Resolver *resolver = AV_NEW(Resolver, 1);
  resolver->registry = registry;
  resolver->learn = learn;
  resolver->table = table;
  resolver->learned = learned;
  resolver->t = t;
  resolver->chosen = AV_NEW(int, registry->size + 1);
  for (int p = 0; p < registry->size; p++) resolver->chosen[p] = -1;
  av_set(t, "versions tried", av_int(0));
  const bool *failed = solve(resolver);
  const int tried = resolver->attempts;
  if (failed == NULL) {
    const char *picked = "";
    for (int k = 0; k < resolver->order.len; k++) {
      const int p = resolver->order.items[k];
      picked = av_format("%s%s%s %d", picked, picked[0] == '\0' ? "" : ", ", registry->names.items[p],
                         version_of(resolver, p));
    }
    av_note(t, av_format("Solved after trying %d versions: %s", tried, picked));
  } else if (learn) {
    av_note(t, av_format("There is no solution, found after trying %d versions. The learned conflicts, read from the "
                         "top, are the explanation: each follows from the ranges and the lines above it",
                         tried));
  } else {
    av_note(t, av_format("There is no solution, found after trying %d versions", tried));
  }
}

ALGOVIZ_TOPIC("developer-tools/dependency-resolution", run);
