// Conway's Game of Life: every cell lives or dies by counting its eight neighbours, all at once.
//
// A live cell with two or three live neighbours survives; a dead cell with exactly three comes
// alive; every other cell is dead in the next generation. Each generation is computed from a copy
// of the one before, so no cell sees a neighbour that has already changed.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Board = std::vector<std::vector<bool>>;

const int OFFSETS[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};

// How many of the eight cells around (r, c) are alive. With `wrap` the board is a torus.
int live_neighbours(const Board& alive, int r, int c, bool wrap) {
  const int rows = static_cast<int>(alive.size());
  const int cols = static_cast<int>(alive[0].size());
  int count = 0;
  for (const auto& offset : OFFSETS) {
    int nr = r + offset[0];
    int nc = c + offset[1];
    if (wrap) {
      nr = (nr + rows) % rows;
      nc = (nc + cols) % cols;
    } else if (nr < 0 || nr >= rows || nc < 0 || nc >= cols) {
      continue;  // off the edge of a bounded board: always dead
    }
    if (alive[nr][nc]) {
      count++;
    }
  }
  return count;
}

// One generation. Returns the new board; `alive` is the old one and is only read.
Board step(TracedGrid& board, const Board& alive, bool wrap) {
  const int rows = static_cast<int>(alive.size());
  const int cols = static_cast<int>(alive[0].size());
  Board after(rows, std::vector<bool>(cols, false));
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      const int n = live_neighbours(alive, r, c, wrap);
      after[r][c] = n == 3 || (alive[r][c] && n == 2);
      if (after[r][c] && !alive[r][c]) {
        board.mark(r, c, "frontier");  // will be born
      } else if (alive[r][c] && !after[r][c]) {
        board.mark(r, c, "rejected");  // will die
      }
    }
  }
  // Only now, with every decision taken, does the board change.
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      if (after[r][c] && !alive[r][c]) {
        board.mark(r, c, "done");
      } else if (alive[r][c] && !after[r][c]) {
        board.mark(r, c, "idle");
      }
    }
  }
  return after;
}

int population(const Board& alive) {
  int count = 0;
  for (const auto& row : alive) {
    for (bool live : row) {
      if (live) {
        count++;
      }
    }
  }
  return count;
}

// Run until `generations` have passed or the board stops changing. Returns the generation reached.
int game_of_life(TracedGrid& board, TracedPlot& chart, Tracer& t, Board alive, bool wrap, int generations) {
  for (int r = 0; r < board.rows(); r++) {
    for (int c = 0; c < board.cols(); c++) {
      if (alive[r][c]) {
        board.mark(r, c, "done");
      }
    }
  }
  int generation = 0;
  t.set("generation", generation);
  t.set("population", population(alive));
  chart.add("population", generation, population(alive));
  while (generation < generations) {
    Board after = step(board, alive, wrap);
    generation++;
    t.set("generation", generation);
    t.set("population", population(after));
    chart.add("population", generation, population(after));
    if (after == alive) {
      t.note("Nothing changed: the board has settled into a still life.");
      return generation;
    }
    alive = after;
  }
  return generation;
}

// The cells drawn as O in the input, or, given a seed, a random soup in which each cell is alive with the given chance.
Board starting_board(const Json& input, int rows, int cols) {
  Board alive(rows, std::vector<bool>(cols, false));
  if (input.contains("seed")) {
    Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
    const int percent = static_cast<int>(input["percent"].as_int());
    for (int r = 0; r < rows; r++) {
      for (int c = 0; c < cols; c++) {
        alive[r][c] = prng.next_int(100) < percent;
      }
    }
    return alive;
  }
  for (int r = 0; r < rows; r++) {
    const std::string& line = input["board"]["cells"][r].as_string();
    for (int c = 0; c < cols; c++) {
      alive[r][c] = line[static_cast<std::size_t>(c)] == 'O';
    }
  }
  return alive;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Alive");
  t.legend("frontier", "Being born");
  t.legend("rejected", "Dying");
  TracedGrid board = t.grid("board", input["board"]);
  TracedPlot chart = t.plot("population", {"population"}, "generation", "cells alive");
  Board alive = starting_board(input, board.rows(), board.cols());
  game_of_life(board, chart, t, alive, input["wrap"].as_bool(), static_cast<int>(input["generations"].as_int()));
}

ALGOVIZ_TOPIC("simulation/game-of-life", run)

}  // namespace
