// Prompt chaining: a fixed sequence of model calls, each working on the output of the one before, with a
// check written in ordinary code (a gate) after every step. A failed gate stops the chain, so the later
// steps are never paid for. The model calls here are stand-ins: simple rules on the words of the text.
#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int IN = 0, OUT = 1, GATE = 2;  // the columns of the calls table

using Words = std::vector<std::string>;

struct Step {
  std::string op;  // what the stand-in call does: "first", "upper", "append", "drop" or "swap"
  int n;
  std::string text;
  std::string to;
  std::string gate;  // the check after it: "max", "min", "has", "lacks" or "none"
  int gate_n;
  std::string gate_word;
};

struct Outcome {
  int stopped;  // the number of the step whose gate failed, 0 if none did
  std::string output;
  int tokens;
};

Words split(const std::string& text) {
  Words words;
  std::istringstream in(text);
  std::string word;
  while (in >> word) words.push_back(word);
  return words;
}

std::string join(const Words& words) {
  std::string out;
  for (std::size_t k = 0; k < words.size(); k++) {
    if (k > 0) out += " ";
    out += words[k];
  }
  return out;
}

bool contains(const Words& words, const std::string& word) {
  return std::find(words.begin(), words.end(), word) != words.end();
}

// The stand-in for one model call: apply the step's rule to the words of the text.
std::string scripted_step(const Step& step, const std::string& text) {
  Words words = split(text);
  if (step.op == "first") {  // keep the first n words, as a crude summary
    if (static_cast<int>(words.size()) > step.n) words.resize(static_cast<std::size_t>(step.n));
  } else if (step.op == "upper") {  // capitals, as a headline
    for (std::string& word : words) {
      for (char& ch : word) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
  } else if (step.op == "append") {  // add fixed words at the end
    for (const std::string& word : split(step.text)) words.push_back(word);
  } else if (step.op == "drop") {  // remove every copy of a word
    words.erase(std::remove(words.begin(), words.end(), step.text), words.end());
  } else if (step.op == "swap") {  // replace a word by another
    std::replace(words.begin(), words.end(), step.text, step.to);
  }
  return join(words);
}

// The check after a step: plain code, not a model.
bool gate_passes(const Step& step, const std::string& text) {
  const Words words = split(text);
  const int count = static_cast<int>(words.size());
  if (step.gate == "max") return count <= step.gate_n;
  if (step.gate == "min") return count >= step.gate_n;
  if (step.gate == "has") return contains(words, step.gate_word);
  if (step.gate == "lacks") return !contains(words, step.gate_word);
  return true;  // "none": no check
}

// A gate as a few words, to label the edge it guards.
std::string gate_text(const Step& step) {
  if (step.gate == "max") return "at most " + std::to_string(step.gate_n) + " words";
  if (step.gate == "min") return "at least " + std::to_string(step.gate_n) + " words";
  if (step.gate == "has") return "has " + step.gate_word;
  if (step.gate == "lacks") return "no " + step.gate_word;
  return "no check";
}

// Run the chain on the text in `data`. Node 0 of the graph is the input, node k the k-th step and the
// last node the output. The outcome gives the step whose gate failed, the text at the end, and the
// tokens used (words read plus words written, over the calls made).
Outcome prompt_chain(TracedGraph& g, TracedText& data, TracedGrid& calls, Tracer& t, const std::vector<Step>& steps) {
  const int n = static_cast<int>(steps.size());
  for (int k = 0; k < n; k++) g.label_edge(k + 1, k + 2, gate_text(steps[k]));
  g.mark_node(0, "done");
  int tokens = 0;
  for (int k = 0; k < n; k++) {
    const int node = k + 1;
    g.mark_edge(node - 1, node, "path");
    g.mark_node(node, "active");
    const std::string before = data.str();
    const std::string after = scripted_step(steps[k], before);
    data.splice(0, static_cast<int>(before.size()), after);
    const int row = calls.add_row(g.label(node));
    const int read = static_cast<int>(split(before).size());
    const int written = static_cast<int>(split(after).size());
    calls.set(row, IN, read);
    calls.set(row, OUT, written);
    tokens += read + written;
    t.set("tokens used", tokens);
    if (!gate_passes(steps[k], after)) {
      calls.set_text(row, GATE, "fail");
      calls.mark(row, GATE, "rejected");
      g.mark_node(node, "rejected");
      g.mark_edge(node, node + 1, "rejected");
      const int skipped = n - node;
      if (skipped == 0) {
        t.note("The gate after " + g.label(node) + " fails (" + gate_text(steps[k]) + "): nothing is delivered");
      } else {
        t.note("The gate after " + g.label(node) + " fails (" + gate_text(steps[k]) + "): the chain stops, and the " +
               std::to_string(skipped) + " later " + (skipped == 1 ? "step is" : "steps are") + " never called");
      }
      return {node, after, tokens};
    }
    calls.set_text(row, GATE, "ok");
    calls.mark(row, GATE, "done");
    g.mark_node(node, "done");
  }
  g.mark_edge(n, n + 1, "path");
  g.mark_node(n + 1, "done");
  return {0, data.str(), tokens};
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Running");
  t.legend("done", "Passed");
  t.legend("rejected", "Stopped at the gate");
  t.legend("path", "Handed on");
  TracedGraph g = t.graph("chain", input["graph"]);
  TracedText data = t.text("data", input["text"].as_string());
  TracedGrid calls = t.table("calls", {}, {"in", "out", "gate"});
  std::vector<Step> steps;
  for (const Json& step : input["steps"].as_array()) {
    steps.push_back({step["op"].as_string(), static_cast<int>(step["n"].as_int()), step["text"].as_string(),
                     step["to"].as_string(), step["gate"].as_string(), static_cast<int>(step["gate_n"].as_int()),
                     step["gate_word"].as_string()});
  }
  prompt_chain(g, data, calls, t, steps);
}

ALGOVIZ_TOPIC("agents/prompt-chaining", run)

}  // namespace
