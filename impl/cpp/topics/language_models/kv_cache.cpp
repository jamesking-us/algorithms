// The key-value cache: a model writes one token at a time, and every new token attends to all the
// tokens before it through their keys and values. Without a cache each step computes the keys and
// values of the whole prefix again; with it, each step computes one new row and reuses the rest.
// A request that shares only the start of an earlier one keeps the rows up to the first difference.
//
// The "model" is one attention head with hand-set weights and a made-up vocabulary: the mechanism of
// the cache is real, the text it writes means nothing.
#include <algorithm>
#include <cstddef>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The columns of both tables; the colour of a row's token cell is the row's state.
constexpr int kToken = 0, kK1 = 1, kK2 = 2, kV1 = 3, kV2 = 4;
const std::vector<std::string> COLUMNS = {"token", "k1", "k2", "v1", "v2"};

using Vec = std::vector<int>;
using Matrix = std::vector<std::vector<int>>;

// A matrix times a vector.
Vec times(const Matrix& matrix, const Vec& vector) {
  Vec out;
  for (const Vec& row : matrix) {
    int total = 0;
    for (std::size_t c = 0; c < vector.size(); c++) total += row[c] * vector[c];
    out.push_back(total);
  }
  return out;
}

// One attention head. A position's input is the sum of the embeddings up to it: a stand-in for
// the layers below, in which every position has already taken in the tokens before it.
struct Model {
  std::vector<std::string> tokens;
  Matrix embedding;  // one vector per token
  Matrix query;
  Matrix key;
  Matrix value;
  Matrix unembedding;  // one vector per token

  // The input vector of a position: the one before it (empty at the start) plus this token's embedding.
  Vec state(const Vec& before, const std::string& token) const {
    const std::size_t index = static_cast<std::size_t>(std::find(tokens.begin(), tokens.end(), token) - tokens.begin());
    Vec e = embedding.at(index);
    for (std::size_t c = 0; c < before.size(); c++) e[c] += before[c];
    return e;
  }

  // Attend from the last position over every key, mix the values and pick the best-scoring token.
  std::string next_token(const Vec& state, const std::vector<Vec>& keys, const std::vector<Vec>& values) const {
    const Vec q = times(query, state);
    std::vector<int> scores;
    for (const Vec& k : keys) scores.push_back(q[0] * k[0] + q[1] * k[1]);
    int largest = scores[0];
    for (int score : scores) largest = std::max(largest, score);
    std::vector<double> weights;
    double total = 0.0;
    for (int score : scores) weights.push_back(fmath::exp(static_cast<double>(score - largest)));
    for (double w : weights) total += w;
    double mixed0 = 0.0;
    double mixed1 = 0.0;
    for (std::size_t j = 0; j < values.size(); j++) {
      mixed0 += weights[j] / total * values[j][0];
      mixed1 += weights[j] / total * values[j][1];
    }
    std::size_t best = 0;
    double best_score = 0.0;
    for (std::size_t i = 0; i < tokens.size(); i++) {
      const double score = unembedding[i][0] * mixed0 + unembedding[i][1] * mixed1;
      if (i == 0 || score > best_score) {
        best = i;
        best_score = score;
      }
    }
    return tokens[best];
  }
};

// Counts the key-value rows one way of generating computes: per step on the chart, and in all.
class Meter {
 public:
  Meter(std::string name, TracedPlot& chart, Tracer& t) : name_(std::move(name)), chart_(&chart), t_(&t) {}

  void step(int rows) {
    steps_++;
    total_ += rows;
    chart_->add(name_, steps_, rows);
    t_->set("rows computed " + name_, total_);
  }

  int total() const { return total_; }

 private:
  std::string name_;
  TracedPlot* chart_;
  Tracer* t_;
  int steps_ = 0;
  int total_ = 0;
};

// Show a freshly computed key and value.
void write(TracedGrid& table, int row, const Vec& key, const Vec& value) {
  table.set(row, kK1, key[0]);
  table.set(row, kK2, key[1]);
  table.set(row, kV1, value[0]);
  table.set(row, kV2, value[1]);
}

// Write `count` tokens after the prompt, running the model over the whole text again at every step.
// `table` may be null: then the run is only counted, not drawn.
std::vector<std::string> generate_uncached(const Model& model, const std::vector<std::string>& prompt, int count,
                                           TracedGrid* table, Meter& meter) {
  std::vector<std::string> text = prompt;
  int marked = 0;  // rows already coloured as computed: here every row is computed again at every step
  if (table != nullptr) {
    for (const std::string& token : text) {
      const int row = table->add_row(std::to_string(table->rows() + 1));
      table->set_text(row, kToken, token);
    }
  }
  for (int step = 0; step < count; step++) {
    Vec state;
    std::vector<Vec> keys;
    std::vector<Vec> values;
    for (int j = 0; j < static_cast<int>(text.size()); j++) {
      state = model.state(state, text[static_cast<std::size_t>(j)]);
      keys.push_back(times(model.key, state));
      values.push_back(times(model.value, state));
      if (table != nullptr) {
        write(*table, j, keys.back(), values.back());
        if (j >= marked) {
          table->mark(j, kToken, "frontier");
          marked = j + 1;
        }
      }
    }
    meter.step(static_cast<int>(text.size()));
    const std::string token = model.next_token(state, keys, values);
    text.push_back(token);
    if (table != nullptr) {
      const int row = table->add_row(std::to_string(table->rows() + 1));
      table->set_text(row, kToken, token);
    }
  }
  return text;
}

// The keys and values of the text so far, one row per token, kept between steps and between requests.
class KVCache {
 public:
  explicit KVCache(TracedGrid table) : table_(std::move(table)) {}

  int size() const { return static_cast<int>(text_.size()); }
  const Vec& last_state() const { return states_.back(); }
  const std::vector<Vec>& keys() const { return keys_; }
  const std::vector<Vec>& values() const { return values_; }

  // The rows computed in the latest step are from now on rows that are reused.
  void settle() {
    for (int row : fresh_) table_.mark(row, kToken, "done");
    fresh_.clear();
  }

  // Keep the rows of the longest prefix shared with the new prompt and throw the rest away: every
  // later row was computed from a token that is no longer there. Returns the number of rows kept.
  int keep_prefix(const std::vector<std::string>& prompt) {
    std::size_t kept = 0;
    while (kept < prompt.size() && kept < text_.size() && prompt[kept] == text_[kept]) kept++;
    settle();
    for (int row = static_cast<int>(kept); row < table_.rows(); row++) {
      const bool computed = row < filled_;
      // A row with nothing computed that the prompt overwrites needs no mark.
      if (computed || row >= static_cast<int>(prompt.size())) table_.mark(row, kToken, "rejected");
      if (computed) {
        for (int c : {kK1, kK2, kV1, kV2}) table_.clear(row, c);
      }
    }
    filled_ = std::min(filled_, static_cast<int>(kept));
    text_.resize(kept);
    states_.resize(kept);
    keys_.resize(kept);
    values_.resize(kept);
    return static_cast<int>(kept);
  }

  // Put a token in the table, in a new row or in a row that was thrown away. Its key and value are not computed yet.
  void show(int row, const std::string& token) {
    if (row == table_.rows()) {
      table_.add_row(std::to_string(row + 1));
    } else {
      table_.mark(row, kToken, "idle");
    }
    table_.set_text(row, kToken, token);
  }

  // Compute the key and value of one more token. Nothing already stored is touched.
  void append(const Model& model, const std::string& token) {
    const int row = size();
    const Vec state = model.state(row > 0 ? states_.back() : Vec{}, token);
    text_.push_back(token);
    states_.push_back(state);
    keys_.push_back(times(model.key, state));
    values_.push_back(times(model.value, state));
    write(table_, row, keys_.back(), values_.back());
    filled_ = row + 1;
    table_.mark(row, kToken, "frontier");
    fresh_.push_back(row);
  }

 private:
  TracedGrid table_;
  std::vector<std::string> text_;  // the tokens the rows belong to
  std::vector<Vec> states_;        // each position's input vector: what the layers below would cache
  std::vector<Vec> keys_;
  std::vector<Vec> values_;
  std::vector<int> fresh_;  // the rows computed in the latest step
  int filled_ = 0;          // how many rows of the table show a key and a value
};

// Write `count` tokens after the prompt, computing only the rows the cache does not hold.
std::vector<std::string> generate_cached(const Model& model, const std::vector<std::string>& prompt, int count,
                                         KVCache& cache, Meter& meter) {
  const int kept = cache.keep_prefix(prompt);
  std::vector<std::string> text = prompt;
  for (int row = kept; row < static_cast<int>(text.size()); row++) cache.show(row, text[static_cast<std::size_t>(row)]);
  for (int step = 0; step < count; step++) {
    cache.settle();
    int computed = 0;
    while (cache.size() < static_cast<int>(text.size())) {
      cache.append(model, text[static_cast<std::size_t>(cache.size())]);
      computed++;
    }
    meter.step(computed);
    const std::string token = model.next_token(cache.last_state(), cache.keys(), cache.values());
    text.push_back(token);
    cache.show(static_cast<int>(text.size()) - 1, token);
  }
  return text;
}

Matrix matrix_of(const Json& rows) {
  Matrix matrix;
  for (const Json& row : rows.as_array()) matrix.push_back(row.as_int_vector());
  return matrix;
}

std::vector<std::string> words_of(const std::string& text) {
  std::vector<std::string> words;
  std::istringstream in(text);
  for (std::string word; in >> word;) words.push_back(word);
  return words;
}

std::string joined(const std::vector<std::string>& words, std::size_t from) {
  std::string text;
  for (std::size_t i = from; i < words.size(); i++) {
    if (i > from) text += " ";
    text += words[i];
  }
  return text;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Computed in this step");
  t.legend("done", "Reused from the cache");
  t.legend("rejected", "Thrown away");
  Model model;
  for (const Json& token : input["model"]["vocabulary"].as_array()) model.tokens.push_back(token.as_string());
  model.embedding = matrix_of(input["model"]["embedding"]);
  model.query = matrix_of(input["model"]["query"]);
  model.key = matrix_of(input["model"]["key"]);
  model.value = matrix_of(input["model"]["value"]);
  model.unembedding = matrix_of(input["model"]["unembedding"]);
  TracedPlot chart = t.plot("work per step", {"without cache", "with cache"}, "step", "rows computed");
  std::vector<TracedGrid> recomputed;  // empty when the uncached run is not drawn
  if (input["show_uncached"].as_bool()) recomputed.push_back(t.table("recomputed", {}, COLUMNS));
  KVCache cache(t.table("cache", {}, COLUMNS));
  Meter plain("without cache", chart, t);
  Meter cached("with cache", chart, t);
  const Json& requests = input["requests"];
  for (int r = 0; r < static_cast<int>(requests.size()); r++) {
    const std::vector<std::string> prompt = words_of(requests[r]["prompt"].as_string());
    const int count = static_cast<int>(requests[r]["generate"].as_int());
    if (requests.size() > 1) t.set("request", r + 1);
    // Only the first request's uncached run is drawn; later ones are run just to count their work.
    const int plain_before = plain.total();
    const int cached_before = cached.total();
    TracedGrid* drawn = r == 0 && !recomputed.empty() ? &recomputed[0] : nullptr;
    const std::vector<std::string> expected = generate_uncached(model, prompt, count, drawn, plain);
    const std::vector<std::string> text = generate_cached(model, prompt, count, cache, cached);
    const std::string same = text == expected ? "the same text" : "a different text";
    t.note("Request " + std::to_string(r + 1) + ": \"" + joined(text, prompt.size()) + "\" after \"" + joined(prompt, 0) +
           "\". With the cache: " + same + ", " + std::to_string(cached.total() - cached_before) +
           " rows computed instead of " + std::to_string(plain.total() - plain_before));
  }
}

ALGOVIZ_TOPIC("language-models/kv-cache", run)

}  // namespace
