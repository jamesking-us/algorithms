// Constrained decoding: before every choice, a state machine for the wanted format masks the tokens that would break it, so the output always parses.
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string END = "<end>";  // the token that stops decoding

using Tokens = std::vector<std::string>;

// Does the token belong to the kind an arrow asks for? A kind is "string", "number" or one exact token.
bool fits(const std::string& kind, const std::string& token) {
  if (kind == "string") return token[0] == '"';
  if (kind == "number") return token[0] == '-' || ('0' <= token[0] && token[0] <= '9');
  return token == kind;
}

// A finite automaton for one output format. Each arrow accepts one kind of token; state 0 is the start.
class Machine {
 public:
  Machine(TracedGraph graph, const Tokens& kinds, int accept)
      : graph(std::move(graph)), accept(accept), arrows_(static_cast<std::size_t>(this->graph.size())) {
    const std::vector<Edge>& edges = this->graph.edges();
    for (std::size_t e = 0; e < edges.size(); e++) {
      arrows_[edges[e].u].emplace_back(edges[e].v, kinds[e]);
      this->graph.label_edge(edges[e].u, edges[e].v, kinds[e]);
    }
  }

  // The state reached by reading `token` in `state`, or -1 if no arrow accepts it.
  int step(int state, const std::string& token) const {
    for (const auto& [target, kind] : arrows_[state]) {
      if (fits(kind, token)) return target;
    }
    return -1;
  }

  TracedGraph graph;
  int accept;

 private:
  std::vector<std::vector<std::pair<int, std::string>>> arrows_;  // (target, kind) by state
};

// The allowed token with the highest score in this step's row; the earliest of several equal. -1 if none.
int highest(const TracedGrid& scores, int step, const std::vector<bool>& allowed) {
  int best = -1;
  for (int c = 0; c < scores.cols(); c++) {
    if (allowed[c] && (best < 0 || scores.real_value(step, c) > scores.real_value(step, best))) best = c;
  }
  return best;
}

// Take the top-scoring token at every step, whatever it is, until END or the last step.
Tokens decode_freely(TracedGrid& scores, const Tokens& tokens, TracedSymbolStack& output) {
  Tokens chosen;
  const std::vector<bool> everything(tokens.size(), true);
  for (int step = 0; step < scores.rows(); step++) {
    const int best = highest(scores, step, everything);
    scores.mark(step, best, "pivot");
    output.push(tokens[best]);
    if (tokens[best] == END) break;
    chosen.push_back(tokens[best]);
  }
  return chosen;
}

// Run the machine over finished text: it parses if every token has an arrow and the walk ends in the accepting state.
bool parses(Machine& machine, const Tokens& text, Tracer& t) {
  TracedGraph& graph = machine.graph;
  const int length = static_cast<int>(text.size());
  int state = 0;
  for (int i = 0; i <= length; i++) {
    const std::string& token = i < length ? text[i] : END;
    const int target = machine.step(state, token);
    if (target < 0) {
      graph.mark_node(state, "rejected");
      if (i < length) {
        t.note("Token " + std::to_string(i + 1) + " is " + token + ", which no arrow out of state " + graph.label(state) +
               " accepts: the text does not parse");
      } else {
        t.note("The text stops in state " + graph.label(state) + ", before the format is complete: it does not parse");
      }
      return false;
    }
    graph.mark_node(state, "visited");
    state = target;
  }
  if (state != machine.accept) {
    graph.mark_node(state, "rejected");
    t.note("The text stops in state " + graph.label(state) + ", before the format is complete: it does not parse");
    return false;
  }
  graph.mark_node(state, "done");
  return true;
}

// At every step mask the tokens the machine has no arrow for, then take the top-scoring token that is left.
//
// Returns the text, or nothing if the steps ran out before the accepting state was reached.
std::optional<Tokens> decode_constrained(TracedGrid& scores, const Tokens& tokens, Machine& machine,
                                         TracedSymbolStack& output, Tracer& t) {
  TracedGraph& graph = machine.graph;
  const int count = static_cast<int>(tokens.size());
  Tokens chosen;
  int state = 0;
  graph.mark_node(state, "active");
  for (int step = 0; step < scores.rows(); step++) {
    std::vector<bool> allowed;
    for (const std::string& token : tokens) allowed.push_back(machine.step(state, token) >= 0);
    for (int c = 0; c < count; c++) {
      if (!allowed[c]) scores.mark(step, c, "rejected");
    }
    const int best = highest(scores, step, allowed);
    if (best < 0) {
      t.note("No token in the vocabulary fits state " + graph.label(state) + ": decoding is stuck");
      return std::nullopt;
    }
    scores.mark(step, best, "path");
    output.push(tokens[best]);
    const int target = machine.step(state, tokens[best]);
    graph.mark_edge(state, target, "path");
    if (target != state) graph.mark_node(state, "visited");
    if (tokens[best] != END) chosen.push_back(tokens[best]);
    state = target;
    if (state == machine.accept) {
      graph.mark_node(state, "done");
      return chosen;
    }
    graph.mark_node(state, "active");
  }
  t.note("The steps ran out in state " + graph.label(state) + ": a mask cannot finish a text that is cut short");
  return std::nullopt;
}

// The tokens written one after another, as the text they make.
std::string joined(const Tokens& tokens) {
  std::string text;
  for (const std::string& token : tokens) text += token;
  return text;
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Unconstrained choice");
  t.legend("rejected", "Not allowed here");
  t.legend("path", "Constrained choice");
  t.legend("active", "Current state");
  t.legend("visited", "State passed");
  t.legend("done", "Accepted");
  TracedGrid scores = t.grid("scores", input["scores"]);
  Tokens tokens;
  for (const Json& label : input["scores"]["col_labels"].as_array()) tokens.push_back(label.as_string());
  Tokens kinds;
  for (const Json& kind : input["kinds"].as_array()) kinds.push_back(kind.as_string());
  Machine machine(t.graph("machine", input["machine"]), kinds, static_cast<int>(input["accept"].as_int()));

  TracedSymbolStack free_output = t.symbol_stack("unconstrained output");
  const Tokens text = decode_freely(scores, tokens, free_output);
  if (parses(machine, text, t)) {
    t.note("The unconstrained text " + joined(text) + " happens to parse: nothing guaranteed it");
  }

  TracedSymbolStack masked_output = t.symbol_stack("constrained output");
  const std::optional<Tokens> masked = decode_constrained(scores, tokens, machine, masked_output, t);
  if (masked) {
    t.note("The constrained text " + joined(*masked) + " parses: every token followed an arrow of the machine");
  }
}

ALGOVIZ_TOPIC("language-models/constrained-decoding", run)

}  // namespace
