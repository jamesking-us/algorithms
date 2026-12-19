// Reciprocal rank fusion: merge a keyword ranking and a semantic ranking of the same documents.
// Every list that returned a document gives it 1 / (k + its rank there); the sums decide the final order.
// Only ranks are used, so the two searches' scores need not be on the same scale.
#include "algoviz/topic.h"

static const char *const SOURCES[2] = {"keyword", "semantic"};
static const int SCORE[] = {0, 2};  // the column of each search's own score
static const int RANK[] = {1, 3};   // the column of the document's rank in each search
enum { FUSED = 4, FINAL = 5 };
static const double SHOWN = 1000.0;  // the table shows fused scores times 1000: a cell has room for three digits

// The documents with a positive score, best first. Equal scores keep their original order.
static AvInts ranking(const double *scores, int n) {
  AvInts order = {0};
  for (int d = 0; d < n; d++) {
    if (scores[d] > 0.0) {
      int place = order.len;
      while (place > 0 && scores[d] > scores[order.items[place - 1]]) place--;
      av_insert(&order, place, d);
    }
  }
  return order;
}

// Each document's fused score: the sum of 1 / (k + rank) over the lists it appears in.
static double *fuse(AvGrid *table, const AvInts *rankings, int sources, double k, int documents) {
  double *fused = AV_NEW(double, documents);
  for (int source = 0; source < sources; source++) {
    for (int position = 0; position < rankings[source].len; position++) {
      const int d = rankings[source].items[position];
      const int rank = position + 1;
      av_grid_set(table, d, RANK[source], rank);
      fused[d] += 1.0 / (k + rank);
      av_grid_set_real(table, d, FUSED, SHOWN * fused[d]);
    }
  }
  return fused;
}

static const char *place_name(int rank) { return rank == 0 ? "not returned" : av_format("rank %d", rank); }

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *document_list = av_get(input, "documents");
  const char **names = av_as_strs(document_list);
  const int count = av_len(document_list);
  const int sources = 2;
  const int k = (int)av_get_int(input, "k");
  const char *cols[] = {"keyword score", "keyword rank", "semantic score", "semantic rank", "fused x 1000", "final rank"};
  AvGrid *table = av_table(t, "fusion", names, count, cols, 6);
  av_legend(t, "path", "Winner");
  av_set(t, "k", av_int(k));

  // What each search reports. A score of 0 means that search did not return the document.
  double *scores[2];
  for (int source = 0; source < sources; source++) scores[source] = av_as_reals(av_get(input, SOURCES[source]));
  for (int source = 0; source < sources; source++) {
    for (int d = 0; d < count; d++) {
      if (scores[source][d] > 0.0) {
        av_grid_set_real(table, d, SCORE[source], scores[source][d]);
      } else {
        av_grid_set_text(table, d, SCORE[source], "-");
      }
    }
  }

  AvInts rankings[2];
  for (int source = 0; source < sources; source++) rankings[source] = ranking(scores[source], count);
  const double *fused = fuse(table, rankings, sources, (double)k, count);
  const AvInts final_order = ranking(fused, count);
  for (int position = 0; position < final_order.len; position++) {
    av_grid_set(table, final_order.items[position], FINAL, position + 1);
  }
  if (final_order.len > 0) {
    const int winner = final_order.items[0];
    av_grid_mark(table, winner, FUSED, "path");
    av_grid_mark(table, winner, FINAL, "path");
    av_notef(t, "%s wins: keyword %s, semantic %s", names[winner], place_name(av_grid_value(table, winner, RANK[0])),
             place_name(av_grid_value(table, winner, RANK[1])));
  }
}

ALGOVIZ_TOPIC("language-models/reciprocal-rank-fusion", run);
