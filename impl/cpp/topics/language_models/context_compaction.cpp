// Context compaction: a conversation fills a context window one turn at a time. Nothing is done
// until the window overflows and the oldest turns fall out; or, past a threshold, the old turns are
// replaced by a short summary; or only the stale tool results are cleared (context editing).
//
// No language model runs here. The summary is a stand-in: `scripted_summary` keeps the turns the
// script flags as decisions, one short line each, and forgets the rest.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Turn {
  std::string kind;
  int tokens = 0;
  bool is_decision = false;
  std::string decision;
};

// Stand-in for a model writing a summary: one line of `line_tokens` tokens per decision kept.
int scripted_summary(const std::vector<int>& decisions, int line_tokens) {
  return line_tokens * static_cast<int>(decisions.size());
}

// What the model would be sent: one slot per turn, holding the tokens that turn still costs.
class Context {
 public:
  std::vector<Turn> turns;
  int window;             // the most tokens the model can be sent
  int threshold;          // compact when the context passes this
  std::vector<int> held;  // tokens each slot holds now
  int total = 0;
  int lost = 0;  // decisions no longer anywhere in the context

  Context(const Json& input, Tracer& t)
      : window(static_cast<int>(input["window"].as_int())),
        threshold(static_cast<int>(input["threshold"].as_int())),
        t_(t),
        keep_recent_(static_cast<int>(input["keep_recent"].as_int())),
        line_tokens_(static_cast<int>(input["summary_line_tokens"].as_int())),
        placeholder_(static_cast<int>(input["placeholder_tokens"].as_int())),
        slots_(t.array("context", std::vector<int>(input["turns"].size(), 0))) {
    for (const Json& item : input["turns"].as_array()) {
      Turn turn;
      turn.kind = item["kind"].as_string();
      turn.tokens = static_cast<int>(item["tokens"].as_int());
      turn.is_decision = item.contains("decision");
      if (turn.is_decision) turn.decision = item["decision"].as_string();
      turns.push_back(turn);
    }
    slots_.extent(0, static_cast<int>(turns.size()));
    held.assign(turns.size(), 0);
    remembers_.resize(turns.size());
  }

  // Turn i joins the context.
  void add(int i) {
    const Turn& turn = turns[static_cast<std::size_t>(i)];
    held[static_cast<std::size_t>(i)] = turn.tokens;
    total += turn.tokens;
    slots_.set(i, turn.tokens);
    if (turn.is_decision) {
      remembers_[static_cast<std::size_t>(i)] = {i};
      slots_.mark(i, "done");
    } else if (turn.kind == "tool") {
      slots_.mark(i, "visited");
    }
  }

  // Replace everything older than the last `keep_recent` turns by one summary block.
  bool summarise(int i) {
    int cut = i - keep_recent_;  // the last slot to fold into the summary
    if (cut <= folded_) return false;
    int before = total;
    std::vector<int> decisions;
    for (int j = oldest_; j <= cut; j++) {
      std::vector<int>& carried = remembers_[static_cast<std::size_t>(j)];
      decisions.insert(decisions.end(), carried.begin(), carried.end());
      carried.clear();
      if (held[static_cast<std::size_t>(j)] > 0) empty(j, 0);
    }
    int size = scripted_summary(decisions, line_tokens_);
    if (size > 0) {
      held[static_cast<std::size_t>(cut)] = size;
      total += size;
      remembers_[static_cast<std::size_t>(cut)] = decisions;
      slots_.set(cut, size);
      slots_.mark(cut, "target");
    }
    oldest_ = cut;
    folded_ = cut;
    t_.note("Over the threshold at " + std::to_string(before) + " tokens: everything up to turn " +
            std::to_string(cut) + " is replaced by a summary block of " + std::to_string(size) +
            " tokens. Context is now " + std::to_string(total));
    return true;
  }

  // Context editing: cut every tool result older than the last `keep_recent` turns down to a placeholder.
  bool clear_tool_results(int i) {
    int before = total;
    for (int j = oldest_; j <= i - keep_recent_; j++) {
      if (turns[static_cast<std::size_t>(j)].kind == "tool" && held[static_cast<std::size_t>(j)] > placeholder_) {
        empty(j, placeholder_);
        forget(j);
      }
    }
    if (total == before) return false;
    t_.note("Over the threshold at " + std::to_string(before) +
            " tokens: old tool results are cleared, the conversation stays. Context is now " +
            std::to_string(total));
    return true;
  }

  // The window is full: the oldest slots fall out until the rest fits.
  bool truncate(int i) {
    if (total <= window) return false;
    int before = total;
    while (total > window && oldest_ < i) {
      if (held[static_cast<std::size_t>(oldest_)] > 0) empty(oldest_, 0);
      forget(oldest_);
      oldest_++;
    }
    t_.note(std::to_string(before) + " tokens do not fit the window of " + std::to_string(window) +
            ": the oldest turns are dropped. Context is now " + std::to_string(total));
    return true;
  }

 private:
  // Cut slot j down to `keep` tokens.
  void empty(int j, int keep) {
    total -= held[static_cast<std::size_t>(j)] - keep;
    held[static_cast<std::size_t>(j)] = keep;
    slots_.set(j, keep);
    slots_.mark(j, "rejected");
  }

  // The decisions slot j carried are gone from the context.
  void forget(int j) {
    for (int d : remembers_[static_cast<std::size_t>(j)]) {
      lost++;
      t_.note("Lost with turn " + std::to_string(d) + ": \"" + turns[static_cast<std::size_t>(d)].decision + "\"");
    }
    remembers_[static_cast<std::size_t>(j)].clear();
  }

  Tracer& t_;
  int keep_recent_;  // the newest turns are never compacted
  int line_tokens_;
  int placeholder_;  // what a cleared tool result still costs
  TracedArray slots_;
  std::vector<std::vector<int>> remembers_;  // the decisions each slot still carries
  int oldest_ = 0;                           // every slot before this one is empty
  int folded_ = -1;                          // the last slot a summary has replaced
};

// Play the scripted conversation through the context window with the input's strategy.
void converse(const Json& input, Tracer& t) {
  const std::string& strategy = input["strategy"].as_string();
  Context context(input, t);
  std::vector<std::string> series = {"context", "window"};
  if (strategy != "none") series = {"context", "threshold", "window"};
  TracedPlot chart = t.plot("context size", series, "turn", "tokens");
  int decisions = 0;
  for (int i = 0; i < static_cast<int>(context.turns.size()); i++) {
    context.add(i);
    bool is_decision = context.turns[static_cast<std::size_t>(i)].is_decision;
    if (is_decision) decisions++;
    chart.add("context", i, context.total);
    if (strategy != "none") chart.add("threshold", i, context.threshold);
    chart.add("window", i, context.window);
    bool changed = false;
    if (strategy == "summarise" && context.total > context.threshold) {
      changed = context.summarise(i);
    } else if (strategy == "clear-tool-results" && context.total > context.threshold) {
      changed = context.clear_tool_results(i);
    }
    if (context.truncate(i)) changed = true;
    if (changed) chart.add("context", i + 0.5, context.total);
    t.set("context tokens", context.total);
    if (is_decision || changed) {
      t.set("decisions kept", std::to_string(decisions - context.lost) + " of " + std::to_string(decisions));
    }
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Tool result");
  t.legend("done", "Decision");
  t.legend("target", "Summary");
  t.legend("rejected", "Cleared or dropped");
  converse(input, t);
}

ALGOVIZ_TOPIC("language-models/context-compaction", run)

}  // namespace
