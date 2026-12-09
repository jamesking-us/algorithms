// The eight puzzle by A*: slide tiles into order, always expanding the board that looks cheapest to finish from.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Tiles = std::array<int, 9>;

const Tiles kGoal = {1, 2, 3, 4, 5, 6, 7, 8, 0};  // 0 is the blank
const int kRowStep[4] = {-1, 0, 1, 0};           // the blank moves up, right, down, left
const int kColStep[4] = {0, 1, 0, -1};

// A board as one number, its tiles read row by row: 123456780 is the goal.
int encode(const Tiles& tiles) {
  int code = 0;
  for (int tile : tiles) {
    code = code * 10 + tile;
  }
  return code;
}

Tiles decode(int code) {
  Tiles tiles{};
  for (int i = 8; i >= 0; i--) {
    tiles[static_cast<std::size_t>(i)] = code % 10;
    code /= 10;
  }
  return tiles;
}

int blank_of(const Tiles& tiles) {
  return static_cast<int>(std::find(tiles.begin(), tiles.end(), 0) - tiles.begin());
}

// A slide never changes whether the number of tile pairs out of order is even, and the goal has none.
bool solvable(const Tiles& tiles) {
  int inversions = 0;
  for (std::size_t i = 0; i < 9; i++) {
    for (std::size_t j = i + 1; j < 9; j++) {
      if (tiles[i] != 0 && tiles[j] != 0 && tiles[i] > tiles[j]) {
        inversions++;
      }
    }
  }
  return inversions % 2 == 0;
}

// How far every tile is from its place, in moves, ignoring that tiles block each other.
int manhattan(const Tiles& tiles) {
  int total = 0;
  for (int i = 0; i < 9; i++) {
    int tile = tiles[static_cast<std::size_t>(i)];
    if (tile != 0) {
      int home = tile - 1;
      total += std::abs(i / 3 - home / 3) + std::abs(i % 3 - home % 3);
    }
  }
  return total;
}

// How many tiles are not in their place: each needs at least one move.
int misplaced(const Tiles& tiles) {
  int count = 0;
  for (std::size_t i = 0; i < 9; i++) {
    if (tiles[i] != 0 && tiles[i] != kGoal[i]) {
      count++;
    }
  }
  return count;
}

class EightPuzzle {
 public:
  EightPuzzle(TracedGrid& board, std::string heuristic, Tracer& t)
      : board_(board), heuristic_(std::move(heuristic)), t_(t) {
    for (int i = 0; i < 9; i++) {
      shown_[static_cast<std::size_t>(i)] = board.value(i / 3, i % 3);
    }
  }

  int estimate(const Tiles& tiles) const { return heuristic_ == "manhattan" ? manhattan(tiles) : misplaced(tiles); }

  // Put a board on screen, changing only the cells that differ.
  void show(const Tiles& tiles) {
    for (int i = 0; i < 9; i++) {
      const std::size_t k = static_cast<std::size_t>(i);
      if (tiles[k] != shown_[k]) {
        if (tiles[k] == 0) {
          board_.clear(i / 3, i % 3);
        } else {
          board_.set(i / 3, i % 3, tiles[k]);
        }
        shown_[k] = tiles[k];
      }
    }
  }

  // A*: expand boards in order of moves made so far plus estimated moves still to make.
  // Both heuristics never overestimate, so the first time the goal is expanded its path is
  // as short as possible. Returns the boards from start to goal, as numbers.
  std::vector<int> search(const Tiles& start) {
    TracedPriorityQueue open = t_.priority_queue("open");
    std::map<int, int> moves{{encode(start), 0}};  // the fewest moves known to reach each board
    std::map<int, int> parent{{encode(start), -1}};
    std::set<int> closed;
    open.push(encode(start), estimate(start));
    int expanded = 0;
    const int goal = encode(kGoal);
    while (!open.empty()) {
      int code = open.pop();
      if (closed.count(code) > 0) {
        continue;  // an older entry for a board already expanded by a shorter way
      }
      closed.insert(code);
      Tiles tiles = decode(code);
      show(tiles);
      expanded++;
      t_.set("moves made", moves[code]);
      t_.set("estimate left", estimate(tiles));
      t_.set("expanded", expanded);
      if (code == goal) {
        break;
      }
      int blank = blank_of(tiles);
      for (int k = 0; k < 4; k++) {
        int r = blank / 3 + kRowStep[k];
        int c = blank % 3 + kColStep[k];
        if (r < 0 || r > 2 || c < 0 || c > 2) {
          continue;
        }
        Tiles child = tiles;
        child[static_cast<std::size_t>(blank)] = child[static_cast<std::size_t>(r * 3 + c)];
        child[static_cast<std::size_t>(r * 3 + c)] = 0;
        int child_code = encode(child);
        if (closed.count(child_code) > 0) {
          continue;
        }
        auto known = moves.find(child_code);
        if (known == moves.end() || moves[code] + 1 < known->second) {
          moves[child_code] = moves[code] + 1;
          parent[child_code] = code;
          open.push(child_code, moves[child_code] + estimate(child));
        }
      }
    }
    std::vector<int> path{goal};
    while (parent[path.back()] != -1) {
      path.push_back(parent[path.back()]);
    }
    std::reverse(path.begin(), path.end());
    t_.note("Solved in " + std::to_string(path.size() - 1) + " moves after expanding " + std::to_string(expanded) +
            " boards. Now the moves from the start");
    return path;
  }

  // Show the solution one slide at a time, marking each tile that moves.
  void replay(const std::vector<int>& path) {
    show(decode(path[0]));
    t_.set("estimate left", Json());
    t_.set("expanded", Json());
    int landed = -1;
    for (std::size_t k = 1; k < path.size(); k++) {
      if (landed != -1) {
        board_.mark(landed / 3, landed % 3, "idle");
      }
      landed = blank_of(decode(path[k - 1]));  // the tile slides into where the blank was
      t_.set("moves made", static_cast<int>(k));
      show(decode(path[k]));
      board_.mark(landed / 3, landed % 3, "path");
    }
  }

 private:
  TracedGrid& board_;
  std::string heuristic_;
  Tracer& t_;
  Tiles shown_{};  // the tiles the board on screen holds
};

// Count, on screen, the pairs of tiles out of order when the board is read row by row,
// marking the tiles that are part of such a pair. Returns the count.
int show_disorder(TracedGrid& board, const Tiles& tiles, Tracer& t) {
  int pairs = 0;
  t.set("pairs out of order", pairs);
  std::array<bool, 9> involved{};
  for (int i = 0; i < 9; i++) {
    if (tiles[static_cast<std::size_t>(i)] == 0) {
      continue;
    }
    board.mark(i / 3, i % 3, "active");
    for (int j = i + 1; j < 9; j++) {
      const int other = tiles[static_cast<std::size_t>(j)];
      if (other != 0 && tiles[static_cast<std::size_t>(i)] > other) {
        pairs++;
        t.set("pairs out of order", pairs);
        involved[static_cast<std::size_t>(i)] = true;
        involved[static_cast<std::size_t>(j)] = true;
        board.mark(j / 3, j % 3, "rejected");
      }
    }
    board.mark(i / 3, i % 3, involved[static_cast<std::size_t>(i)] ? "rejected" : "visited");
  }
  return pairs;
}

void run(const Json& input, Tracer& t) {
  Tiles tiles{};
  Json::Array values;
  std::size_t i = 0;
  for (const Json& row : input["board"].as_array()) {
    Json::Array cells;
    for (const Json& tile : row.as_array()) {
      tiles[i] = static_cast<int>(tile.as_int());
      cells.push_back(tiles[i] != 0 ? Json(tiles[i]) : Json());
      i++;
    }
    values.emplace_back(std::move(cells));
  }
  TracedGrid board = t.grid("board", Json(Json::Object{{"values", Json(std::move(values))}}));
  if (!solvable(tiles)) {
    int pairs = show_disorder(board, tiles, t);
    std::string counted = pairs == 1 ? "1 pair of tiles is" : std::to_string(pairs) + " pairs of tiles are";
    t.note(counted + " out of order, an odd number. Every slide keeps that number odd or even, and the goal has none: "
                     "no solution");
    return;
  }
  EightPuzzle puzzle(board, input["heuristic"].as_string(), t);
  std::vector<int> path = puzzle.search(tiles);
  puzzle.replay(path);
}

ALGOVIZ_TOPIC("game-search/eight-puzzle", run)

}  // namespace
