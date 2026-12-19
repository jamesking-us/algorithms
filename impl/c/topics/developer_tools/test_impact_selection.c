// Test impact selection: after a change, run only the tests that the change can affect. The build
// knows which file imports which. From the changed file, follow those edges to everything that imports it,
// directly or through other files; the tests reached that way are selected and the rest are skipped. The
// answer is only as good as the graph: an import made while the program runs is on no list, and a test
// that depends on it is skipped although the change can break it.
#include "algoviz/topic.h"

typedef struct {
  int u;
  int v;
} Import;  // (u, v): file v imports file u
typedef AV_VEC(Import) Imports;

// For each file, the files that import it.
static AvInts *users_of(int files, const Imports *edges) {
  AvInts *users = AV_NEW(AvInts, files + 1);
  for (int k = 0; k < edges->len; k++) av_push(&users[edges->items[k].u], edges->items[k].v);
  return users;
}

// Every file a change to `changed` can affect: the file itself and whatever imports it, through any
// number of files.
static bool *reached_from(int changed, const AvInts *users, int files) {
  bool *reached = AV_NEW(bool, files + 1);
  reached[changed] = true;
  AvInts waiting = {0};
  av_push(&waiting, changed);
  while (waiting.len > 0) {
    const int u = av_pop(&waiting);
    for (int k = 0; k < users[u].len; k++) {
      const int v = users[u].items[k];
      if (!reached[v]) {
        reached[v] = true;
        av_push(&waiting, v);
      }
    }
  }
  return reached;
}

// The same walk over the edges the build has recorded, breadth first and shown: return which files the
// change can affect as far as the build knows.
static bool *select_tests(AvGraph *g, const AvInts *users, int changed, const bool *is_test, AvQueue *worklist) {
  bool *reached = AV_NEW(bool, av_graph_size(g) + 1);
  reached[changed] = true;
  av_graph_mark_node(g, changed, "pivot");
  av_queue_push(worklist, changed);
  while (!av_queue_empty(worklist)) {
    const int u = av_queue_pop(worklist);
    for (int k = 0; k < users[u].len; k++) {
      const int v = users[u].items[k];
      av_graph_inspect(g, u, v);
      if (reached[v]) continue;
      reached[v] = true;
      av_graph_mark_edge(g, u, v, "visited");
      av_graph_mark_node(g, v, is_test[v] ? "path" : "visited");
      av_queue_push(worklist, v);
    }
  }
  return reached;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Changed");
  av_legend(t, "visited", "Can be affected");
  av_legend(t, "path", "Test selected");
  av_legend(t, "done", "Test skipped");
  av_legend(t, "rejected", "Imported at run time: not in the build's graph");
  av_legend(t, "target", "Skipped, but the change reaches it");
  AvGraph *g = av_graph(t, "files", av_get(input, "graph"), NULL);
  const int files = av_graph_size(g);
  const int changed = (int)av_get_int(input, "changed");
  const int *tests = av_as_ints(av_get(input, "tests"));
  const int ntests = av_len(av_get(input, "tests"));
  const int *seconds = av_as_ints(av_get(input, "seconds"));
  bool *is_test = AV_NEW(bool, files + 1);
  for (int k = 0; k < ntests; k++) {
    is_test[tests[k]] = true;
    av_graph_set_value(g, tests[k], seconds[k]);
  }
  Imports unrecorded = {0};
  const AvJson *unrecorded_json = av_get(input, "unrecorded");
  for (int k = 0; k < av_len(unrecorded_json); k++) {
    const AvJson *edge = av_at(unrecorded_json, k);
    Import one = {(int)av_as_int(av_at(edge, 0)), (int)av_as_int(av_at(edge, 1))};
    av_push(&unrecorded, one);
  }
  for (int k = 0; k < unrecorded.len; k++) {
    av_graph_mark_edge(g, unrecorded.items[k].u, unrecorded.items[k].v, "rejected");
    av_graph_label_edge(g, unrecorded.items[k].u, unrecorded.items[k].v, "at run time");
  }
  Imports every_edge = {0};
  Imports recorded = {0};
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    const AvEdge edge = av_graph_edge(g, k);
    const Import found = {edge.u, edge.v};
    av_push(&every_edge, found);
    bool listed = false;
    for (int j = 0; j < unrecorded.len; j++) {
      if (unrecorded.items[j].u == found.u && unrecorded.items[j].v == found.v) listed = true;
    }
    if (!listed) av_push(&recorded, found);
  }

  AvQueue *worklist = av_queue(t, "worklist", "files");
  const bool *reached = select_tests(g, users_of(files, &recorded), changed, is_test, worklist);
  int selected = 0;
  int cost = 0;
  int total = 0;
  for (int k = 0; k < ntests; k++) {
    total += seconds[k];
    if (reached[tests[k]]) {
      selected++;
      cost += seconds[k];
    } else {
      av_graph_mark_node(g, tests[k], "done");
    }
  }
  av_set(t, "tests selected", av_str(av_format("%d of %d", selected, ntests)));
  av_set(t, "seconds to run", av_str(av_format("%d of %d", cost, total)));

  const bool *really = reached_from(changed, users_of(files, &every_edge), files);  // what it can affect in fact
  AvInts missed = {0};
  for (int k = 0; k < ntests; k++) {
    if (really[tests[k]] && !reached[tests[k]]) av_push(&missed, tests[k]);
  }
  const char *name = av_graph_label(g, changed);
  if (missed.len > 0) {
    for (int k = 0; k < unrecorded.len; k++) {
      if (really[unrecorded.items[k].u]) av_graph_mark_edge(g, unrecorded.items[k].u, unrecorded.items[k].v, "target");
    }
    const char *names = "";
    for (int k = 0; k < missed.len; k++) {
      av_graph_mark_node(g, missed.items[k], "target");
      names = av_format("%s%s%s", names, names[0] == '\0' ? "" : ", ", av_graph_label(g, missed.items[k]));
    }
    av_note(t, av_format("The graph selects %d of %d tests, %d of %d seconds. But %s also reaches %s, through an "
                         "import made at run time that the graph does not have. That was skipped, and if the change "
                         "breaks it nobody is told",
                         selected, ntests, cost, total, name, names));
  } else if (selected == 0) {
    av_note(t, av_format("No test reaches %s, so nothing is selected. That is a hole in the tests, not a sign that the "
                         "change is safe",
                         name));
  } else if (selected == ntests) {
    av_note(t, av_format("Every test imports %s, directly or through other files: all %d are selected and nothing is "
                         "saved",
                         name, ntests));
  } else {
    av_note(t, av_format("%d of %d tests can be affected by the change to %s. Running only those takes %d of %d "
                         "seconds",
                         selected, ntests, name, cost, total));
  }
}

ALGOVIZ_TOPIC("developer-tools/test-impact-selection", run);
