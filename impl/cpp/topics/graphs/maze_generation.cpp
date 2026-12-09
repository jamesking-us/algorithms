// Maze generation: carve a perfect maze out of solid rock, by random depth-first search or by Prim's algorithm.
//
// Rooms are the cells on odd rows and odd columns. The cell between two neighbouring rooms is
// the wall that separates them, and carving it joins the two rooms. Every other cell stays rock.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The rooms above, right of, below and left of this one: two cells away, inside the border.
std::vector<int> rooms_next_to(const TracedGrid& maze, int room) {
  const int r = maze.row(room);
  const int c = maze.col(room);
  const std::pair<int, int> steps[] = {{r - 2, c}, {r, c + 2}, {r + 2, c}, {r, c - 2}};
  std::vector<int> rooms;
  for (const auto& [nr, nc] : steps) {
    if (0 < nr && nr < maze.rows() - 1 && 0 < nc && nc < maze.cols() - 1) {
      rooms.push_back(maze.cell(nr, nc));
    }
  }
  return rooms;
}

// The cell halfway between two neighbouring rooms.
int wall_between(int a, int b) {
  return (a + b) / 2;
}

// Random depth-first search: dig into a random unvisited neighbour; at a dead end, back up.
// Returns, for every cell, whether it has been carved open.
std::vector<bool> carve_by_backtracking(TracedGrid& maze, Tracer& t, Prng& prng) {
  std::vector<bool> open_cell(maze.size(), false);
  TracedStack stack = t.stack("stack", "maze");
  const int start = maze.cell(1, 1);
  open_cell[start] = true;
  maze.mark_cell(start, "frontier");
  stack.push(start);

  while (!stack.empty()) {
    int room = stack.top();
    std::vector<int> unvisited;
    for (int other : rooms_next_to(maze, room)) {
      if (!open_cell[other]) {
        unvisited.push_back(other);
      }
    }
    if (!unvisited.empty()) {
      int other = unvisited[prng.next_int(static_cast<int>(unvisited.size()))];
      int wall = wall_between(room, other);
      open_cell[wall] = true;
      maze.mark_cell(wall, "frontier");
      open_cell[other] = true;
      maze.mark_cell(other, "frontier");
      stack.push(other);
    } else {
      stack.pop();  // a dead end: nothing new to reach from here
      maze.mark_cell(room, "visited");
      if (!stack.empty()) {
        maze.mark_cell(wall_between(room, stack.top()), "visited");
      }
    }
  }
  return open_cell;
}

struct Candidate {
  int wall;
  int room;  // the room behind the wall
};

// Prim: take a room into the maze, and note each wall that now separates the maze from rock.
void add_room(TracedGrid& maze, int room, std::vector<bool>& open_cell, std::vector<Candidate>& candidates) {
  open_cell[room] = true;
  maze.mark_cell(room, "visited");
  for (int other : rooms_next_to(maze, room)) {
    if (!open_cell[other]) {
      int wall = wall_between(room, other);
      maze.mark_cell(wall, "frontier");
      candidates.push_back({wall, other});
    }
  }
}

// Randomised Prim: keep every wall between the maze and the rock outside it, and open a random one.
// Returns, for every cell, whether it has been carved open.
std::vector<bool> carve_by_prim(TracedGrid& maze, Prng& prng) {
  std::vector<bool> open_cell(maze.size(), false);
  std::vector<Candidate> candidates;  // every wall on the edge of the maze

  add_room(maze, maze.cell(1, 1), open_cell, candidates);
  while (!candidates.empty()) {
    int k = prng.next_int(static_cast<int>(candidates.size()));
    Candidate chosen = candidates[k];
    candidates[k] = candidates.back();  // remove entry k: move the last one into its place
    candidates.pop_back();
    if (open_cell[chosen.room]) {
      maze.mark_cell(chosen.wall, "rejected");  // the room behind it has joined since: opening this would make a loop
    } else {
      open_cell[chosen.wall] = true;
      maze.mark_cell(chosen.wall, "visited");
      add_room(maze, chosen.room, open_cell, candidates);
    }
  }
  return open_cell;
}

// Rooms with exactly one way out.
int count_dead_ends(const TracedGrid& maze, const std::vector<bool>& open_cell) {
  int dead_ends = 0;
  for (int r = 1; r < maze.rows() - 1; r += 2) {
    for (int c = 1; c < maze.cols() - 1; c += 2) {
      int exits = 0;
      for (int wall : {maze.cell(r - 1, c), maze.cell(r, c + 1), maze.cell(r + 1, c), maze.cell(r, c - 1)}) {
        if (open_cell[wall]) {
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

void run(const Json& input, Tracer& t) {
  TracedGrid maze = t.grid("maze", input["grid"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  std::vector<bool> open_cell = input["algorithm"].as_string() == "prim" ? carve_by_prim(maze, prng)
                                                                           : carve_by_backtracking(maze, t, prng);
  const int rooms = (maze.rows() / 2) * (maze.cols() / 2);
  t.set("rooms", rooms);
  t.set("walls opened", static_cast<int>(std::count(open_cell.begin(), open_cell.end(), true)) - rooms);
  t.set("dead ends", count_dead_ends(maze, open_cell));
}

ALGOVIZ_TOPIC("graphs/maze-generation", run)

}  // namespace
