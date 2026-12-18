// Dataflow analysis (reaching definitions): for every block of a control-flow graph, work out which
// assignments made earlier may still be in force when control arrives there, by passing sets along the
// edges until nothing changes.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Whether definition d is in a set. A set of definitions is one integer with bit d set when d is in it.
bool has(int set, int d) { return (set >> d & 1) != 0; }

// Blocks of straight-line code joined by jumps, and the definitions (assignments) inside them.
//
// gen[b] holds the definitions block b makes that are still in force at its end;
// kill[b] holds every other definition of a variable that b assigns.
class ReachingDefinitions {
 public:
  ReachingDefinitions(TracedGraph& graph, const Json& definitions, Tracer& t)
      : graph_(graph),
        t_(t),
        count_(static_cast<int>(definitions.size())),
        gen_(graph.size(), 0),
        kill_(graph.size(), 0),
        predecessors_(graph.size()),
        into_(graph.size(), 0),
        out_(graph.size(), 0),
        table_(make_table(graph, definitions, t)) {
    const int blocks = graph.size();
    std::vector<int> home;  // the block each definition is in
    for (int d = 0; d < count_; d++) {
      name_.push_back("d" + std::to_string(d + 1));
      variable_.push_back(definitions[d]["variable"].as_string());
      home.push_back(static_cast<int>(definitions[d]["block"].as_int()));
    }
    for (int d = 0; d < count_; d++) {
      const int block = home[d];
      for (int other = 0; other < count_; other++) {
        if (other != d && variable_[other] == variable_[d]) {
          if (home[other] != block) {
            kill_[block] |= 1 << other;
          } else if (other < d) {
            gen_[block] &= ~(1 << other);  // overwritten later in the same block
          }
        }
      }
      gen_[block] |= 1 << d;
    }
    for (const Edge& edge : graph.edges()) {
      predecessors_[edge.v].push_back(edge.u);
    }
    for (int block = 0; block < blocks; block++) {
      for (int d = 0; d < count_; d++) {
        if (has(gen_[block], d)) {
          table_.set_text(2 * block + 1, d, "gen");
        } else if (has(kill_[block], d)) {
          table_.set_text(2 * block + 1, d, "kill");
          table_.mark(2 * block + 1, d, "rejected");
        }
      }
    }
  }

  // Process blocks from a worklist until no set changes. Returns how many times a block was processed.
  //
  // IN[b] is the union of OUT over b's predecessors, and OUT[b] = gen[b] | (IN[b] & ~kill[b]). When OUT[b]
  // grows, every successor of b has to be looked at again.
  int analyse() {
    TracedQueue worklist = t_.queue("worklist", "cfg");
    std::vector<bool> queued(graph_.size(), true);
    std::vector<bool> seen(graph_.size(), false);
    for (int block = 0; block < graph_.size(); block++) {
      worklist.push(block);
    }
    int processed = 0;
    while (!worklist.empty()) {
      const int block = worklist.pop();
      queued[block] = false;
      processed++;
      t_.set("blocks processed", processed);
      if (seen[block]) {
        t_.note(graph_.label(block) +
                " again: the OUT set of a block that leads here has grown since it was last processed");
      }
      seen[block] = true;
      graph_.mark_node(block, "active");

      int arriving = 0;
      for (int predecessor : predecessors_[block]) {
        graph_.inspect(predecessor, block);
        arriving |= out_[predecessor];
      }
      show(2 * block, into_[block], arriving);
      into_[block] = arriving;

      const int leaving = gen_[block] | (arriving & ~kill_[block]);
      if (leaving != out_[block]) {
        show(2 * block + 1, out_[block], leaving);
        out_[block] = leaving;
        for (int successor : graph_.neighbors(block)) {
          if (!queued[successor]) {
            queued[successor] = true;
            worklist.push(successor);
          }
        }
      }
      graph_.mark_node(block, "visited");
    }
    return processed;
  }

  // Which definitions of each variable may reach the start of a block, in words.
  std::string describe(int block) const {
    std::string parts;
    std::vector<bool> listed(count_, false);
    for (int d = 0; d < count_; d++) {
      if (listed[d]) {
        continue;
      }
      std::string names;
      for (int other = d; other < count_; other++) {
        if (variable_[other] == variable_[d]) {
          listed[other] = true;
          if (has(into_[block], other)) {
            names += (names.empty() ? "" : " or ") + name_[other];
          }
        }
      }
      parts += parts.empty() ? "" : "; ";
      parts += names.empty() ? "no definition of " + variable_[d] : variable_[d] + " from " + names;
    }
    return "At the start of " + graph_.label(block) + ": " + parts;
  }

 private:
  // One row for the IN set and one for the OUT set of every block; one column for every definition.
  static TracedGrid make_table(const TracedGraph& graph, const Json& definitions, Tracer& t) {
    std::vector<std::string> rows;
    for (int block = 0; block < graph.size(); block++) {
      rows.push_back("IN " + graph.label(block));
      rows.push_back("OUT " + graph.label(block));
    }
    std::vector<std::string> columns;
    for (int d = 0; d < static_cast<int>(definitions.size()); d++) {
      columns.push_back("d" + std::to_string(d + 1) + ": " + definitions[d]["text"].as_string());
    }
    return t.table("sets", rows, columns);
  }

  // Mark the definitions that have just joined a set.
  void show(int row, int before, int after) {
    for (int d = 0; d < count_; d++) {
      if (has(after, d) && !has(before, d)) {
        table_.mark(row, d, "done");
      }
    }
  }

  TracedGraph& graph_;
  Tracer& t_;
  int count_;
  std::vector<std::string> name_;
  std::vector<std::string> variable_;
  std::vector<int> gen_;
  std::vector<int> kill_;
  std::vector<std::vector<int>> predecessors_;
  std::vector<int> into_;  // IN: the definitions that may reach the start of each block
  std::vector<int> out_;   // OUT: those that may reach its end
  TracedGrid table_;
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "In the set");
  t.legend("rejected", "Killed by this block");
  TracedGraph graph = t.graph("cfg", input["cfg"]);
  ReachingDefinitions analysis(graph, input["definitions"], t);
  analysis.analyse();
  t.note(analysis.describe(graph.size() - 1));
}

ALGOVIZ_TOPIC("developer-tools/dataflow-analysis", run)

}  // namespace
