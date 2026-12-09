// Floyd's cycle finding: a tortoise and a hare on a linked list that may loop back on itself.
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the first node of the cycle and the cycle's length, or {nullptr, 0} if the list ends.
std::pair<TracedNode*, int> find_cycle(TracedNodes& nodes, Tracer& t, TracedNode* head) {
  // Phase 1: the hare takes two steps for every one the tortoise takes.
  TracedNode* tortoise = head;
  TracedNode* hare = head;
  nodes.pointer("tortoise", tortoise);
  nodes.pointer("hare", hare);
  int steps = 0;
  bool met = false;
  while (hare != nullptr && hare->next() != nullptr) {
    tortoise = tortoise->next();
    hare = hare->next()->next();
    steps++;
    t.set("steps", steps);
    nodes.pointer("tortoise", tortoise);
    nodes.pointer("hare", hare);
    if (tortoise == hare) {
      met = true;
      break;
    }
  }
  if (!met) {
    t.note("The hare reached the end of the list: there is no cycle");
    return {nullptr, 0};
  }
  hare->mark("pivot");
  t.note("They meet inside the cycle");

  // Phase 2: from the head and from the meeting point, at the same speed, they meet at the start.
  tortoise = head;
  nodes.pointer("tortoise", tortoise);
  while (tortoise != hare) {
    tortoise = tortoise->next();
    hare = hare->next();
    nodes.pointer("tortoise", tortoise);
    nodes.pointer("hare", hare);
  }
  TracedNode* start = tortoise;
  start->mark("target");
  nodes.drop("tortoise");

  // Phase 3: walk once round the cycle to measure it.
  int length = 1;
  t.set("length", length);
  hare = start->next();
  nodes.pointer("hare", hare);
  while (hare != start) {
    hare->mark("path");
    length++;
    t.set("length", length);
    hare = hare->next();
    nodes.pointer("hare", hare);
  }
  nodes.drop("hare");
  return {start, length};
}

// Link the values into a list; the last node links back to node cycle_start, if it is not -1.
TracedNode* build(TracedNodes& nodes, const std::vector<int>& values, int cycle_start) {
  std::vector<TracedNode*> created;
  for (int value : values) {
    created.push_back(nodes.create(value));
  }
  for (std::size_t i = 0; i + 1 < created.size(); i++) {
    created[i]->set_next(created[i + 1]);
  }
  if (created.empty()) return nullptr;
  nodes.pointer("head", created[0]);
  if (cycle_start >= 0) {
    created.back()->set_next(created[static_cast<std::size_t>(cycle_start)]);
  }
  return created[0];
}

void run(const Json& input, Tracer& t) {
  TracedNodes nodes = t.nodes("list", "list");
  TracedNode* head = build(nodes, input["values"].as_int_vector(), static_cast<int>(input["cycle_start"].as_int()));
  find_cycle(nodes, t, head);
}

ALGOVIZ_TOPIC("searching/floyd-cycle-finding", run)

}  // namespace
