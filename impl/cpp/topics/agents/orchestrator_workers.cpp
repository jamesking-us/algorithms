// Orchestrator and workers: a lead agent splits a task into subtasks and hands each to a worker. A
// worker reads its material in a context of its own and sends back only a short summary, so the lead's
// context grows by the summaries and not by the reading. Beside them, one agent that does all the
// reading itself. Nothing here calls a model: the plan and every size, in tokens, come from the input.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int LEAD = 0;    // node 0 of the graph and row 0 of the table; worker w is node w and row w
constexpr int TOKENS = 0;  // the only column of the table

struct Subtask {
  int brief;                   // tokens in the lead's instructions to the worker
  std::vector<int> documents;  // tokens in each document the worker must read
  int summary;                 // tokens in what the worker sends back
};

// The context size of every agent, and whether it has outgrown the context window.
class Contexts {
 public:
  Contexts(TracedGrid& table, int window) : table_(table), window_(window), size_(table.rows(), 0) {}

  // Add tokens to one agent's context.
  void grow(int row, int tokens) {
    size_[row] += tokens;
    table_.set(row, TOKENS, size_[row]);
    if (size_[row] > window_ && size_[row] - tokens <= window_) {
      table_.mark(row, TOKENS, "rejected");  // it no longer fits in the window
    }
  }

  int size(int row) const { return size_[row]; }
  const std::vector<int>& sizes() const { return size_; }

 private:
  TracedGrid& table_;
  int window_;
  std::vector<int> size_;
};

// Run the lead and its workers, and the solo agent beside them. Subtask w - 1 goes to worker w. Every
// worker starts with `overhead` tokens of instructions. Return the final context sizes: the lead, each
// worker, then the solo agent.
std::vector<int> orchestrate(TracedGraph& g, TracedGrid& table, Tracer& t, int task, int window, int overhead,
                             const std::vector<Subtask>& subtasks, int answer) {
  const int m = static_cast<int>(subtasks.size());
  const int solo = m + 1;  // the row of the agent that works alone
  Contexts contexts(table, window);
  t.set("context window", window);
  g.mark_node(LEAD, "active");
  contexts.grow(LEAD, task);
  contexts.grow(solo, task);
  for (int w = 1; w <= m; w++) {
    const Subtask& subtask = subtasks[w - 1];
    contexts.grow(LEAD, subtask.brief);  // what the lead writes stays in its own context
    g.label_edge(LEAD, w, "brief " + std::to_string(subtask.brief));
    g.mark_node(w, "active");
    contexts.grow(w, overhead + subtask.brief);
    for (int document : subtask.documents) {
      contexts.grow(w, document);  // the reading lands in the worker's context only
      contexts.grow(solo, document);
    }
    contexts.grow(w, subtask.summary);
    g.label_edge(LEAD, w, "summary " + std::to_string(subtask.summary));
    contexts.grow(LEAD, subtask.summary);  // all the lead ever sees of the reading
    if (contexts.size(w) > window) {
      g.mark_node(w, "rejected");
      t.note(g.label(w) + " needs " + std::to_string(contexts.size(w)) + " tokens, more than the window of " +
             std::to_string(window) + ": this subtask is too big for one worker and should be split again");
    } else {
      g.mark_node(w, "done");
    }
  }
  contexts.grow(LEAD, answer);
  contexts.grow(solo, answer);
  g.mark_node(LEAD, contexts.size(LEAD) > window ? "rejected" : "done");
  return contexts.sizes();
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Working");
  t.legend("done", "Finished");
  t.legend("rejected", "Over the window");
  TracedGraph g = t.graph("team", input["graph"]);
  std::vector<std::string> rows;
  for (int v = 0; v < g.size(); v++) rows.push_back(g.label(v));
  rows.push_back("solo agent");
  TracedGrid table = t.table("context", rows, {"tokens"});
  std::vector<Subtask> subtasks;
  for (const Json& subtask : input["subtasks"].as_array()) {
    subtasks.push_back({static_cast<int>(subtask["brief"].as_int()), subtask["documents"].as_int_vector(),
                        static_cast<int>(subtask["summary"].as_int())});
  }
  const int window = static_cast<int>(input["window"].as_int());
  const std::vector<int> sizes =
      orchestrate(g, table, t, static_cast<int>(input["task"].as_int()), window,
                  static_cast<int>(input["overhead"].as_int()), subtasks, static_cast<int>(input["answer"].as_int()));
  const int lead = sizes[LEAD];
  const int solo = sizes.back();
  int total = 0;
  for (std::size_t k = 0; k + 1 < sizes.size(); k++) total += sizes[k];
  std::string verdict;
  if (lead > window) {
    verdict = "both are over the window of " + std::to_string(window);
  } else if (solo > window) {
    verdict = "only the lead fits the window of " + std::to_string(window);
  } else {
    verdict = "both fit the window of " + std::to_string(window);
  }
  t.note("The lead ends with " + std::to_string(lead) +
         " tokens in its context, and one agent doing all the reading itself with " + std::to_string(solo) + ": " + verdict);
  t.note("Isolation is not free: the lead and its workers held " + std::to_string(total) +
         " tokens between them, the solo agent " + std::to_string(solo));
}

ALGOVIZ_TOPIC("agents/orchestrator-workers", run)

}  // namespace
