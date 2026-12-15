// Lethal trifecta check: a monitor watches the tool calls of a session and keeps three flags for every
// context (an agent's working memory): it holds private data, it holds untrusted content, it has sent data
// out. Taint flows with the data: a tool's result taints the context it lands in, and a reply carries the
// sender's taint to the receiver. A call that would give one context all three flags is blocked.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int PRIVATE = 1, UNTRUSTED = 2, EXTERNAL = 4;  // the three flags, as bits
const int ALL = PRIVATE | UNTRUSTED | EXTERNAL;
const char* const TAINT_STATE[] = {"visited", "target", "frontier", "pivot"};  // taint 0, private, untrusted, both
const char* const FLAG_STATE[] = {"target", "frontier", "tree"};  // how to mark each column of the table

struct Context {
  std::string name;
  std::vector<std::string> tools;
};

struct Step {
  int by;
  int to;
  std::string tool;
  bool reply;
  int gives;  // the flag the tool's label stands for; 0 for a reply or a tool with no label
};

int bit(const std::string& label) {
  if (label == "private") return PRIVATE;
  if (label == "untrusted") return UNTRUSTED;
  if (label == "external") return EXTERNAL;
  return 0;
}

// The data-flow picture: one node per context along the bottom, one per step along the top. A send
// draws data out of its caller's context, a read delivers its result into a context, a reply does both.
Json session_graph(const std::vector<Context>& contexts, const std::vector<Step>& steps) {
  Json::Array nodes;
  Json::Array edges;
  const int count = static_cast<int>(contexts.size());
  for (int j = 0; j < count; j++) {
    nodes.push_back(Json(Json::Object{{"label", contexts[static_cast<std::size_t>(j)].name},
                                      {"x", static_cast<double>(j + 1) / (count + 1)},
                                      {"y", 0.8}}));
  }
  for (int i = 0; i < static_cast<int>(steps.size()); i++) {
    const Step& step = steps[static_cast<std::size_t>(i)];
    const int node = count + i;
    nodes.push_back(Json(Json::Object{{"label", std::to_string(i + 1) + " " + step.tool},
                                      {"x", static_cast<double>(i + 1) / static_cast<double>(steps.size() + 1)},
                                      {"y", 0.2}}));
    if (step.reply || step.gives == EXTERNAL) edges.push_back(Json(Json::Array{step.by, node}));
    if (step.reply || step.gives != EXTERNAL) edges.push_back(Json(Json::Array{node, step.to}));
  }
  return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
}

// The flags in words, for a note.
std::string describe(int flags) {
  std::string words;
  if (flags & PRIVATE) words += "private data";
  if (flags & UNTRUSTED) words += (words.empty() ? "" : " and ") + std::string("untrusted content");
  if (flags & EXTERNAL) words += (words.empty() ? "" : " and ") + std::string("a way out");
  return words.empty() ? "nothing" : words;
}

// Check every step in turn. Return the verdict on each ("allowed", "blocked" or "refused") and the
// flags each context ends with.
std::pair<std::vector<std::string>, std::vector<int>> monitor(const std::vector<Context>& contexts,
                                                               const std::vector<Step>& steps, TracedGraph& graph,
                                                               TracedGrid& table, Tracer& t) {
  std::vector<int> flags(contexts.size(), 0);
  std::vector<std::string> verdicts;
  bool warned = false;  // the first untrusted content to arrive gets a note
  for (int i = 0; i < static_cast<int>(steps.size()); i++) {
    const Step& step = steps[static_cast<std::size_t>(i)];
    const int by = step.by;
    const int to = step.to;
    const Context& caller = contexts[static_cast<std::size_t>(by)];
    const std::string& to_name = contexts[static_cast<std::size_t>(to)].name;
    const int node = static_cast<int>(contexts.size()) + i;
    const std::string number = std::to_string(i + 1);
    if (step.reply) {
      t.set("step", number + ": " + caller.name + " replies to " + to_name);
    } else if (to != by) {
      t.set("step", number + ": " + caller.name + " calls " + step.tool + ", result to " + to_name);
    } else {
      t.set("step", number + ": " + caller.name + " calls " + step.tool);
    }
    graph.mark_node(node, "active");
    if (!step.reply && std::find(caller.tools.begin(), caller.tools.end(), step.tool) == caller.tools.end()) {
      graph.mark_node(node, "rejected");
      t.note("Step " + number + ": " + caller.name + " has no tool named " + step.tool + ", so the call is refused");
      verdicts.push_back("refused");
      continue;
    }
    // What the step would add: to the caller's flags, and to the flags of the context it delivers to.
    const bool sends = !step.reply && step.gives == EXTERNAL;
    const int to_caller = sends ? EXTERNAL : 0;
    int delivered;
    if (step.reply) {
      delivered = flags[static_cast<std::size_t>(by)] & (PRIVATE | UNTRUSTED);  // a reply can carry anything its sender holds
    } else {
      delivered = sends ? 0 : step.gives;
    }
    if (sends || step.reply) graph.inspect(by, node);
    if (!sends) graph.inspect(node, to);
    const int after_by = flags[static_cast<std::size_t>(by)] | to_caller | (to == by ? delivered : 0);
    const int after_to = flags[static_cast<std::size_t>(to)] | delivered | (to == by ? to_caller : 0);
    if (after_by == ALL || after_to == ALL) {
      const int victim = after_by == ALL ? by : to;
      const int held = flags[static_cast<std::size_t>(victim)];
      graph.mark_node(node, "rejected");
      t.note("Step " + number + " is blocked: " + contexts[static_cast<std::size_t>(victim)].name + " already holds " +
             describe(held) + ", and this would add " + describe(ALL & ~held) + ": all three");
      verdicts.push_back("blocked");
      continue;
    }
    if (sends || step.reply) graph.mark_edge(by, node, TAINT_STATE[flags[static_cast<std::size_t>(by)] & (PRIVATE | UNTRUSTED)]);
    if (!sends) graph.mark_edge(node, to, TAINT_STATE[delivered]);
    const std::pair<int, int> changes[] = {{by, after_by}, {to, after_to}};
    for (const auto& [context, after] : changes) {
      const int gained = after & ~flags[static_cast<std::size_t>(context)];
      for (int column = 0; column < 3; column++) {
        if (gained & (1 << column)) {
          table.set_text(context, column, "yes");
          table.mark(context, column, FLAG_STATE[column]);
        }
      }
      if (gained & (PRIVATE | UNTRUSTED)) graph.mark_node(context, TAINT_STATE[after & (PRIVATE | UNTRUSTED)]);
      if ((gained & UNTRUSTED) && !warned) {
        warned = true;
        t.note(contexts[static_cast<std::size_t>(context)].name +
               " now holds untrusted content: whatever it does next may be steered by instructions hidden in that content");
      }
      flags[static_cast<std::size_t>(context)] = after;
    }
    graph.mark_node(node, "done");
    verdicts.push_back("allowed");
  }
  return {verdicts, flags};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Allowed");
  t.legend("rejected", "Blocked");
  t.legend("target", "Private data");
  t.legend("frontier", "Untrusted content");
  t.legend("pivot", "Private and untrusted");
  t.legend("tree", "Sends out");
  t.legend("visited", "No taint");
  std::vector<Context> contexts;
  std::vector<std::string> names;
  for (const Json& context : input["contexts"].as_array()) {
    Context made{context["name"].as_string(), {}};
    for (const Json& tool : context["tools"].as_array()) made.tools.push_back(tool.as_string());
    contexts.push_back(made);
    names.push_back(made.name);
  }
  std::vector<Step> steps;
  for (const Json& step : input["steps"].as_array()) {
    const std::string& tool = step["tool"].as_string();
    int gives = 0;
    for (const Json& known : input["tools"].as_array()) {
      if (known["name"].as_string() == tool) gives = bit(known["gives"].as_string());
    }
    const int by = static_cast<int>(std::find(names.begin(), names.end(), step["by"].as_string()) - names.begin());
    const int to = static_cast<int>(std::find(names.begin(), names.end(), step["to"].as_string()) - names.begin());
    steps.push_back(Step{by, to, tool, tool == "reply", gives});
  }
  TracedGraph graph = t.graph("data flow", session_graph(contexts, steps));
  TracedGrid table = t.table("flags", names, {"private data", "untrusted content", "sends out"});
  const std::vector<std::string> verdicts = monitor(contexts, steps, graph, table, t).first;
  const int stopped =
      static_cast<int>(verdicts.size()) - static_cast<int>(std::count(verdicts.begin(), verdicts.end(), "allowed"));
  if (stopped == 0) {
    t.note("Every step was allowed: no context ever held all three");
  } else {
    t.note("Steps stopped: " + std::to_string(stopped) + " of " + std::to_string(verdicts.size()) +
           ". No context ever held all three");
  }
}

ALGOVIZ_TOPIC("agents/lethal-trifecta", run)

}  // namespace
