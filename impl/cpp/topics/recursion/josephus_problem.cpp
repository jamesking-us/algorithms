// Josephus problem: n people stand in a circle and every k-th one leaves. Who is left?
//
// First by simulation on a circular linked list, then by the recurrence J(n) = (J(n - 1) + k) mod n.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Seat people 0 to n - 1 in a ring, then go round removing every k-th. Return the survivor's seat.
int simulate(TracedNodes& people, int n, int k, TracedList& removed) {
  TracedNode* tail = people.create(0);
  tail->set_next(tail);  // one person alone is a ring
  people.pointer("tail", tail);
  for (int seat = 1; seat < n; seat++) {
    TracedNode* person = people.create(seat);
    person->set_next(tail->next());
    tail->set_next(person);
    tail = person;
    people.pointer("tail", tail);
  }

  TracedNode* prev = tail;  // counting starts at the person after prev
  people.pointer("prev", prev);
  for (int round = 0; round < n - 1; round++) {
    for (int step = 0; step < k - 1; step++) {
      prev = prev->next();  // these people count and stay
      people.pointer("prev", prev);
    }
    TracedNode* victim = prev->next();  // the k-th person leaves
    victim->mark("rejected");
    int seat = victim->value();
    removed.append(seat);
    prev->set_next(victim->next());
    if (victim == tail) {
      tail = prev;
      people.pointer("tail", tail);
    }
    people.free(victim);
  }
  people.drop("prev");
  tail->mark("done");
  return tail->value();
}

// The survivor's seat in a circle of n, counting seats from where the counting starts.
int josephus(TracedGrid& survivor, Tracer& t, int n, int k) {
  t.enter("josephus", {{"n", n}, {"k", k}});
  int position = 0;  // with n == 1 the only person survives
  if (n > 1) {
    // The first to leave is seat (k - 1) mod n. Counting then starts again k seats on,
    // in a circle of n - 1: the answer for n - 1, shifted by k.
    position = (josephus(survivor, t, n - 1, k) + k) % n;
  }
  survivor.set(0, n - 1, position);
  t.exit();
  return position;
}

void run(const Json& input, Tracer& t) {
  const int n = static_cast<int>(input["n"].as_int());
  const int k = static_cast<int>(input["k"].as_int());
  t.legend("rejected", "Leaving");
  t.legend("done", "Survivor");
  TracedNodes people = t.nodes("circle", "list");
  TracedList removed = t.list("removed");
  int seat = simulate(people, n, k, removed);
  t.set("simulation", seat);

  std::vector<std::string> columns;
  for (int m = 1; m <= n; m++) columns.push_back(std::to_string(m));
  TracedGrid survivor = t.table("J", {"J(n)"}, columns);
  int position = josephus(survivor, t, n, k);
  survivor.mark(0, n - 1, "done");
  t.set("recurrence", position);
}

ALGOVIZ_TOPIC("recursion/josephus-problem", run)

}  // namespace
