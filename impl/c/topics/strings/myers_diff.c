// Myers diff: the shortest edit script that turns sequence a into sequence b. In the edit graph a
// step right deletes a character of a, a step down inserts a character of b, and a diagonal step
// keeps a character the two share and costs nothing. For D = 0, 1, 2, ... the algorithm finds, on
// every diagonal, the furthest point reachable with D edits, until one of them is the far corner;
// then it walks back through the saved rounds to list the edits.
#include "algoviz/topic.h"

// One step of an edit script: "keep", "delete" or "insert", and the character.
typedef struct {
  const char *action;
  char c;
} Step;

typedef AV_VEC(Step) Steps;
typedef AV_VEC(int *) History;

// Explore until the corner is reached. Return, for every D tried, the furthest x on each diagonal
// after that round: entry k + offset is diagonal k, where k = x - y.
static History shortest_edit(const char *a, const char *b, AvGrid *graph, AvGrid *furthest, AvTracer *t) {
  int n = (int)strlen(a);
  int m = (int)strlen(b);
  int offset = n + m + 1;
  int size = 2 * offset + 1;
  int *v = AV_NEW(int, size);  // v[k + offset]: the furthest x reached on diagonal k
  History history = {0};
  for (int d = 0; d <= n + m; d++) {
    av_set(t, "edits", av_int(d));
    for (int k = -d; k <= d; k += 2) {
      // Reach diagonal k from a neighbour with one edit: down from k + 1 or right from k - 1,
      // whichever gets further.
      int x;
      if (k == -d || (k != d && v[k - 1 + offset] < v[k + 1 + offset])) {
        x = v[k + 1 + offset];  // down: insert b[y - 1]
      } else {
        x = v[k - 1 + offset] + 1;  // right: delete a[x - 1]
      }
      int y = x - k;
      bool inside = x <= n && y <= m;  // the loop also visits points past the edges, which are not drawn
      if (inside) {
        av_grid_set(graph, y, x, d);
      }
      while (x < n && y < m && a[x] == b[y]) {
        x++;  // a snake: matching characters cost nothing
        y++;
        av_grid_set(graph, y, x, d);
        av_grid_mark(graph, y, x, "visited");
      }
      v[k + offset] = x;
      if (-m <= k && k <= n) {
        av_grid_set(furthest, 0, k + m, x);
      }
      if (x >= n && y >= m) {
        int *saved = AV_NEW(int, size);
        memcpy(saved, v, sizeof(int) * (size_t)size);
        av_push(&history, saved);
        return history;
      }
    }
    int *saved = AV_NEW(int, size);
    memcpy(saved, v, sizeof(int) * (size_t)size);
    av_push(&history, saved);
  }
  return history;
}

// Follow the saved rounds from the corner back to the start. Return the edit script in order.
static Steps walk_back(const char *a, const char *b, const History *history, AvGrid *graph) {
  int n = (int)strlen(a);
  int m = (int)strlen(b);
  int offset = n + m + 1;
  Steps script = {0};
  int x = n;
  int y = m;
  for (int d = history->len - 1; d > 0; d--) {
    const int *v = history->items[d - 1];
    int k = x - y;
    int previous_k;
    if (k == -d || (k != d && v[k - 1 + offset] < v[k + 1 + offset])) {
      previous_k = k + 1;
    } else {
      previous_k = k - 1;
    }
    int previous_x = v[previous_k + offset];
    int previous_y = previous_x - previous_k;
    while (x > previous_x && y > previous_y) {
      av_grid_mark(graph, y, x, "path");
      x--;
      y--;
      av_push(&script, (Step){"keep", a[x]});
    }
    av_grid_mark(graph, y, x, "path");
    if (x == previous_x) {
      av_push(&script, (Step){"insert", b[previous_y]});
    } else {
      av_push(&script, (Step){"delete", a[previous_x]});
    }
    x = previous_x;
    y = previous_y;
  }
  while (x > 0) {  // the snake of round 0 runs back to the start
    av_grid_mark(graph, y, x, "path");
    x--;
    y--;
    av_push(&script, (Step){"keep", a[x]});
  }
  av_grid_mark(graph, 0, 0, "path");
  for (int lo = 0, hi = script.len - 1; lo < hi; lo++, hi--) {
    Step swap = script.items[lo];
    script.items[lo] = script.items[hi];
    script.items[hi] = swap;
  }
  return script;
}

// One label per row or column: an empty one for the start, then each character.
static const char **labels(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n + 1);
  out[0] = "";
  for (int k = 0; k < n; k++) out[k + 1] = av_format("%c", s[k]);
  return out;
}

// The shortest edit script from a to b.
static Steps diff(const char *a, const char *b, AvTracer *t) {
  int n = (int)strlen(a);
  int m = (int)strlen(b);
  AvGrid *graph = av_table(t, "edit graph", labels(b), m + 1, labels(a), n + 1);
  const char **diagonals = AV_NEW(const char *, n + m + 1);
  for (int k = -m; k <= n; k++) {
    diagonals[k + m] = av_format("%d", k);
  }
  AvGrid *furthest = av_table(t, "furthest x", ((const char *[]){"x"}), 1, diagonals, n + m + 1);
  AvText *out = av_text(t, "diff", "");
  History history = shortest_edit(a, b, graph, furthest, t);
  Steps script = walk_back(a, b, &history, graph);
  for (int k = 0; k < script.len; k++) {
    Step step = script.items[k];
    int at = av_text_size(out);
    if (strcmp(step.action, "keep") == 0) {
      av_text_append(out, av_format(" %c", step.c));
    } else if (strcmp(step.action, "delete") == 0) {
      av_text_append(out, av_format("-%c", step.c));
      av_text_mark(out, at, "rejected");
      av_text_mark(out, at + 1, "rejected");
    } else {
      av_text_append(out, av_format("+%c", step.c));
      av_text_mark(out, at, "done");
      av_text_mark(out, at + 1, "done");
    }
  }
  return script;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Snake");
  av_legend(t, "path", "Shortest edit path");
  av_legend(t, "rejected", "Deleted");
  av_legend(t, "done", "Inserted");
  diff(av_get_str(input, "a"), av_get_str(input, "b"), t);
}

ALGOVIZ_TOPIC("strings/myers-diff", run);
