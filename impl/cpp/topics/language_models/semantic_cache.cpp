// Semantic cache: keep the answers to earlier questions, and answer a new question from the cache when
// it is close enough in meaning to a stored one. Closeness is the cosine similarity of the two questions'
// embedding vectors, compared with a threshold; an entry can also expire after a time to live. Here an
// embedding is a plain count of the question's words, and the model is a lookup table: each scripted
// request carries the answer a call would return at that moment. The cache logic is the real mechanism.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int NEVER = -1;  // an entry with no time to live does not expire

// The words of a text, separated by spaces.
std::vector<std::string> split_words(const std::string& text) {
  std::vector<std::string> words;
  std::string word;
  for (const char ch : text) {
    if (ch == ' ') {
      if (!word.empty()) words.push_back(word);
      word.clear();
    } else {
      word += ch;
    }
  }
  if (!word.empty()) words.push_back(word);
  return words;
}

// A bag-of-words embedding: one dimension per word ever seen, holding how often the word occurs in the
// question. A stand-in for a model's embedding, which would also place different words with the same
// meaning close together.
std::vector<int> embed(const std::string& question, std::vector<std::string>& vocabulary) {
  std::vector<int> vector(vocabulary.size(), 0);
  for (const std::string& word : split_words(question)) {
    std::size_t at = 0;
    while (at < vocabulary.size() && vocabulary[at] != word) at++;
    if (at == vocabulary.size()) {
      vocabulary.push_back(word);
      vector.push_back(0);
    }
    vector[at]++;
  }
  return vector;
}

// The dot product. A vector made when fewer words were known is shorter: its missing entries are 0.
std::int64_t dot(const std::vector<int>& a, const std::vector<int>& b) {
  std::int64_t total = 0;
  for (std::size_t k = 0; k < std::min(a.size(), b.size()); k++) total += static_cast<std::int64_t>(a[k]) * b[k];
  return total;
}

// The cosine of the angle between two count vectors as a whole percentage, rounded down: the largest p
// with (p / 100)^2 * |a|^2 * |b|^2 <= (a . b)^2. Whole numbers only, so no rounding differences.
int similarity(const std::vector<int>& a, const std::vector<int>& b) {
  const std::int64_t product = dot(a, b);
  const std::int64_t lengths = dot(a, a) * dot(b, b);
  if (lengths == 0) return 0;
  int percent = 0;
  while (percent < 100 && (percent + 1) * (percent + 1) * lengths <= 10000 * product * product) percent++;
  return percent;
}

// Is the question at a smaller angle to vector a than to vector b? Compares the two squared cosines by
// cross-multiplying, so that nothing is rounded. The question's own length is on both sides. Both
// vectors share a word with the question, so neither is empty.
bool closer(const std::vector<int>& question, const std::vector<int>& a, const std::vector<int>& b) {
  const std::int64_t dot_a = dot(question, a);
  const std::int64_t dot_b = dot(question, b);
  return dot_a * dot_a * dot(b, b) > dot_b * dot_b * dot(a, a);
}

// Stored questions with their vectors and answers. Entry k was stored by request k + 1 and has column
// k of the table.
class SemanticCache {
 public:
  SemanticCache(int threshold, int ttl, TracedGrid& table) : threshold_(threshold), ttl_(ttl), table_(table) {}

  // Compare the question with every live entry. Return the entry that is most similar, if its
  // similarity reaches the threshold, else -1. Of two equally similar the older wins.
  int lookup(int row, const std::vector<int>& vector, int now) {
    int best = -1;
    for (int k = 0; k < static_cast<int>(vectors_.size()); k++) {
      const std::size_t at = static_cast<std::size_t>(k);
      if (expires_[at] != NEVER && expires_[at] <= now) {
        table_.set_text(row, columns_[at], "old");
        table_.mark(row, columns_[at], "frontier");
        continue;
      }
      table_.set(row, columns_[at], similarity(vector, vectors_[at]));
      if (dot(vector, vectors_[at]) == 0) continue;  // no word in common: never a match, whatever the threshold
      if (best < 0 || closer(vector, vectors_[at], vectors_[static_cast<std::size_t>(best)])) best = k;
    }
    if (best >= 0 && similarity(vector, vectors_[static_cast<std::size_t>(best)]) >= threshold_) return best;
    return -1;
  }

  void store(int column, const std::vector<int>& vector, const std::string& answer, int now) {
    columns_.push_back(column);
    vectors_.push_back(vector);
    answers_.push_back(answer);
    expires_.push_back(ttl_ > 0 ? now + ttl_ : NEVER);
  }

  int column(int entry) const { return columns_[static_cast<std::size_t>(entry)]; }
  const std::vector<int>& vector_of(int entry) const { return vectors_[static_cast<std::size_t>(entry)]; }
  const std::string& answer(int entry) const { return answers_[static_cast<std::size_t>(entry)]; }

 private:
  int threshold_;
  int ttl_;
  TracedGrid& table_;
  std::vector<int> columns_;  // the table column of each entry
  std::vector<std::vector<int>> vectors_;
  std::vector<std::string> answers_;
  std::vector<int> expires_;
};

struct Served {
  int calls;  // requests that reached the model
  int saved;  // requests answered from the cache
  int wrong;  // of those, the ones served a wrong answer
};

// Answer every request, from the cache where it allows.
Served serve(const Json& requests, int threshold, int ttl, TracedGrid& table, Tracer& t) {
  SemanticCache cache(threshold, ttl, table);
  std::vector<std::string> vocabulary;
  const int served = static_cast<int>(requests.size());  // the column that says where each answer came from
  int calls = 0;
  int saved = 0;
  int wrong = 0;
  for (int i = 0; i < served; i++) {
    const std::string& question = requests[i]["question"].as_string();
    const std::string& fresh = requests[i]["answer"].as_string();  // what the model stand-in says if it is called now
    const int now = static_cast<int>(requests[i]["at"].as_int());
    t.set("minute", now);
    const std::vector<int> vector = embed(question, vocabulary);
    const int hit = cache.lookup(i, vector, now);
    if (hit < 0) {
      calls++;
      cache.store(i, vector, fresh, now);
      table.set_text(i, served, "call");
      table.mark(i, served, "active");
      t.set("model calls", calls);
      continue;
    }
    saved++;
    const int column = cache.column(hit);
    table.set_text(i, served, "#" + std::to_string(column + 1));
    t.set("calls saved", saved);
    if (cache.answer(hit) == fresh) {
      table.mark(i, column, "done");
      table.mark(i, served, "done");
      if (saved == 1) {
        t.note("\"" + question + "\" is " + std::to_string(similarity(vector, cache.vector_of(hit))) +
               "% similar to stored question " + std::to_string(column + 1) + ", at or above the threshold of " +
               std::to_string(threshold) + "%: its answer is served and the model is not called");
      }
    } else {
      wrong++;
      table.mark(i, column, "target");
      table.mark(i, served, "target");
      t.set("wrong answers served", wrong);
      t.note("\"" + question + "\" is served the answer stored for question " + std::to_string(column + 1) + ", \"" +
             cache.answer(hit) + "\". A call would have said \"" + fresh + "\"");
    }
  }
  return {calls, saved, wrong};
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Model called, answer stored");
  t.legend("done", "Served from the cache");
  t.legend("target", "Wrong answer served from the cache");
  t.legend("frontier", "Expired entry");
  const Json& requests = input["requests"];
  const int threshold = static_cast<int>(input["threshold"].as_int());
  const int ttl = static_cast<int>(input["ttl"].as_int());
  const int count = static_cast<int>(requests.size());
  std::vector<std::string> rows;
  std::vector<std::string> cols;
  for (int i = 0; i < count; i++) {
    rows.push_back(std::to_string(i + 1) + " " + requests[i]["question"].as_string());
    cols.push_back(std::to_string(i + 1));
  }
  cols.push_back("answer from");
  TracedGrid table = t.table("similarity", rows, cols);
  t.note("Row i is request i. Column j holds its similarity, in percent, to the question stored by request j, "
         "if that request reached the model and its answer was stored");
  t.set("threshold (%)", threshold);
  if (ttl > 0) t.set("time to live (minutes)", ttl);
  t.set("model calls", 0);
  t.set("calls saved", 0);
  t.set("wrong answers served", 0);
  const Served s = serve(requests, threshold, ttl, table, t);
  if (s.saved == 0) {
    t.note("Nothing reaches " + std::to_string(threshold) + "%: all " + std::to_string(s.calls) +
           " requests go to the model and the cache saves nothing");
  } else {
    t.note(std::to_string(s.calls) + " of " + std::to_string(count) + " requests reached the model and " +
           std::to_string(s.saved) + " were answered from the cache, " + std::to_string(s.wrong) + " of them wrongly");
  }
}

ALGOVIZ_TOPIC("language-models/semantic-cache", run)

}  // namespace
