// Speculative decoding: a small draft model guesses the next k tokens, the large target model checks
// all of them in one pass and keeps the longest run it agrees with, then adds one token of its own.
// The text is exactly what the target would have written alone, in fewer target passes when the
// draft guesses well.
//
// Both models are scripted stand-ins: each is a table from the last few tokens to the next one.
#include <algorithm>
#include <cstddef>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string END = "<end>";
constexpr int kTargetOrder = 4;  // the target looks at up to this many tokens back
constexpr int kDraftOrder = 1;   // the draft only at the last one

using Table = std::map<std::string, std::string>;

struct Outcome {
  std::vector<std::string> text;
  int target_passes = 0;
  int draft_passes = 0;
};

// The next token after `context`: the entry for its longest listed ending, at most `order` tokens long.
std::string scripted_model(const Table& table, int order, const std::vector<std::string>& context) {
  const int size = static_cast<int>(context.size());
  for (int length = std::min(order, size); length > 0; length--) {
    std::string key;
    for (int i = size - length; i < size; i++) {
      if (!key.empty()) key += " ";
      key += context[static_cast<std::size_t>(i)];
    }
    auto found = table.find(key);
    if (found != table.end()) return found->second;
  }
  return END;
}

// What the target writes by itself: one pass per token.
std::vector<std::string> plain_decoding(const Table& target, const std::vector<std::string>& prompt, int limit) {
  std::vector<std::string> text = prompt;
  while (static_cast<int>(text.size() - prompt.size()) < limit) {
    const std::string token = scripted_model(target, kTargetOrder, text);
    if (token == END) break;
    text.push_back(token);
  }
  return std::vector<std::string>(text.begin() + static_cast<std::ptrdiff_t>(prompt.size()), text.end());
}

// Write up to `limit` tokens after the prompt. Returns the tokens, the target passes and the draft passes.
Outcome speculative_decoding(const Table& target, const Table& draft, const std::vector<std::string>& prompt, int k,
                             int limit, int target_cost, int draft_cost, TracedGrid& rounds, TracedGrid& output,
                             TracedPlot& chart, Tracer& t) {
  std::vector<std::string> text = prompt;
  int written = 0;
  int target_passes = 0;
  int draft_passes = 0;
  int wasted = 0;
  bool finished = false;
  while (written < limit && !finished) {
    // The draft model writes k tokens, one cheap pass each.
    std::vector<std::string> guesses;
    std::vector<std::string> ahead = text;  // the text with the guesses so far
    const int row = rounds.add_row("draft " + std::to_string(target_passes + 1));
    while (static_cast<int>(guesses.size()) < k) {
      const std::string guess = scripted_model(draft, kDraftOrder, ahead);
      draft_passes++;
      if (guess == END) break;  // the draft has nothing to propose; whether the text ends here is for the target to say
      guesses.push_back(guess);
      ahead.push_back(guess);
      rounds.set_text(row, static_cast<int>(guesses.size()) - 1, guess);
    }
    t.set("draft passes", draft_passes);

    // One target pass gives the target's own choice after the text and after each guess.
    const int count = static_cast<int>(guesses.size());
    std::vector<std::string> choices;
    std::vector<std::string> context = text;
    for (int i = 0; i <= count; i++) {
      choices.push_back(scripted_model(target, kTargetOrder, context));
      if (i < count) context.push_back(guesses[static_cast<std::size_t>(i)]);
    }
    target_passes++;
    t.set("target passes", target_passes);
    const int check = rounds.add_row("target " + std::to_string(target_passes));
    int accepted = 0;
    while (accepted < count && guesses[static_cast<std::size_t>(accepted)] == choices[static_cast<std::size_t>(accepted)]) {
      rounds.set_text(check, accepted, choices[static_cast<std::size_t>(accepted)]);
      rounds.mark(row, accepted, "done");
      accepted++;
    }
    for (int i = accepted; i < count; i++) rounds.mark(row, i, "rejected");
    wasted += count - accepted;
    rounds.set_text(check, accepted, choices[static_cast<std::size_t>(accepted)]);
    rounds.mark(check, accepted, "target");

    // Keep the agreed guesses, then the target's own token: a correction, or one more token for free.
    for (int i = 0; i <= accepted; i++) {
      const std::string& token =
          i < accepted ? guesses[static_cast<std::size_t>(i)] : choices[static_cast<std::size_t>(accepted)];
      if (token == END || written == limit) {
        finished = true;
        break;
      }
      text.push_back(token);
      output.set_text(0, written, token);
      output.mark(0, written, i < accepted ? "done" : "target");
      written++;
    }
    t.set("tokens written", written);
    t.set("guesses thrown away", wasted);
    chart.add("plain decoding", written, written);
    chart.add("speculative", written, target_passes);
  }
  t.set("cost", target_passes * target_cost + draft_passes * draft_cost);
  Outcome outcome;
  outcome.text.assign(text.begin() + static_cast<std::ptrdiff_t>(prompt.size()), text.end());
  outcome.target_passes = target_passes;
  outcome.draft_passes = draft_passes;
  return outcome;
}

Table table_of(const Json& spec) {
  Table table;
  for (const auto& [key, value] : spec.as_object()) table[key] = value.as_string();
  return table;
}

std::vector<std::string> numbered(int count) {
  std::vector<std::string> labels;
  for (int i = 0; i < count; i++) labels.push_back(std::to_string(i + 1));
  return labels;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Guess the target agrees with");
  t.legend("rejected", "Guess thrown away");
  t.legend("target", "The target's own token");
  std::vector<std::string> prompt;
  std::istringstream words(input["prompt"].as_string());
  for (std::string word; words >> word;) prompt.push_back(word);
  const int k = static_cast<int>(input["k"].as_int());
  const int limit = static_cast<int>(input["max_tokens"].as_int());
  const int target_cost = static_cast<int>(input["costs"]["target"].as_int());
  const int draft_cost = static_cast<int>(input["costs"]["draft"].as_int());
  const Table target = table_of(input["target"]);
  const Table draft = table_of(input["draft"]);
  TracedGrid rounds = t.table("rounds", {}, numbered(k + 1));
  TracedGrid output = t.table("output", {"token"}, numbered(limit));
  TracedPlot chart = t.plot("target passes", {"plain decoding", "speculative"}, "tokens written", "target passes");
  t.set("k", k);
  const Outcome outcome =
      speculative_decoding(target, draft, prompt, k, limit, target_cost, draft_cost, rounds, output, chart, t);
  const std::vector<std::string> plain = plain_decoding(target, prompt, limit);
  // Plain decoding also needs the pass that says "stop here" when the text ends before the limit.
  const int plain_passes = static_cast<int>(plain.size()) + (static_cast<int>(plain.size()) < limit ? 1 : 0);
  t.set("cost of plain decoding", plain_passes * target_cost);
  const std::string same = outcome.text == plain ? "The same text as" : "A different text from";
  t.note(same + " plain decoding. Target passes: " + std::to_string(outcome.target_passes) + " instead of " +
         std::to_string(plain_passes) + ". Draft passes: " + std::to_string(outcome.draft_passes));
}

ALGOVIZ_TOPIC("language-models/speculative-decoding", run)

}  // namespace
