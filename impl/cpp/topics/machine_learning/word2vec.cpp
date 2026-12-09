// Word embeddings by skip-gram with negative sampling: words that appear in the same contexts end up near each other.
//
// Every word has two short vectors: an embedding v, drawn on the plane, used when the word is in the centre,
// and a context vector u, used when it is a neighbour. For each word in the corpus and each neighbour within
// the window, training raises sigmoid(u_neighbour . v_word) towards 1, and for a few words drawn at random from
// the corpus (negative samples) lowers sigmoid(u_sample . v_word) towards 0. Two words that keep the same
// company are pulled towards the same context vectors, so their embeddings move together.
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Pair = std::array<double, 2>;

// An embedding and a context vector, each two numbers, for every word of the vocabulary.
class Embeddings {
 public:
  Embeddings(int words, Prng& prng) {
    // Small random starting vectors: identical vectors would get identical updates for ever.
    for (int w = 0; w < words; w++) {
      const double x = prng.next_double() - 0.5;
      const double y = prng.next_double() - 0.5;
      vectors.push_back({x, y});
    }
    for (int w = 0; w < words; w++) {
      const double x = prng.next_double() - 0.5;
      const double y = prng.next_double() - 0.5;
      contexts.push_back({x, y});
    }
  }

  // sigmoid(u_context . v_word): the model's belief that `context` appears near `word`.
  double score(int word, int context) const {
    const Pair& v = vectors[static_cast<std::size_t>(word)];
    const Pair& u = contexts[static_cast<std::size_t>(context)];
    return fmath::sigmoid(u[0] * v[0] + u[1] * v[1]);
  }

  // One logistic-regression step on the pair: label 1 for a true neighbour, 0 for a negative sample.
  // Moves the context vector now and adds the embedding's share to `step`. Returns the pair's loss.
  double update(int word, int context, double label, double rate, Pair& step) {
    const double p = score(word, context);
    const double error = p - label;  // the slope of the cross-entropy with respect to u . v
    const Pair& v = vectors[static_cast<std::size_t>(word)];
    Pair& u = contexts[static_cast<std::size_t>(context)];
    step[0] -= rate * error * u[0];
    step[1] -= rate * error * u[1];
    u[0] -= rate * error * v[0];
    u[1] -= rate * error * v[1];
    if (label == 1.0) return -fmath::log(std::max(p, 1e-12));
    return -fmath::log(std::max(1.0 - p, 1e-12));
  }

  std::vector<Pair> vectors;
  std::vector<Pair> contexts;
};

// Every (centre, neighbour) pair within `window` places of each other in the same sentence, in reading order.
std::vector<std::pair<int, int>> pairs(const std::vector<std::vector<int>>& sentences, int window) {
  std::vector<std::pair<int, int>> result;
  for (const std::vector<int>& sentence : sentences) {
    const int length = static_cast<int>(sentence.size());
    for (int i = 0; i < length; i++) {
      for (int j = i - window; j <= i + window; j++) {
        if (j != i && j >= 0 && j < length) result.emplace_back(sentence[i], sentence[j]);
      }
    }
  }
  return result;
}

// One pass over every pair. Returns the average loss per pair.
double epoch(Embeddings& model, const std::vector<std::pair<int, int>>& training, const std::vector<int>& corpus,
             int negatives, double rate, TracedPlane& plane, const std::vector<int>& points, Prng& prng) {
  double total = 0.0;
  for (const auto& [word, context] : training) {
    plane.pair(points[word], points[context]);
    Pair step{0.0, 0.0};
    total += model.update(word, context, 1.0, rate, step);
    for (int n = 0; n < negatives; n++) {
      // A negative sample is a word drawn from the corpus, so frequent words are drawn more often.
      const int sample = corpus[static_cast<std::size_t>(prng.next_int(static_cast<int>(corpus.size())))];
      if (sample != context) total += model.update(word, sample, 0.0, rate, step);
    }
    Pair& v = model.vectors[static_cast<std::size_t>(word)];
    v[0] += step[0];
    v[1] += step[1];
    plane.move(points[word], v[0], v[1]);
  }
  return total / static_cast<double>(training.size());
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> vocabulary;
  std::vector<std::vector<int>> sentences;
  for (const Json& text : input["sentences"].as_array()) {
    std::vector<int> sentence;
    const std::string& words = text.as_string();
    std::size_t start = 0;
    while (start <= words.size()) {
      std::size_t end = words.find(' ', start);
      if (end == std::string::npos) end = words.size();
      const std::string token = words.substr(start, end - start);
      auto found = std::find(vocabulary.begin(), vocabulary.end(), token);
      if (found == vocabulary.end()) {
        vocabulary.push_back(token);
        found = vocabulary.end() - 1;
      }
      sentence.push_back(static_cast<int>(found - vocabulary.begin()));
      start = end + 1;
    }
    sentences.push_back(sentence);
  }
  std::vector<int> corpus;
  for (const std::vector<int>& sentence : sentences) corpus.insert(corpus.end(), sentence.begin(), sentence.end());
  const std::vector<std::pair<int, int>> training = pairs(sentences, static_cast<int>(input["window"].as_int()));
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const int words = static_cast<int>(vocabulary.size());
  Embeddings model(words, prng);

  TracedPlane plane = t.plane("embeddings", input["plane"]);
  std::vector<int> points;
  for (int w = 0; w < words; w++) {
    const int point = plane.add(model.vectors[w][0], model.vectors[w][1], vocabulary[w]);
    plane.group(point, static_cast<int>(input["groups"][w].as_int()));
    points.push_back(point);
  }
  TracedPlot chart = t.plot("loss", {"loss"}, "epoch", "loss per pair");
  t.set("pairs", static_cast<int>(training.size()));
  const int negatives = static_cast<int>(input["negatives"].as_int());
  const double rate = input["rate"].as_double();
  const int epochs = static_cast<int>(input["epochs"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  for (int e = 1; e <= epochs; e++) {
    const double loss = epoch(model, training, corpus, negatives, rate, plane, points, prng);
    if (e == 1) {
      t.note("Later epochs repeat exactly these steps. From here on the words are redrawn every few epochs");
      t.pause();  // training goes on, but its steps are no longer recorded
    }
    if (e % every == 0 || e == epochs) {
      t.resume();
      t.set("epoch", e);
      for (int w = 0; w < words; w++) plane.move(points[w], model.vectors[w][0], model.vectors[w][1]);
      chart.add("loss", e, loss);
      t.pause();
    }
  }
  t.resume();
}

ALGOVIZ_TOPIC("machine-learning/word2vec", run)

}  // namespace
