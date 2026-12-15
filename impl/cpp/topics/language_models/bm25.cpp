// BM25: rank documents for a keyword query. A query word counts for more the rarer it is in the
// collection and the more often it occurs in the document, with less gain from each repeat, and
// occurrences in a long document count for less. A token here is a whitespace-separated word.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::floor(std::fabs(value) * 100.0 + 0.5));
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// The whitespace-separated words of a text.
std::vector<std::string> split_words(const std::string& text) {
  std::vector<std::string> found;
  std::string word;
  for (char ch : text) {
    if (ch != ' ') {
      word += ch;
    } else if (!word.empty()) {
      found.push_back(word);
      word.clear();
    }
  }
  if (!word.empty()) found.push_back(word);
  return found;
}

// The different words of a list, in order of first appearance.
std::vector<std::string> distinct(const std::vector<std::string>& words) {
  std::vector<std::string> found;
  for (const std::string& word : words) {
    if (std::find(found.begin(), found.end(), word) == found.end()) found.push_back(word);
  }
  return found;
}

// How much one occurrence of a word is worth: large for a word few documents contain, near zero for one in all.
double inverse_document_frequency(int documents, int containing) {
  return fmath::log(1.0 + (documents - containing + 0.5) / (containing + 0.5));
}

// One query word's part of one document's score.
double term_score(double idf, int frequency, int length, double average_length, double k1, double b) {
  if (frequency == 0) return 0.0;
  const double crowding = 1.0 - b + b * length / average_length;  // 1 for a document of average length
  return idf * frequency * (k1 + 1.0) / (frequency + k1 * crowding);
}

std::vector<std::string> count_rows(const std::vector<std::string>& documents) {
  std::vector<std::string> rows;
  for (int d = 0; d < static_cast<int>(documents.size()); d++) rows.push_back("D" + std::to_string(d + 1) + ": " + documents[d]);
  rows.push_back("documents with the word");
  rows.push_back("idf");
  return rows;
}

std::vector<std::string> score_rows(int documents) {
  std::vector<std::string> rows;
  for (int d = 0; d < documents; d++) rows.push_back("D" + std::to_string(d + 1));
  return rows;
}

std::vector<std::string> with(std::vector<std::string> columns, const std::vector<std::string>& more) {
  columns.insert(columns.end(), more.begin(), more.end());
  return columns;
}

// A small collection ready to be searched: for each document its length and how often each
// query word occurs in it, in the table `counts`, and the scores as they are worked out.
class Bm25 {
 public:
  Bm25(Tracer& t, const std::vector<std::string>& documents, const std::vector<std::string>& words, double k1, double b)
      : t_(&t),
        documents_(documents),
        words_(words),
        k1_(k1),
        b_(b),
        counts_(t.table("counts", count_rows(documents), with(words, {"length"}))),
        scores_(t.table("scores", score_rows(static_cast<int>(documents.size())), with(words, {"score", "rank"}))) {}

  TracedGrid& scores() { return scores_; }

  // Count the document's tokens and how often each query word occurs among them.
  void count_document(int d) {
    const std::vector<std::string> tokens = split_words(documents_[d]);
    const int words = static_cast<int>(words_.size());
    for (int j = 0; j < words; j++) {
      int frequency = 0;
      for (const std::string& token : tokens) {
        if (token == words_[j]) frequency++;
      }
      counts_.set(d, j, frequency);
    }
    counts_.set(d, words, static_cast<int>(tokens.size()));
  }

  // Work out the average document length and each query word's inverse document frequency.
  void weigh_words() {
    const int documents = static_cast<int>(documents_.size());
    const int words = static_cast<int>(words_.size());
    int total = 0;
    for (int d = 0; d < documents; d++) total += counts_.value(d, words);
    if (total > 0) average_length_ = static_cast<double>(total) / documents;
    t_->set("average length", decimal(average_length_));
    for (int j = 0; j < words; j++) {
      int containing = 0;
      for (int d = 0; d < documents; d++) {
        if (counts_.get(d, j) > 0) containing++;
      }
      counts_.set(documents, j, containing);
      idf_.push_back(inverse_document_frequency(documents, containing));
      counts_.set_real(documents + 1, j, idf_[j]);
    }
  }

  // The document's BM25 score: the sum of every query word's part.
  double score(int d) {
    const int words = static_cast<int>(words_.size());
    const int length = counts_.get(d, words);
    double total = 0.0;
    for (int j = 0; j < words; j++) {
      const int frequency = counts_.get(d, j);
      const double part = term_score(idf_[j], frequency, length, average_length_, k1_, b_);
      scores_.set_real(d, j, part);
      total += part;
    }
    scores_.set_real(d, words, total);
    return total;
  }

 private:
  Tracer* t_;
  std::vector<std::string> documents_;
  std::vector<std::string> words_;
  double k1_;
  double b_;
  TracedGrid counts_;
  TracedGrid scores_;
  double average_length_ = 1.0;
  std::vector<double> idf_;
};

// The documents from highest score to lowest. Equal scores keep their original order.
std::vector<int> ranking(const std::vector<double>& scores) {
  std::vector<int> order;
  for (int d = 0; d < static_cast<int>(scores.size()); d++) {
    int place = static_cast<int>(order.size());
    while (place > 0 && scores[d] > scores[order[place - 1]]) place--;
    order.insert(order.begin() + place, d);
  }
  return order;
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> documents;
  for (const Json& document : input["documents"].as_array()) documents.push_back(document.as_string());
  const std::vector<std::string> words = distinct(split_words(input["query"].as_string()));
  const int columns = static_cast<int>(words.size());
  t.legend("path", "Best match");
  t.set("query", input["query"].as_string());
  t.set("k1", decimal(input["k1"].as_double()));
  t.set("b", decimal(input["b"].as_double()));
  Bm25 index(t, documents, words, input["k1"].as_double(), input["b"].as_double());
  for (int d = 0; d < static_cast<int>(documents.size()); d++) index.count_document(d);
  index.weigh_words();
  std::vector<double> scores;
  for (int d = 0; d < static_cast<int>(documents.size()); d++) scores.push_back(index.score(d));
  const std::vector<int> order = ranking(scores);
  for (int rank = 0; rank < static_cast<int>(order.size()); rank++) index.scores().set(order[rank], columns + 1, rank + 1);
  if (!order.empty()) {
    index.scores().mark(order[0], columns, "path");
    index.scores().mark(order[0], columns + 1, "path");
    t.set("best", "D" + std::to_string(order[0] + 1));
  }
}

ALGOVIZ_TOPIC("language-models/bm25", run)

}  // namespace
