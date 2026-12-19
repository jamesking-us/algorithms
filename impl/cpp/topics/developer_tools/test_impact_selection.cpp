// Test impact selection: after a change, run only the tests that the change can affect. The build
// knows which file imports which. From the changed file, follow those edges to everything that imports it,
// directly or through other files; the tests reached that way are selected and the rest are skipped. The
// answer is only as good as the graph: an import made while the program runs is on no list, and a test
// that depends on it is skipped although the change can break it.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Import = std::pair<int, int>;  // (u, v): file v imports file u

std::size_t at(int i) { return static_cast<std::size_t>(i); }

// For each file, the files that import it.
std::vector<std::vector<int>> users_of(int files, const std::vector<Import>& edges) {
  std::vector<std::vector<int>> users(at(files));
  for (const Import& edge : edges) users[at(edge.first)].push_back(edge.second);
  return users;
}

// Every file a change to `changed` can affect: the file itself and whatever imports it, through any
// number of files.
std::vector<bool> reached_from(int changed, const std::vector<std::vector<int>>& users) {
  std::vector<bool> reached(users.size(), false);
  reached[at(changed)] = true;
  std::vector<int> waiting = {changed};
  while (!waiting.empty()) {
    const int u = waiting.back();
    waiting.pop_back();
    for (const int v : users[at(u)]) {
      if (!reached[at(v)]) {
        reached[at(v)] = true;
        waiting.push_back(v);
      }
    }
  }
  return reached;
}

// The same walk over the edges the build has recorded, breadth first and shown: return which files the
// change can affect as far as the build knows.
std::vector<bool> select(TracedGraph& g, const std::vector<std::vector<int>>& users, int changed,
                         const std::vector<bool>& is_test, TracedQueue& worklist) {
  std::vector<bool> reached(at(g.size()), false);
  reached[at(changed)] = true;
  g.mark_node(changed, "pivot");
  worklist.push(changed);
  while (!worklist.empty()) {
    const int u = worklist.pop();
    for (const int v : users[at(u)]) {
      g.inspect(u, v);
      if (reached[at(v)]) continue;
      reached[at(v)] = true;
      g.mark_edge(u, v, "visited");
      g.mark_node(v, is_test[at(v)] ? "path" : "visited");
      worklist.push(v);
    }
  }
  return reached;
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Changed");
  t.legend("visited", "Can be affected");
  t.legend("path", "Test selected");
  t.legend("done", "Test skipped");
  t.legend("rejected", "Imported at run time: not in the build's graph");
  t.legend("target", "Skipped, but the change reaches it");
  TracedGraph g = t.graph("files", input["graph"]);
  const int files = g.size();
  const int changed = static_cast<int>(input["changed"].as_int());
  const std::vector<int> tests = input["tests"].as_int_vector();
  const std::vector<int> seconds = input["seconds"].as_int_vector();
  std::vector<bool> is_test(at(files), false);
  for (std::size_t k = 0; k < tests.size(); k++) {
    is_test[at(tests[k])] = true;
    g.set_value(tests[k], seconds[k]);
  }
  std::vector<Import> unrecorded;
  for (const Json& edge : input["unrecorded"].as_array()) {
    unrecorded.push_back({static_cast<int>(edge[0].as_int()), static_cast<int>(edge[1].as_int())});
  }
  for (const Import& edge : unrecorded) {
    g.mark_edge(edge.first, edge.second, "rejected");
    g.label_edge(edge.first, edge.second, "at run time");
  }
  std::vector<Import> every_edge;
  std::vector<Import> recorded;
  for (const Edge& edge : g.edges()) {
    const Import found = {edge.u, edge.v};
    every_edge.push_back(found);
    if (std::find(unrecorded.begin(), unrecorded.end(), found) == unrecorded.end()) recorded.push_back(found);
  }

  TracedQueue worklist = t.queue("worklist", "files");
  const std::vector<bool> reached = select(g, users_of(files, recorded), changed, is_test, worklist);
  int selected = 0;
  int cost = 0;
  int total = 0;
  for (std::size_t k = 0; k < tests.size(); k++) {
    total += seconds[k];
    if (reached[at(tests[k])]) {
      selected++;
      cost += seconds[k];
    } else {
      g.mark_node(tests[k], "done");
    }
  }
  const std::string count = std::to_string(tests.size());
  t.set("tests selected", std::to_string(selected) + " of " + count);
  t.set("seconds to run", std::to_string(cost) + " of " + std::to_string(total));

  const std::vector<bool> really = reached_from(changed, users_of(files, every_edge));  // what it can affect in fact
  std::vector<int> missed;
  for (const int test : tests) {
    if (really[at(test)] && !reached[at(test)]) missed.push_back(test);
  }
  const std::string name = g.label(changed);
  if (!missed.empty()) {
    for (const Import& edge : unrecorded) {
      if (really[at(edge.first)]) g.mark_edge(edge.first, edge.second, "target");
    }
    std::string names;
    for (const int test : missed) {
      g.mark_node(test, "target");
      names += (names.empty() ? "" : ", ") + g.label(test);
    }
    t.note("The graph selects " + std::to_string(selected) + " of " + count + " tests, " + std::to_string(cost) +
           " of " + std::to_string(total) + " seconds. But " + name + " also reaches " + names +
           ", through an import made at run time that the graph does not have. That was skipped, and if the change " +
           "breaks it nobody is told");
  } else if (selected == 0) {
    t.note("No test reaches " + name + ", so nothing is selected. That is a hole in the tests, not a sign that the " +
           "change is safe");
  } else if (selected == static_cast<int>(tests.size())) {
    t.note("Every test imports " + name + ", directly or through other files: all " + count +
           " are selected and nothing is saved");
  } else {
    t.note(std::to_string(selected) + " of " + count + " tests can be affected by the change to " + name +
           ". Running only those takes " + std::to_string(cost) + " of " + std::to_string(total) + " seconds");
  }
}

ALGOVIZ_TOPIC("developer-tools/test-impact-selection", run)

}  // namespace
