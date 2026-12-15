// A bigram language model: count which token follows which, turn the counts into probabilities, and write text one token at a time.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string END = "END";  // the token that closes every sentence of the corpus, and stops generation when it is chosen

using Tokens = std::vector<std::string>;

// The place of a token in a list, or -1.
int index_of(const Tokens& tokens, const std::string& token) {
  const auto found = std::find(tokens.begin(), tokens.end(), token);
  return found == tokens.end() ? -1 : static_cast<int>(found - tokens.begin());
}

// The tokens of a text. Here a token is a word: a stretch between spaces.
Tokens split_tokens(const std::string& text) {
  Tokens tokens;
  std::string token;
  for (char ch : text) {
    if (ch != ' ') {
      token += ch;
    } else if (!token.empty()) {
      tokens.push_back(token);
      token.clear();
    }
  }
  if (!token.empty()) tokens.push_back(token);
  return tokens;
}

// Add one to counts[a][b] for every token b that directly follows a token a. The sentence ends with END.
void count_bigrams(const Tokens& sentence, const Tokens& vocabulary, TracedGrid& counts) {
  Tokens tokens = sentence;
  tokens.push_back(END);
  for (std::size_t i = 0; i + 1 < tokens.size(); i++) {
    const int row = index_of(vocabulary, tokens[i]);
    const int col = index_of(vocabulary, tokens[i + 1]);
    counts.set(row, col, counts.value(row, col) + 1);
  }
}

// Divide every count by the total of its row: row a becomes the chance of each token coming after a.
void normalise(const TracedGrid& counts, TracedGrid& probabilities) {
  for (int row = 0; row < counts.rows(); row++) {
    int total = 0;
    for (int col = 0; col < counts.cols(); col++) total += counts.value(row, col);
    for (int col = 0; col < counts.cols(); col++) {
      if (counts.value(row, col) > 0) {
        probabilities.set_real(row, col, static_cast<double>(counts.value(row, col)) / static_cast<double>(total));
      }
    }
  }
}

// Greedy choice: the token with the largest probability in the row; the earliest of several equal.
int most_likely(TracedGrid& probabilities, int row) {
  int best = -1;
  double best_p = 0.0;
  for (int col = 0; col < probabilities.cols(); col++) {
    if (probabilities.real_value(row, col) == 0.0) continue;  // never seen after this token
    const double p = probabilities.get_real(row, col);
    if (p > best_p) {
      best = col;
      best_p = p;
    }
  }
  return best;
}

// Sampled choice: walk along the row adding up probabilities, and stop where the total passes `draw`.
int sample(TracedGrid& probabilities, int row, double draw) {
  int chosen = -1;
  double cumulative = 0.0;
  for (int col = 0; col < probabilities.cols(); col++) {
    if (probabilities.real_value(row, col) == 0.0) continue;
    cumulative += probabilities.get_real(row, col);
    chosen = col;
    if (draw < cumulative) break;
  }
  return chosen;
}

// Extend the prompt one token at a time until END is chosen or `max_tokens` tokens have been written.
//
// Each choice looks at one row of the table, the row of the last token: that token is the whole
// context window of a bigram model.
Tokens generate(const Tokens& prompt, const Tokens& vocabulary, TracedGrid& probabilities, TracedGrid& output,
                int max_tokens, bool greedy, Prng& prng, Tracer& t) {
  Tokens text = prompt;
  for (int i = 0; i < static_cast<int>(text.size()); i++) {
    output.set_text(0, i, text[i]);
    output.mark(0, i, "visited");
  }
  for (int made = 0; made < max_tokens; made++) {
    const int last = static_cast<int>(text.size()) - 1;
    const int row = index_of(vocabulary, text[last]);
    if (row < 0 || row >= probabilities.rows()) {
      output.mark(0, last, "rejected");
      t.note("The corpus never used " + text[last] + ": the model has no counts to go on and stops");
      return text;
    }
    output.mark(0, last, "active");
    int col;
    if (greedy) {
      col = most_likely(probabilities, row);
    } else {
      const double draw = prng.next_double();
      t.set("draw", draw);
      col = sample(probabilities, row, draw);
    }
    probabilities.mark(row, col, "path");
    output.mark(0, last, last < static_cast<int>(prompt.size()) ? "visited" : "idle");
    text.push_back(vocabulary[col]);
    output.set_text(0, last + 1, vocabulary[col]);
    t.set("tokens written", made + 1);
    if (vocabulary[col] == END) {
      output.mark(0, last + 1, "done");
      return text;
    }
  }
  t.note("The limit of " + std::to_string(max_tokens) + " output tokens is reached: the text is cut off without an end token");
  return text;
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Prompt");
  t.legend("active", "Context: the last token");
  t.legend("path", "Chosen");
  t.legend("done", "End token");
  t.legend("rejected", "Unknown token");
  std::vector<Tokens> sentences;
  for (const Json& sentence : input["corpus"].as_array()) sentences.push_back(split_tokens(sentence.as_string()));
  Tokens vocabulary;  // every token of the corpus in the order first met, then END
  for (const Tokens& sentence : sentences) {
    for (const std::string& token : sentence) {
      if (index_of(vocabulary, token) < 0) vocabulary.push_back(token);
    }
  }
  const Tokens words = vocabulary;
  vocabulary.push_back(END);
  const Tokens prompt = split_tokens(input["prompt"].as_string());
  const int max_tokens = static_cast<int>(input["max_tokens"].as_int());

  TracedGrid counts = t.table("counts", words, vocabulary);
  for (std::size_t s = 0; s < sentences.size(); s++) {
    std::string joined;
    for (std::size_t i = 0; i < sentences[s].size(); i++) joined += (i == 0 ? "" : " ") + sentences[s][i];
    t.note("Sentence " + std::to_string(s + 1) + ": " + joined);
    count_bigrams(sentences[s], vocabulary, counts);
  }
  TracedGrid probabilities = t.table("probabilities", words, vocabulary);
  normalise(counts, probabilities);

  std::vector<std::string> places;
  for (int i = 0; i < static_cast<int>(prompt.size()) + max_tokens; i++) places.push_back(std::to_string(i + 1));
  TracedGrid output = t.table("output", {"token"}, places);
  t.set("max output tokens", max_tokens);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  generate(prompt, vocabulary, probabilities, output, max_tokens, input["mode"].as_string() == "greedy", prng, t);
}

ALGOVIZ_TOPIC("language-models/n-gram-language-model", run)

}  // namespace
