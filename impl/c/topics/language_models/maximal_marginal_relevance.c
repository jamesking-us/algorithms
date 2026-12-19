// Maximal marginal relevance: rerank retrieved candidates so that the picks are relevant to the
// query but not copies of each other. Each pick maximises lambda x relevance minus (1 - lambda) x
// similarity to the most similar candidate already picked.
#include "algoviz/topic.h"

static const char NAMES[] = "ABCDEFGHIJKLMNOP";
enum { RELEVANCE = 0, REPEAT = 1, SCORE = 2, PICK = 3 };

// 1 for two points in the same place, falling towards 0 as they move apart: 1 / (1 + distance squared).
static double similarity(const AvPlane *plane, int a, int b) {
  const double dx = av_plane_x(plane, a) - av_plane_x(plane, b);
  const double dy = av_plane_y(plane, a) - av_plane_y(plane, b);
  return 1.0 / (1.0 + dx * dx + dy * dy);
}

// Pick k candidates one at a time, each the best trade of relevance against repeating an earlier pick.
//
// `weight` is lambda: 1 ranks by relevance alone, 0 by difference from the earlier picks alone.
// Of two candidates with equal scores the earlier is picked.
static AvInts rerank(AvPlane *plane, AvGrid *table, int query, const int *points, int count, double weight, int k) {
  double *relevance = AV_NEW(double, count);
  for (int i = 0; i < count; i++) {
    av_plane_pair(plane, query, points[i]);
    relevance[i] = similarity(plane, query, points[i]);
    av_grid_set_real(table, i, RELEVANCE, relevance[i]);
  }

  AvInts picked = {0};
  bool *taken = AV_NEW(bool, count);
  while (picked.len < k && picked.len < count) {
    int best = -1;
    double best_score = 0.0;
    for (int i = 0; i < count; i++) {
      if (taken[i]) continue;
      // How much candidate i repeats what is already picked: its similarity to the closest pick.
      double repeat = 0.0;
      int closest = -1;
      for (int q = 0; q < picked.len; q++) {
        const int p = picked.items[q];
        const double s = similarity(plane, points[i], points[p]);
        if (closest < 0 || s > repeat) {
          repeat = s;
          closest = p;
        }
      }
      if (closest >= 0) {
        av_plane_pair(plane, points[i], points[closest]);
        av_grid_set_real(table, i, REPEAT, repeat);
      }
      const double score = weight * relevance[i] - (1.0 - weight) * repeat;
      av_grid_set_real(table, i, SCORE, score);
      if (best < 0 || score > best_score) {
        best = i;
        best_score = score;
      }
    }
    av_push(&picked, best);
    taken[best] = true;
    av_plane_mark(plane, points[best], "path");
    av_grid_set(table, best, PICK, picked.len);
    av_grid_mark(table, best, PICK, "path");
  }
  return picked;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "candidates", av_get(input, "plane"));
  const AvJson *candidates = av_get(input, "candidates");
  const int count = av_len(candidates);
  const char **rows = AV_NEW(const char *, count);
  for (int i = 0; i < count; i++) rows[i] = av_format("%c", NAMES[i]);
  const char *cols[] = {"relevance", "repeats a pick", "score", "pick"};
  AvGrid *table = av_table(t, "scores", rows, count, cols, 4);
  av_legend(t, "path", "Picked");
  av_legend(t, "target", "Query");
  int *points = AV_NEW(int, count);
  for (int i = 0; i < count; i++) {
    points[i] = av_plane_add_labelled(plane, av_at_real(av_at(candidates, i), 0), av_at_real(av_at(candidates, i), 1),
                                      rows[i], "dot");
  }
  const int query = av_plane_add_labelled(plane, av_at_real(av_get(input, "query"), 0),
                                          av_at_real(av_get(input, "query"), 1), "q", "diamond");
  av_plane_mark(plane, query, "target");
  const double weight = av_get_real(input, "lambda");
  const int k = (int)av_get_int(input, "k");
  av_set(t, "lambda", av_real(weight));
  av_set(t, "k", av_int(k));
  const AvInts picked = rerank(plane, table, query, points, count, weight, k);
  const char *names = "";
  for (int q = 0; q < picked.len; q++) names = av_format("%s%s%c", names, names[0] == '\0' ? "" : ", ", NAMES[picked.items[q]]);
  av_set(t, "picks", av_str(names));
}

ALGOVIZ_TOPIC("language-models/maximal-marginal-relevance", run);
