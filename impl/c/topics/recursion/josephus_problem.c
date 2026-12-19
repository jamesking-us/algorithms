// Josephus problem: n people stand in a circle and every k-th one leaves. Who is left?
//
// First by simulation on a circular linked list, then by the recurrence J(n) = (J(n - 1) + k) mod n.
#include "algoviz/topic.h"

// Seat people 0 to n - 1 in a ring, then go round removing every k-th. Return the survivor's seat.
static int simulate(AvNodes *people, int n, int k, AvList *removed) {
  AvNode *tail = av_nodes_create(people, 0);
  av_node_set_next(tail, tail);  // one person alone is a ring
  av_nodes_pointer(people, "tail", tail);
  for (int seat = 1; seat < n; seat++) {
    AvNode *person = av_nodes_create(people, seat);
    av_node_set_next(person, av_node_next(tail));
    av_node_set_next(tail, person);
    tail = person;
    av_nodes_pointer(people, "tail", tail);
  }

  AvNode *prev = tail;  // counting starts at the person after prev
  av_nodes_pointer(people, "prev", prev);
  for (int round = 0; round < n - 1; round++) {
    for (int step = 0; step < k - 1; step++) {
      prev = av_node_next(prev);  // these people count and stay
      av_nodes_pointer(people, "prev", prev);
    }
    AvNode *victim = av_node_next(prev);  // the k-th person leaves
    av_node_mark(victim, "rejected");
    int seat = av_node_value(victim);
    av_list_append(removed, seat);
    av_node_set_next(prev, av_node_next(victim));
    if (victim == tail) {
      tail = prev;
      av_nodes_pointer(people, "tail", tail);
    }
    av_nodes_free(people, victim);
  }
  av_nodes_drop(people, "prev");
  av_node_mark(tail, "done");
  return av_node_value(tail);
}

// The survivor's seat in a circle of n, counting seats from where the counting starts.
static int josephus(AvGrid *survivor, AvTracer *t, int n, int k) {
  av_enter_with(t, "josephus", {"n", av_int(n)}, {"k", av_int(k)});
  int position = 0;  // with n == 1 the only person survives
  if (n > 1) {
    // The first to leave is seat (k - 1) mod n. Counting then starts again k seats on,
    // in a circle of n - 1: the answer for n - 1, shifted by k.
    position = (josephus(survivor, t, n - 1, k) + k) % n;
  }
  av_grid_set(survivor, 0, n - 1, position);
  av_exit(t);
  return position;
}

static void run(const AvJson *input, AvTracer *t) {
  const int n = (int)av_get_int(input, "n");
  const int k = (int)av_get_int(input, "k");
  av_legend(t, "rejected", "Leaving");
  av_legend(t, "done", "Survivor");
  AvNodes *people = av_nodes(t, "circle", "list");
  AvList *removed = av_list(t, "removed", NULL);
  int seat = simulate(people, n, k, removed);
  av_set(t, "simulation", av_int(seat));

  const char **columns = AV_NEW(const char *, n);
  for (int m = 1; m <= n; m++) columns[m - 1] = av_format("%d", m);
  const char *rows[] = {"J(n)"};
  AvGrid *survivor = av_table(t, "J", rows, 1, columns, n);
  int position = josephus(survivor, t, n, k);
  av_grid_mark(survivor, 0, n - 1, "done");
  av_set(t, "recurrence", av_int(position));
}

ALGOVIZ_TOPIC("recursion/josephus-problem", run);
