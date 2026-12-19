// Floyd's cycle finding: a tortoise and a hare on a linked list that may loop back on itself.
#include "algoviz/topic.h"

// Return the first node of the cycle and set *length to the cycle's length, or NULL and 0 if the list ends.
static AvNode *find_cycle(AvNodes *nodes, AvTracer *t, AvNode *head, int *length_out) {
  *length_out = 0;
  // Phase 1: the hare takes two steps for every one the tortoise takes.
  AvNode *tortoise = head;
  AvNode *hare = head;
  av_nodes_pointer(nodes, "tortoise", tortoise);
  av_nodes_pointer(nodes, "hare", hare);
  int steps = 0;
  bool met = false;
  while (hare != NULL && av_node_next(hare) != NULL) {
    tortoise = av_node_next(tortoise);
    hare = av_node_next(av_node_next(hare));
    steps++;
    av_set(t, "steps", av_int(steps));
    av_nodes_pointer(nodes, "tortoise", tortoise);
    av_nodes_pointer(nodes, "hare", hare);
    if (tortoise == hare) {
      met = true;
      break;
    }
  }
  if (!met) {
    av_note(t, "The hare reached the end of the list: there is no cycle");
    return NULL;
  }
  av_node_mark(hare, "pivot");
  av_note(t, "They meet inside the cycle");

  // Phase 2: from the head and from the meeting point, at the same speed, they meet at the start.
  tortoise = head;
  av_nodes_pointer(nodes, "tortoise", tortoise);
  while (tortoise != hare) {
    tortoise = av_node_next(tortoise);
    hare = av_node_next(hare);
    av_nodes_pointer(nodes, "tortoise", tortoise);
    av_nodes_pointer(nodes, "hare", hare);
  }
  AvNode *start = tortoise;
  av_node_mark(start, "target");
  av_nodes_drop(nodes, "tortoise");

  // Phase 3: walk once round the cycle to measure it.
  int length = 1;
  av_set(t, "length", av_int(length));
  hare = av_node_next(start);
  av_nodes_pointer(nodes, "hare", hare);
  while (hare != start) {
    av_node_mark(hare, "path");
    length++;
    av_set(t, "length", av_int(length));
    hare = av_node_next(hare);
    av_nodes_pointer(nodes, "hare", hare);
  }
  av_nodes_drop(nodes, "hare");
  *length_out = length;
  return start;
}

// Link the values into a list; the last node links back to node cycle_start, if it is not -1.
static AvNode *build(AvNodes *nodes, const int *values, int n, int cycle_start) {
  AvNode **created = AV_NEW(AvNode *, n);
  for (int i = 0; i < n; i++) {
    created[i] = av_nodes_create(nodes, values[i]);
  }
  for (int i = 0; i + 1 < n; i++) {
    av_node_set_next(created[i], created[i + 1]);
  }
  if (n == 0) return NULL;
  av_nodes_pointer(nodes, "head", created[0]);
  if (cycle_start >= 0) {
    av_node_set_next(created[n - 1], created[cycle_start]);
  }
  return created[0];
}

static void run(const AvJson *input, AvTracer *t) {
  AvNodes *nodes = av_nodes(t, "list", "list");
  const AvJson *values = av_get(input, "values");
  AvNode *head = build(nodes, av_as_ints(values), av_len(values), (int)av_get_int(input, "cycle_start"));
  int length;
  find_cycle(nodes, t, head, &length);
}

ALGOVIZ_TOPIC("searching/floyd-cycle-finding", run);
