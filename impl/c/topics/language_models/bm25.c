// BM25: rank documents for a keyword query. A query word counts for more the rarer it is in the
// collection and the more often it occurs in the document, with less gain from each repeat, and
// occurrences in a long document count for less. A token here is a whitespace-separated word.
#include <math.h>

#include "algoviz/topic.h"

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)floor(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

// The whitespace-separated words of a text.
static AvStrs split_words(const char *text) {
  AvStrs found = {0};
  const char *start = NULL;
  for (const char *p = text;; p++) {
    if (*p != ' ' && *p != '\0') {
      if (start == NULL) start = p;
    } else {
      if (start != NULL) {
        av_push(&found, av_format("%.*s", (int)(p - start), start));
        start = NULL;
      }
      if (*p == '\0') break;
    }
  }
  return found;
}

// The different words of a list, in order of first appearance.
static AvStrs distinct(const AvStrs *words) {
  AvStrs found = {0};
  for (int k = 0; k < words->len; k++) {
    if (!av_strs_contains(&found, words->items[k])) av_push(&found, words->items[k]);
  }
  return found;
}

// How much one occurrence of a word is worth: large for a word few documents contain, near zero for one in all.
static double inverse_document_frequency(int documents, int containing) {
  return av_log(1.0 + (documents - containing + 0.5) / (containing + 0.5));
}

// One query word's part of one document's score.
static double term_score(double idf, int frequency, int length, double average_length, double k1, double b) {
  if (frequency == 0) return 0.0;
  const double crowding = 1.0 - b + b * length / average_length;  // 1 for a document of average length
  return idf * frequency * (k1 + 1.0) / (frequency + k1 * crowding);
}

// The words followed by more column headings.
static const char **with(const AvStrs *columns, const char *const *more, int nmore) {
  const char **out = AV_NEW(const char *, columns->len + nmore);
  for (int k = 0; k < columns->len; k++) out[k] = columns->items[k];
  for (int k = 0; k < nmore; k++) out[columns->len + k] = more[k];
  return out;
}

// A small collection ready to be searched: for each document its length and how often each
// query word occurs in it, in the table `counts`, and the scores as they are worked out.
typedef struct {
  AvTracer *t;
  const char *const *documents;
  int ndocuments;
  const AvStrs *words;
  double k1;
  double b;
  AvGrid *counts;
  AvGrid *scores;
  double average_length;
  double *idf;
} Bm25;

static Bm25 bm25_new(AvTracer *t, const char *const *documents, int ndocuments, const AvStrs *words, double k1,
                     double b) {
  Bm25 index = {t, documents, ndocuments, words, k1, b, NULL, NULL, 1.0, AV_NEW(double, words->len)};
  const char **count_rows = AV_NEW(const char *, ndocuments + 2);
  for (int d = 0; d < ndocuments; d++) count_rows[d] = av_format("D%d: %s", d + 1, documents[d]);
  count_rows[ndocuments] = "documents with the word";
  count_rows[ndocuments + 1] = "idf";
  const char *length[] = {"length"};
  index.counts = av_table(t, "counts", count_rows, ndocuments + 2, with(words, length, 1), words->len + 1);
  const char **score_rows = AV_NEW(const char *, ndocuments);
  for (int d = 0; d < ndocuments; d++) score_rows[d] = av_format("D%d", d + 1);
  const char *score_rank[] = {"score", "rank"};
  index.scores = av_table(t, "scores", score_rows, ndocuments, with(words, score_rank, 2), words->len + 2);
  return index;
}

// Count the document's tokens and how often each query word occurs among them.
static void count_document(Bm25 *index, int d) {
  const AvStrs tokens = split_words(index->documents[d]);
  const int words = index->words->len;
  for (int j = 0; j < words; j++) {
    int frequency = 0;
    for (int k = 0; k < tokens.len; k++) {
      if (strcmp(tokens.items[k], index->words->items[j]) == 0) frequency++;
    }
    av_grid_set(index->counts, d, j, frequency);
  }
  av_grid_set(index->counts, d, words, tokens.len);
}

// Work out the average document length and each query word's inverse document frequency.
static void weigh_words(Bm25 *index) {
  const int documents = index->ndocuments;
  const int words = index->words->len;
  int total = 0;
  for (int d = 0; d < documents; d++) total += av_grid_value(index->counts, d, words);
  if (total > 0) index->average_length = (double)total / documents;
  av_set(index->t, "average length", av_str(decimal(index->average_length)));
  for (int j = 0; j < words; j++) {
    int containing = 0;
    for (int d = 0; d < documents; d++) {
      if (av_grid_get(index->counts, d, j) > 0) containing++;
    }
    av_grid_set(index->counts, documents, j, containing);
    index->idf[j] = inverse_document_frequency(documents, containing);
    av_grid_set_real(index->counts, documents + 1, j, index->idf[j]);
  }
}

// The document's BM25 score: the sum of every query word's part.
static double score(Bm25 *index, int d) {
  const int words = index->words->len;
  const int length = av_grid_get(index->counts, d, words);
  double total = 0.0;
  for (int j = 0; j < words; j++) {
    const int frequency = av_grid_get(index->counts, d, j);
    const double part = term_score(index->idf[j], frequency, length, index->average_length, index->k1, index->b);
    av_grid_set_real(index->scores, d, j, part);
    total += part;
  }
  av_grid_set_real(index->scores, d, words, total);
  return total;
}

// The documents from highest score to lowest. Equal scores keep their original order.
static AvInts ranking(const double *scores, int n) {
  AvInts order = {0};
  for (int d = 0; d < n; d++) {
    int place = order.len;
    while (place > 0 && scores[d] > scores[order.items[place - 1]]) place--;
    av_insert(&order, place, d);
  }
  return order;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *document_list = av_get(input, "documents");
  const char **documents = av_as_strs(document_list);
  const int ndocuments = av_len(document_list);
  const AvStrs query = split_words(av_get_str(input, "query"));
  const AvStrs words = distinct(&query);
  const int columns = words.len;
  av_legend(t, "path", "Best match");
  av_set(t, "query", av_str(av_get_str(input, "query")));
  av_set(t, "k1", av_str(decimal(av_get_real(input, "k1"))));
  av_set(t, "b", av_str(decimal(av_get_real(input, "b"))));
  Bm25 index = bm25_new(t, documents, ndocuments, &words, av_get_real(input, "k1"), av_get_real(input, "b"));
  for (int d = 0; d < ndocuments; d++) count_document(&index, d);
  weigh_words(&index);
  double *scores = AV_NEW(double, ndocuments);
  for (int d = 0; d < ndocuments; d++) scores[d] = score(&index, d);
  const AvInts order = ranking(scores, ndocuments);
  for (int rank = 0; rank < order.len; rank++) av_grid_set(index.scores, order.items[rank], columns + 1, rank + 1);
  if (order.len > 0) {
    av_grid_mark(index.scores, order.items[0], columns, "path");
    av_grid_mark(index.scores, order.items[0], columns + 1, "path");
    av_set(t, "best", av_str(av_format("D%d", order.items[0] + 1)));
  }
}

ALGOVIZ_TOPIC("language-models/bm25", run);
