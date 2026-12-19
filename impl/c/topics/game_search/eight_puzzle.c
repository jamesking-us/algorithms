// The eight puzzle by A*: slide tiles into order, always expanding the board that looks cheapest to finish from.
#include <stdlib.h>

#include "algoviz/topic.h"

typedef struct {
  int v[9];
} Tiles;

static const Tiles kGoal = {{1, 2, 3, 4, 5, 6, 7, 8, 0}};  // 0 is the blank
static const int kRowStep[4] = {-1, 0, 1, 0};              // the blank moves up, right, down, left
static const int kColStep[4] = {0, 1, 0, -1};
enum { kBoards = 362880 };  // 9!, the number of arrangements of the tiles

// A board as one number, its tiles read row by row: 123456780 is the goal.
static int encode(const Tiles *tiles) {
  int code = 0;
  for (int i = 0; i < 9; i++) {
    code = code * 10 + tiles->v[i];
  }
  return code;
}

static Tiles decode(int code) {
  Tiles tiles = {{0}};
  for (int i = 8; i >= 0; i--) {
    tiles.v[i] = code % 10;
    code /= 10;
  }
  return tiles;
}

// The position of a board among all 9! arrangements: C's stand-in for the maps keyed by board.
static int rank_of(int code) {
  const Tiles tiles = decode(code);
  int rank = 0;
  for (int i = 0; i < 9; i++) {
    int smaller = 0;
    for (int j = i + 1; j < 9; j++) {
      if (tiles.v[j] < tiles.v[i]) smaller++;
    }
    rank = rank * (9 - i) + smaller;
  }
  return rank;
}

static int blank_of(const Tiles *tiles) {
  for (int i = 0; i < 9; i++) {
    if (tiles->v[i] == 0) return i;
  }
  return 9;
}

// A slide never changes whether the number of tile pairs out of order is even, and the goal has none.
static bool solvable(const Tiles *tiles) {
  int inversions = 0;
  for (int i = 0; i < 9; i++) {
    for (int j = i + 1; j < 9; j++) {
      if (tiles->v[i] != 0 && tiles->v[j] != 0 && tiles->v[i] > tiles->v[j]) {
        inversions++;
      }
    }
  }
  return inversions % 2 == 0;
}

// How far every tile is from its place, in moves, ignoring that tiles block each other.
static int manhattan(const Tiles *tiles) {
  int total = 0;
  for (int i = 0; i < 9; i++) {
    const int tile = tiles->v[i];
    if (tile != 0) {
      const int home = tile - 1;
      total += abs(i / 3 - home / 3) + abs(i % 3 - home % 3);
    }
  }
  return total;
}

// How many tiles are not in their place: each needs at least one move.
static int misplaced(const Tiles *tiles) {
  int count = 0;
  for (int i = 0; i < 9; i++) {
    if (tiles->v[i] != 0 && tiles->v[i] != kGoal.v[i]) {
      count++;
    }
  }
  return count;
}

typedef struct {
  AvGrid *board;
  bool manhattan;  // the heuristic is "manhattan"
  AvTracer *t;
  Tiles shown;  // the tiles the board on screen holds
} EightPuzzle;

static EightPuzzle new_puzzle(AvGrid *board, const char *heuristic, AvTracer *t) {
  EightPuzzle p = {board, strcmp(heuristic, "manhattan") == 0, t, {{0}}};
  for (int i = 0; i < 9; i++) {
    p.shown.v[i] = av_grid_value(board, i / 3, i % 3);
  }
  return p;
}

static int estimate(const EightPuzzle *p, const Tiles *tiles) {
  return p->manhattan ? manhattan(tiles) : misplaced(tiles);
}

// Put a board on screen, changing only the cells that differ.
static void show(EightPuzzle *p, const Tiles *tiles) {
  for (int i = 0; i < 9; i++) {
    if (tiles->v[i] != p->shown.v[i]) {
      if (tiles->v[i] == 0) {
        av_grid_clear(p->board, i / 3, i % 3);
      } else {
        av_grid_set(p->board, i / 3, i % 3, tiles->v[i]);
      }
      p->shown.v[i] = tiles->v[i];
    }
  }
}

// A*: expand boards in order of moves made so far plus estimated moves still to make.
// Both heuristics never overestimate, so the first time the goal is expanded its path is
// as short as possible. Returns the boards from start to goal, as numbers.
static AvInts search(EightPuzzle *p, const Tiles *start) {
  AvTracer *t = p->t;
  AvPriorityQueue *open = av_priority_queue(t, "open", NULL);
  // Indexed by rank_of(board): the fewest moves known to reach each board (-1 for none yet),
  // the board it was reached from, and whether it has been expanded.
  int *moves = AV_NEW(int, kBoards);
  int *parent = AV_NEW(int, kBoards);
  bool *closed = AV_NEW(bool, kBoards);
  for (int k = 0; k < kBoards; k++) moves[k] = -1;
  moves[rank_of(encode(start))] = 0;
  parent[rank_of(encode(start))] = -1;
  av_priority_queue_push(open, encode(start), estimate(p, start));
  int expanded = 0;
  const int goal = encode(&kGoal);
  while (!av_priority_queue_empty(open)) {
    const int code = av_priority_queue_pop(open);
    const int at = rank_of(code);
    if (closed[at]) {
      continue;  // an older entry for a board already expanded by a shorter way
    }
    closed[at] = true;
    const Tiles tiles = decode(code);
    show(p, &tiles);
    expanded++;
    av_set(t, "moves made", av_int(moves[at]));
    av_set(t, "estimate left", av_int(estimate(p, &tiles)));
    av_set(t, "expanded", av_int(expanded));
    if (code == goal) {
      break;
    }
    const int blank = blank_of(&tiles);
    for (int k = 0; k < 4; k++) {
      const int r = blank / 3 + kRowStep[k];
      const int c = blank % 3 + kColStep[k];
      if (r < 0 || r > 2 || c < 0 || c > 2) {
        continue;
      }
      Tiles child = tiles;
      child.v[blank] = child.v[r * 3 + c];
      child.v[r * 3 + c] = 0;
      const int child_code = encode(&child);
      const int child_at = rank_of(child_code);
      if (closed[child_at]) {
        continue;
      }
      if (moves[child_at] == -1 || moves[at] + 1 < moves[child_at]) {
        moves[child_at] = moves[at] + 1;
        parent[child_at] = code;
        av_priority_queue_push(open, child_code, moves[child_at] + estimate(p, &child));
      }
    }
  }
  AvInts path = {0};
  av_push(&path, goal);
  while (parent[rank_of(av_last(&path))] != -1) {
    const int previous = parent[rank_of(av_last(&path))];
    av_push(&path, previous);
  }
  for (int i = 0, j = path.len - 1; i < j; i++, j--) {
    const int swap = path.items[i];
    path.items[i] = path.items[j];
    path.items[j] = swap;
  }
  av_notef(t, "Solved in %d moves after expanding %d boards. Now the moves from the start", path.len - 1, expanded);
  return path;
}

// Show the solution one slide at a time, marking each tile that moves.
static void replay(EightPuzzle *p, const AvInts *path) {
  AvTracer *t = p->t;
  const Tiles first = decode(path->items[0]);
  show(p, &first);
  av_set(t, "estimate left", av_null());
  av_set(t, "expanded", av_null());
  int landed = -1;
  for (int k = 1; k < path->len; k++) {
    if (landed != -1) {
      av_grid_mark(p->board, landed / 3, landed % 3, "idle");
    }
    const Tiles before = decode(path->items[k - 1]);
    landed = blank_of(&before);  // the tile slides into where the blank was
    av_set(t, "moves made", av_int(k));
    const Tiles tiles = decode(path->items[k]);
    show(p, &tiles);
    av_grid_mark(p->board, landed / 3, landed % 3, "path");
  }
}

// Count, on screen, the pairs of tiles out of order when the board is read row by row,
// marking the tiles that are part of such a pair. Returns the count.
static int show_disorder(AvGrid *board, const Tiles *tiles, AvTracer *t) {
  int pairs = 0;
  av_set(t, "pairs out of order", av_int(pairs));
  bool involved[9] = {false};
  for (int i = 0; i < 9; i++) {
    if (tiles->v[i] == 0) {
      continue;
    }
    av_grid_mark(board, i / 3, i % 3, "active");
    for (int j = i + 1; j < 9; j++) {
      const int other = tiles->v[j];
      if (other != 0 && tiles->v[i] > other) {
        pairs++;
        av_set(t, "pairs out of order", av_int(pairs));
        involved[i] = true;
        involved[j] = true;
        av_grid_mark(board, j / 3, j % 3, "rejected");
      }
    }
    av_grid_mark(board, i / 3, i % 3, involved[i] ? "rejected" : "visited");
  }
  return pairs;
}

static void run(const AvJson *input, AvTracer *t) {
  Tiles tiles = {{0}};
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  const AvJson *rows = av_get(input, "board");
  int i = 0;
  for (int r = 0; r < av_len(rows); r++) {
    const AvJson *row = av_at(rows, r);
    AvJson *cells = av_json_push(values, av_json(av_json_array()));
    for (int c = 0; c < av_len(row); c++) {
      tiles.v[i] = (int)av_at_int(row, c);
      av_json_push(cells, tiles.v[i] != 0 ? av_int(tiles.v[i]) : av_null());
      i++;
    }
  }
  AvGrid *board = av_grid(t, "board", spec);
  if (!solvable(&tiles)) {
    const int pairs = show_disorder(board, &tiles, t);
    const char *counted = pairs == 1 ? "1 pair of tiles is" : av_format("%d pairs of tiles are", pairs);
    av_notef(t,
             "%s out of order, an odd number. Every slide keeps that number odd or even, and the goal has none: "
             "no solution",
             counted);
    return;
  }
  EightPuzzle puzzle = new_puzzle(board, av_get_str(input, "heuristic"), t);
  const AvInts path = search(&puzzle, &tiles);
  replay(&puzzle, &path);
}

ALGOVIZ_TOPIC("game-search/eight-puzzle", run);
