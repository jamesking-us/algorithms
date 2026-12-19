// Maze generation: carve a perfect maze out of solid rock, by random depth-first search or by Prim's algorithm.
//
// Rooms are the cells on odd rows and odd columns. The cell between two neighbouring rooms is
// the wall that separates them, and carving it joins the two rooms. Every other cell stays rock.
#include "algoviz/topic.h"

// The rooms above, right of, below and left of this one: two cells away, inside the border.
static int rooms_next_to(const AvGrid *maze, int room, int rooms[4]) {
  const int r = av_grid_row(maze, room);
  const int c = av_grid_col(maze, room);
  const int steps[4][2] = {{r - 2, c}, {r, c + 2}, {r + 2, c}, {r, c - 2}};
  int count = 0;
  for (int k = 0; k < 4; k++) {
    int nr = steps[k][0];
    int nc = steps[k][1];
    if (0 < nr && nr < av_grid_rows(maze) - 1 && 0 < nc && nc < av_grid_cols(maze) - 1) {
      rooms[count++] = av_grid_cell(maze, nr, nc);
    }
  }
  return count;
}

// The cell halfway between two neighbouring rooms.
static int wall_between(int a, int b) {
  return (a + b) / 2;
}

// Random depth-first search: dig into a random unvisited neighbour; at a dead end, back up.
// Returns, for every cell, whether it has been carved open.
static bool *carve_by_backtracking(AvGrid *maze, AvTracer *t, AvPrng *prng) {
  bool *open_cell = AV_NEW(bool, av_grid_size(maze));
  AvStack *stack = av_stack(t, "stack", "maze");
  const int start = av_grid_cell(maze, 1, 1);
  open_cell[start] = true;
  av_grid_mark_cell(maze, start, "frontier");
  av_stack_push(stack, start);

  while (!av_stack_empty(stack)) {
    int room = av_stack_top(stack);
    int next[4];
    int count = rooms_next_to(maze, room, next);
    int unvisited[4];
    int open_count = 0;
    for (int k = 0; k < count; k++) {
      if (!open_cell[next[k]]) {
        unvisited[open_count++] = next[k];
      }
    }
    if (open_count > 0) {
      int other = unvisited[av_prng_next_int(prng, open_count)];
      int wall = wall_between(room, other);
      open_cell[wall] = true;
      av_grid_mark_cell(maze, wall, "frontier");
      open_cell[other] = true;
      av_grid_mark_cell(maze, other, "frontier");
      av_stack_push(stack, other);
    } else {
      av_stack_pop(stack);  // a dead end: nothing new to reach from here
      av_grid_mark_cell(maze, room, "visited");
      if (!av_stack_empty(stack)) {
        av_grid_mark_cell(maze, wall_between(room, av_stack_top(stack)), "visited");
      }
    }
  }
  return open_cell;
}

typedef struct {
  int wall;
  int room;  // the room behind the wall
} Candidate;
typedef AV_VEC(Candidate) Candidates;

// Prim: take a room into the maze, and note each wall that now separates the maze from rock.
static void add_room(AvGrid *maze, int room, bool *open_cell, Candidates *candidates) {
  open_cell[room] = true;
  av_grid_mark_cell(maze, room, "visited");
  int next[4];
  int count = rooms_next_to(maze, room, next);
  for (int k = 0; k < count; k++) {
    int other = next[k];
    if (!open_cell[other]) {
      int wall = wall_between(room, other);
      av_grid_mark_cell(maze, wall, "frontier");
      av_push(candidates, (Candidate){wall, other});
    }
  }
}

// Randomised Prim: keep every wall between the maze and the rock outside it, and open a random one.
// Returns, for every cell, whether it has been carved open.
static bool *carve_by_prim(AvGrid *maze, AvPrng *prng) {
  bool *open_cell = AV_NEW(bool, av_grid_size(maze));
  Candidates candidates = {0};  // every wall on the edge of the maze

  add_room(maze, av_grid_cell(maze, 1, 1), open_cell, &candidates);
  while (candidates.len > 0) {
    int k = av_prng_next_int(prng, candidates.len);
    Candidate chosen = candidates.items[k];
    candidates.items[k] = av_last(&candidates);  // remove entry k: move the last one into its place
    candidates.len--;
    if (open_cell[chosen.room]) {
      av_grid_mark_cell(maze, chosen.wall, "rejected");  // the room behind it has joined since: opening this would make a loop
    } else {
      open_cell[chosen.wall] = true;
      av_grid_mark_cell(maze, chosen.wall, "visited");
      add_room(maze, chosen.room, open_cell, &candidates);
    }
  }
  return open_cell;
}

// Rooms with exactly one way out.
static int count_dead_ends(const AvGrid *maze, const bool *open_cell) {
  int dead_ends = 0;
  for (int r = 1; r < av_grid_rows(maze) - 1; r += 2) {
    for (int c = 1; c < av_grid_cols(maze) - 1; c += 2) {
      int exits = 0;
      const int walls[4] = {av_grid_cell(maze, r - 1, c), av_grid_cell(maze, r, c + 1), av_grid_cell(maze, r + 1, c),
                            av_grid_cell(maze, r, c - 1)};
      for (int k = 0; k < 4; k++) {
        if (open_cell[walls[k]]) {
          exits++;
        }
      }
      if (exits == 1) {
        dead_ends++;
      }
    }
  }
  return dead_ends;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *maze = av_grid(t, "maze", av_get(input, "grid"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  bool *open_cell = strcmp(av_get_str(input, "algorithm"), "prim") == 0 ? carve_by_prim(maze, &prng)
                                                                         : carve_by_backtracking(maze, t, &prng);
  const int rooms = (av_grid_rows(maze) / 2) * (av_grid_cols(maze) / 2);
  av_set(t, "rooms", av_int(rooms));
  int opened = 0;
  for (int cell = 0; cell < av_grid_size(maze); cell++) {
    if (open_cell[cell]) opened++;
  }
  av_set(t, "walls opened", av_int(opened - rooms));
  av_set(t, "dead ends", av_int(count_dead_ends(maze, open_cell)));
}

ALGOVIZ_TOPIC("graphs/maze-generation", run);
