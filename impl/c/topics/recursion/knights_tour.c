// Knight's tour: visit every square once with a knight, always moving to the square with the fewest onward moves.
//
// That rule, Warnsdorff's, almost never meets a dead end. When it does, the search backs up and tries
// the next square in the same order.
#include "algoviz/topic.h"

// The eight knight moves, clockwise from two up and one right. Ties between squares are broken in this order.
static const int MOVES[8][2] = {{-2, 1}, {-1, 2}, {1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}};

// A square the knight could jump to, with the number of onward moves it has.
typedef struct {
  int degree;
  int r;
  int c;
} Candidate;

// Searches for a tour of an n-by-n board, numbering the squares in the order the knight visits them.
typedef struct {
  AvGrid *board;
  AvTracer *t;
  int n;
  bool *visited;
  int backtracks;
} KnightsTour;

static int square(const KnightsTour *k, int r, int c) { return r * k->n + c; }

// Is (r, c) on the board and not visited yet?
static bool is_free(const KnightsTour *k, int r, int c) {
  return r >= 0 && r < k->n && c >= 0 && c < k->n && !k->visited[square(k, r, c)];
}

// How many free squares a knight standing on (r, c) could jump to.
static int onward(const KnightsTour *k, int r, int c) {
  int count = 0;
  for (int m = 0; m < 8; m++) {
    if (is_free(k, r + MOVES[m][0], c + MOVES[m][1])) count++;
  }
  return count;
}

static int fewer_onward(const void *a, const void *b) {
  const Candidate *x = a;
  const Candidate *y = b;
  return (x->degree > y->degree) - (x->degree < y->degree);
}

// The knight makes its move-th jump to (r, c). Complete the tour from there, or return false.
static bool visit(KnightsTour *k, int r, int c, int move) {
  AvGrid *board = k->board;
  k->visited[square(k, r, c)] = true;
  av_grid_set(board, r, c, move);
  if (move == k->n * k->n) {
    av_grid_mark(board, r, c, "path");  // the last square: every square has its number
    return true;
  }
  av_grid_mark(board, r, c, "active");

  // Warnsdorff's rule: look at every free square in reach and count its onward moves.
  Candidate candidates[8];  // in the order of MOVES
  int count = 0;
  for (int m = 0; m < 8; m++) {
    const int dr = MOVES[m][0], dc = MOVES[m][1];
    if (is_free(k, r + dr, c + dc)) {
      const int degree = onward(k, r + dr, c + dc);
      av_grid_set(board, r + dr, c + dc, degree);  // shown on the empty square until the choice is made
      candidates[count++] = (Candidate){degree, r + dr, c + dc};
    }
  }
  // Fewest onward moves first; the sort is stable, so ties keep the order of MOVES.
  av_sort(candidates, count, sizeof candidates[0], fewer_onward);
  for (int i = 0; i < count; i++) {
    av_grid_clear(board, candidates[i].r, candidates[i].c);
  }
  if (count == 0) {
    av_grid_mark(board, r, c, "rejected");  // a dead end before the board is full
  }

  for (int i = 0; i < count; i++) {
    av_grid_mark(board, r, c, "visited");
    if (visit(k, candidates[i].r, candidates[i].c, move + 1)) {
      return true;
    }
    k->backtracks++;  // back here: try the next square in the same order
    av_set(k->t, "backtracks", av_int(k->backtracks));
    av_grid_mark(board, r, c, "active");
  }

  // Every square in reach led to a dead end: take this jump back.
  k->visited[square(k, r, c)] = false;
  av_grid_clear(board, r, c);
  av_grid_mark(board, r, c, "idle");
  return false;
}

// Look for a tour of the board starting at (row, col). The board's cells end up holding the move numbers.
static bool knights_tour(AvGrid *board, AvTracer *t, int row, int col) {
  const int n = av_grid_rows(board);
  KnightsTour tour = {board, t, n, AV_NEW(bool, n * n), 0};
  const bool found = visit(&tour, row, col, 1);
  if (found) {
    av_grid_mark(board, row, col, "path");
  } else {
    av_note(t, "Every order has been tried: there is no tour from this square");
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  const int n = (int)av_get_int(input, "n");
  const char **rows = AV_NEW(const char *, n);
  const char **cols = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    rows[k] = av_format("%d", n - k);
    cols[k] = av_format("%c", (char)('a' + k));
  }
  AvGrid *board = av_table(t, "board", rows, n, cols, n);
  av_legend(t, "active", "Knight");
  av_legend(t, "visited", "Visited");
  av_legend(t, "rejected", "Dead end");
  av_legend(t, "path", "First and last square");
  const AvJson *start = av_get(input, "start");
  knights_tour(board, t, (int)av_at_int(start, 0), (int)av_at_int(start, 1));
}

ALGOVIZ_TOPIC("recursion/knights-tour", run);
