// The agent loop: call the model, run the tools it asks for, append the results to the transcript, and
// repeat until the model answers without a tool call or the harness stops the loop (a turn limit, or the
// same call returning the same result several times in a row). The model here is a stand-in: a short
// table of rules that looks only at the results of the last turn. A token is a word.
#include <algorithm>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int ROLE = 0, TOKENS = 1, CONTEXT = 2;  // the columns of the transcript
constexpr int HITS = 0, READS = 1;                // the columns of the files table
constexpr int FIRED = 0;                          // the column of the rules table

using Words = std::vector<std::string>;

struct Rule {
  std::string after;         // "user", or the tool whose result came last
  std::string has;           // a word the last results must hold, or "" for any
  std::vector<Words> calls;  // the tool calls to ask for; none means: answer
  std::string answer;
};

struct Outcome {
  std::string reason;  // "answered", "max turns" or "doom loop"
  std::string answer;
  int turns;
  std::vector<std::pair<std::string, std::string>> messages;  // (role, content)
};

Words split(const std::string& text) {
  Words words;
  std::istringstream in(text);
  std::string word;
  while (in >> word) words.push_back(word);
  return words;
}

std::string join(const Words& words, const std::string& separator) {
  std::string out;
  for (std::size_t k = 0; k < words.size(); k++) {
    if (k > 0) out += separator;
    out += words[k];
  }
  return out;
}

// The calls of one turn as text: "read a.txt; read b.txt".
std::string show(const std::vector<Words>& calls) {
  Words parts;
  for (const Words& call : calls) parts.push_back(join(call, " "));
  return join(parts, "; ");
}

// The value of a word of one to six digits, or -1 if it is anything else.
int number(const std::string& word) {
  if (word.empty() || word.size() > 6) return -1;
  int value = 0;
  for (char ch : word) {
    if (ch < '0' || ch > '9') return -1;
    value = value * 10 + (ch - '0');
  }
  return value;
}

// Replace a placeholder: "$2" stands for the second word of the last results, "?" if there is none.
std::string fill(const std::string& word, const Words& seen) {
  if (word.size() == 2 && word[0] == '$' && word[1] >= '1' && word[1] <= '9') {
    const std::size_t k = static_cast<std::size_t>(word[1] - '1');
    return k < seen.size() ? seen[k] : "?";
  }
  return word;
}

// A rule as one line of text, for the rules table.
std::string describe(const Rule& rule) {
  std::string when = "after " + rule.after;
  if (!rule.has.empty()) when += " with " + rule.has;
  if (rule.calls.empty()) return when + ": answer " + rule.answer;
  return when + ": " + show(rule.calls);
}

// The stand-in for a language model: the number of the first rule that fits what came last, or -1.
// `after` is "user" or the tool whose result came last, and `seen` the words of the last results.
int scripted_model(const std::vector<Rule>& rules, const std::string& after, const Words& seen) {
  for (std::size_t k = 0; k < rules.size(); k++) {
    const Rule& rule = rules[k];
    if (rule.after == after && (rule.has.empty() || std::find(seen.begin(), seen.end(), rule.has) != seen.end())) {
      return static_cast<int>(k);
    }
  }
  return -1;
}

std::vector<std::string> file_labels(const Words& names, const Words& contents) {
  std::vector<std::string> labels;
  for (std::size_t f = 0; f < names.size(); f++) labels.push_back(names[f] + ": " + contents[f]);
  return labels;
}

// A few named files, and the tools that work on them.
class Environment {
 public:
  Environment(Tracer& t, const Words& names, const Words& contents)
      : names_(names), contents_(contents), table_(t.table("files", file_labels(names, contents), {"hits", "reads"})) {}

  // Execute one tool call and return its result as text.
  std::string run_tool(const Words& call) {
    const std::string& tool = call[0];
    const int files = static_cast<int>(names_.size());
    if (tool == "search" && call.size() == 2) {  // the names of the files that hold the word
      Words found;
      for (int f = 0; f < files; f++) {
        const Words words = split(contents_[f]);
        if (std::find(words.begin(), words.end(), call[1]) != words.end()) {
          table_.set(f, HITS, table_.value(f, HITS) + 1);
          found.push_back(names_[f]);
        }
      }
      return found.empty() ? "no match" : join(found, " ");
    }
    if (tool == "read" && call.size() == 2) {  // the whole of one file
      for (int f = 0; f < files; f++) {
        if (names_[f] == call[1]) {
          table_.set(f, READS, table_.value(f, READS) + 1);
          return contents_[f];
        }
      }
      return "no such file";
    }
    if (tool == "add" && call.size() == 3) {  // the sum of two numbers
      const int a = number(call[1]);
      const int b = number(call[2]);
      return a >= 0 && b >= 0 ? std::to_string(a + b) : "not a number";
    }
    return "no such tool";
  }

 private:
  Words names_;
  Words contents_;
  TracedGrid table_;
};

// Every message so far, in order. The whole of it is the context of the next model call.
class Transcript {
 public:
  explicit Transcript(Tracer& t) : t_(t), table_(t.table("transcript", {}, {"role", "tokens", "context"})) {}

  // Append a message and return its row.
  int add(const std::string& role, const std::string& content) {
    messages_.emplace_back(role, content);
    const int row = table_.add_row(std::to_string(messages_.size()) + ": " + content);
    table_.set_text(row, ROLE, role);
    table_.mark(row, ROLE, role == "user" ? "target" : role == "model" ? "active" : "visited");
    const int tokens = static_cast<int>(split(content).size());
    table_.set(row, TOKENS, tokens);
    context_ += tokens;
    table_.set(row, CONTEXT, context_);
    t_.set("context tokens", context_);
    return row;
  }

  void mark(int row, const char* state) { table_.mark(row, ROLE, state); }
  int context() const { return context_; }  // tokens in the transcript
  const std::vector<std::pair<std::string, std::string>>& messages() const { return messages_; }

 private:
  Tracer& t_;
  TracedGrid table_;
  std::vector<std::pair<std::string, std::string>> messages_;
  int context_ = 0;
};

// Run the loop on one task. The outcome says why it stopped, the answer ("" if there is none), the
// number of turns, and the transcript.
Outcome agent_loop(Tracer& t, const std::string& task, const Words& names, const Words& contents,
                   const std::vector<Rule>& rules, int max_turns, int repeat_limit) {
  Environment env(t, names, contents);
  std::vector<std::string> descriptions;
  for (const Rule& rule : rules) descriptions.push_back(describe(rule));
  TracedGrid rule_table = t.table("rules", descriptions, {"fired"});
  Transcript transcript(t);
  transcript.add("user", task);
  std::string after = "user";  // what the model is answering: the user, or the tool whose result came last
  Words seen = split(task);    // the words of the last results
  int turns = 0;
  int read = 0;          // tokens the model has read over all its calls
  std::string previous;  // the calls and results of the turn before
  int repeats = 0;
  while (true) {
    if (turns == max_turns) {
      t.note("The turn limit of " + std::to_string(max_turns) +
             " is reached: the harness stops the loop without an answer");
      return {"max turns", "", turns, transcript.messages()};
    }
    turns++;
    t.set("turn", turns);
    read += transcript.context();  // every call reads the whole transcript again
    t.set("tokens read", read);
    const int k = scripted_model(rules, after, seen);
    if (k >= 0) rule_table.set(k, FIRED, rule_table.value(k, FIRED) + 1);
    if (k < 0 || rules[k].calls.empty()) {  // no tool call: this is the answer, and the loop ends
      std::string answer = "I do not know";
      if (k >= 0) {
        Words words = split(rules[k].answer);
        for (std::string& word : words) word = fill(word, seen);
        answer = join(words, " ");
      }
      const int row = transcript.add("model", answer);
      transcript.mark(row, "done");
      return {"answered", answer, turns, transcript.messages()};
    }
    std::vector<Words> calls = rules[k].calls;
    for (Words& call : calls) {
      for (std::string& word : call) word = fill(word, seen);
    }
    transcript.add("model", show(calls));
    if (calls.size() > 1) {
      t.note("One turn asks for " + std::to_string(calls.size()) +
             " tool calls that do not depend on each other: the harness may run them at the same time");
    }
    Words results;
    int row = 0;
    for (const Words& call : calls) {
      const std::string result = env.run_tool(call);
      row = transcript.add("tool", result);
      results.push_back(result);
    }
    const std::string outcome = show(calls) + " => " + join(results, "; ");
    repeats = outcome == previous ? repeats + 1 : 1;
    previous = outcome;
    if (repeats == repeat_limit) {
      transcript.mark(row, "rejected");
      t.note("The same call has returned the same result " + std::to_string(repeats) +
             " times in a row: the repeat detector stops the loop");
      return {"doom loop", "", turns, transcript.messages()};
    }
    after = calls.back()[0];
    seen = split(join(results, " "));
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "User");
  t.legend("active", "Model");
  t.legend("visited", "Tool result");
  t.legend("done", "Final answer");
  t.legend("rejected", "Loop stopped");
  Words names;
  Words contents;
  for (const Json& file : input["files"].as_array()) {
    names.push_back(file[0].as_string());
    contents.push_back(file[1].as_string());
  }
  std::vector<Rule> rules;
  for (const Json& item : input["rules"].as_array()) {
    Rule rule{item["after"].as_string(), item["has"].as_string(), {}, item["answer"].as_string()};
    for (const Json& call : item["calls"].as_array()) {
      Words words;
      for (const Json& word : call.as_array()) words.push_back(word.as_string());
      rule.calls.push_back(words);
    }
    rules.push_back(rule);
  }
  agent_loop(t, input["task"].as_string(), names, contents, rules, static_cast<int>(input["max_turns"].as_int()),
             static_cast<int>(input["repeat_limit"].as_int()));
}

ALGOVIZ_TOPIC("agents/agent-loop", run)

}  // namespace
