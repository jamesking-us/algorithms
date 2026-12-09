// Naive Bayes: classify by counting how often each feature value occurs with each class, then multiplying.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Where the counts live. Row 0 of the table counts the examples of each class;
// feature f's value v has the row `first_row[f] + v`, counting the examples of each class that had it.
struct Layout {
  std::vector<int> first_row;
  std::vector<int> choices;  // how many different values each feature can take
  int smoothing;             // added to every count, so that nothing unseen is impossible
};

// Training is only counting: add one example to the table.
void learn(TracedGrid& counts, const Layout& layout, const std::vector<int>& example, int label) {
  counts.set(0, label, counts.value(0, label) + 1);
  for (std::size_t f = 0; f < example.size(); f++) {
    const int row = layout.first_row[f] + example[f];
    counts.set(row, label, counts.value(row, label) + 1);
  }
}

// log P(class) plus log P(value | class) for each of the query's values. Nothing if one of them is zero.
//
// Adding logarithms is multiplying probabilities, without the product shrinking until it underflows.
std::optional<double> log_score(TracedGrid& counts, Tracer& t, const Layout& layout, const std::vector<int>& query, int c,
                                const std::string& name) {
  int examples = 0;
  for (int k = 0; k < counts.cols(); k++) examples += counts.value(0, k);
  const int in_class = counts.get(0, c);
  if (in_class == 0) return std::nullopt;
  double score = fmath::log(static_cast<double>(in_class) / examples);  // the prior: how common the class is
  t.set(name, score);
  for (std::size_t f = 0; f < query.size(); f++) {
    const int seen = counts.get(layout.first_row[f] + query[f], c);
    if (seen + layout.smoothing == 0) return std::nullopt;
    const double likelihood =
        static_cast<double>(seen + layout.smoothing) / (in_class + layout.smoothing * layout.choices[f]);
    t.set("likelihood", likelihood);
    score += fmath::log(likelihood);
    t.set(name, score);
  }
  return score;
}

// Turn log scores into probabilities that add up to 1. All zero if every class was ruled out.
std::vector<double> probabilities(const std::vector<std::optional<double>>& scores) {
  std::optional<double> top;
  for (const std::optional<double>& score : scores) {
    if (score && (!top || *score > *top)) top = score;
  }
  // Subtracting the largest score first keeps exp away from underflow; the ratios do not change.
  std::vector<double> weights;
  double total = 0.0;
  for (const std::optional<double>& score : scores) {
    weights.push_back(score ? fmath::exp(*score - *top) : 0.0);
    total += weights.back();
  }
  for (double& weight : weights) weight = total > 0.0 ? weight / total : 0.0;
  return weights;
}

// The class with the highest score, the earlier of two equal ones, or -1 if every class is ruled out.
int classify(TracedGrid& counts, Tracer& t, const Layout& layout, const std::vector<int>& query,
             const std::vector<std::string>& classes) {
  std::vector<std::optional<double>> scores;
  int best = -1;
  for (int c = 0; c < static_cast<int>(classes.size()); c++) {
    const std::optional<double> score = log_score(counts, t, layout, query, c, "log score for " + classes[c]);
    if (!score) {
      t.set("log score for " + classes[c], "ruled out by a zero");
    } else if (best < 0 || *score > *scores[best]) {
      best = c;
    }
    scores.push_back(score);
  }
  const std::vector<double> shares = probabilities(scores);
  for (std::size_t c = 0; c < classes.size(); c++) t.set("P(" + classes[c] + ")", shares[c]);
  return best;
}

// The position of a word in a list of words.
int index_of(const std::vector<std::string>& words, const std::string& word) {
  int at = 0;
  while (words[at] != word) at++;
  return at;
}

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> words;
  for (const Json& word : list.as_array()) words.push_back(word.as_string());
  return words;
}

std::string joined(const std::vector<std::string>& words, std::size_t count) {
  std::string text;
  for (std::size_t k = 0; k < count; k++) text += (k > 0 ? ", " : "") + words[k];
  return text;
}

void run(const Json& input, Tracer& t) {
  const std::vector<std::string> classes = strings(input["classes"]);
  std::vector<std::vector<std::string>> values;
  std::vector<std::string> row_labels = {"all"};
  Layout layout{{}, {}, static_cast<int>(input["smoothing"].as_int())};
  for (const Json& feature : input["features"].as_array()) {
    values.push_back(strings(feature["values"]));
    layout.first_row.push_back(static_cast<int>(row_labels.size()));
    layout.choices.push_back(static_cast<int>(values.back().size()));
    row_labels.insert(row_labels.end(), values.back().begin(), values.back().end());
  }
  TracedGrid counts = t.table("counts", row_labels, classes);
  t.set("smoothing", layout.smoothing);

  t.note("Count the examples: how often does each value occur with each class?");
  int number = 0;
  for (const Json& item : input["examples"].as_array()) {
    const std::vector<std::string> words = strings(item);
    std::vector<int> example;
    for (std::size_t f = 0; f < values.size(); f++) example.push_back(index_of(values[f], words[f]));
    const int label = index_of(classes, words[values.size()]);
    number++;
    t.note("Example " + std::to_string(number) + " (" + classes[label] + "): " + joined(words, values.size()));
    learn(counts, layout, example, label);
  }
  // Write down the combinations that never occurred: the zeros are what smoothing is for.
  for (int row = 0; row < counts.rows(); row++) {
    for (int c = 0; c < counts.cols(); c++) {
      if (counts.value(row, c) == 0) counts.set(row, c, 0);
    }
  }

  int answered = -1;
  for (const Json& item : input["queries"].as_array()) {
    const std::vector<std::string> words = strings(item);
    std::vector<int> query;
    for (std::size_t f = 0; f < values.size(); f++) query.push_back(index_of(values[f], words[f]));
    if (answered >= 0) counts.mark(0, answered, "idle");
    t.note("Classify: " + joined(words, words.size()));
    answered = classify(counts, t, layout, query, classes);
    t.set("answer", answered >= 0 ? classes[answered] : std::string("none"));
    if (answered >= 0) counts.mark(0, answered, "done");
  }
}

ALGOVIZ_TOPIC("machine-learning/naive-bayes", run)

}  // namespace
