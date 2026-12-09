// Wave function collapse: fill a grid with tiles so that every pair of neighbours is allowed by the rules.
//
// Every cell starts with every tile possible; the grid shows how many are left. Repeatedly collapse the
// undecided cell with the fewest possibilities (ties broken at random) to one tile, chosen at random in
// proportion to the tile weights, then propagate: a neighbour keeps only the tiles that some remaining tile of
// the changed cell allows next to it, and every cell that loses a tile passes the change on. If a cell is left
// with no tile at all, that is a contradiction: start again.
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> TILE_STATES = {"tree", "frontier", "done", "rejected", "pivot", "visited"};
const int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

using Options = std::vector<std::vector<int>>;  // one bit per tile still possible in each cell

// The number of tiles in a set of options.
int count(int options) {
  int k = 0;
  while (options != 0) {
    k += options & 1;
    options >>= 1;
  }
  return k;
}

// The highest tile in a set of options: the only one, for a decided cell.
int highest(int options) {
  int tile = -1;
  while (options != 0) {
    tile++;
    options >>= 1;
  }
  return tile;
}

// One of the options, at random in proportion to its weight.
int choose(int options, const std::vector<int>& weights, Prng& prng) {
  int total = 0;
  for (int tile = 0; tile < static_cast<int>(weights.size()); tile++) {
    if ((options >> tile & 1) != 0) {
      total += weights[tile];
    }
  }
  int x = prng.next_int(total);
  for (int tile = 0; tile < static_cast<int>(weights.size()); tile++) {
    if ((options >> tile & 1) != 0) {
      if (x < weights[tile]) {
        return tile;
      }
      x -= weights[tile];
    }
  }
  throw std::logic_error("unreachable");
}

// An undecided cell with the fewest options, at random among the ties; nothing when every cell is decided.
std::optional<std::pair<int, int>> lowest(const Options& possible, Prng& prng) {
  int best = 0;
  std::vector<std::pair<int, int>> ties;
  for (int r = 0; r < static_cast<int>(possible.size()); r++) {
    for (int c = 0; c < static_cast<int>(possible[r].size()); c++) {
      const int k = count(possible[r][c]);
      if (k > 1 && (ties.empty() || k < best)) {
        best = k;
        ties = {{r, c}};
      } else if (k > 1 && k == best) {
        ties.emplace_back(r, c);
      }
    }
  }
  if (ties.empty()) {
    return std::nullopt;
  }
  return ties[prng.next_int(static_cast<int>(ties.size()))];
}

// Write the number of options; a decided cell takes its tile's colour, an empty one the contradiction's.
void show(TracedGrid& world, int r, int c, int options) {
  const int k = count(options);
  world.set(r, c, k);
  if (k == 1) {
    world.mark(r, c, TILE_STATES[highest(options)]);
  } else if (k == 0) {
    world.mark(r, c, "path");
  }
}

// Spread the change at (r, c) to its neighbours, and theirs. False on a contradiction.
bool propagate(TracedGrid& world, Options& possible, const std::vector<int>& allowed, int r, int c) {
  std::vector<std::pair<int, int>> stack{{r, c}};
  while (!stack.empty()) {
    std::tie(r, c) = stack.back();
    stack.pop_back();
    int support = 0;  // every tile that some remaining tile of (r, c) allows next to it
    for (int tile = 0; tile < static_cast<int>(allowed.size()); tile++) {
      if ((possible[r][c] >> tile & 1) != 0) {
        support |= allowed[tile];
      }
    }
    for (const auto& step : STEPS) {
      const int rr = r + step[0];
      const int cc = c + step[1];
      if (0 <= rr && rr < world.rows() && 0 <= cc && cc < world.cols()) {
        const int narrowed = possible[rr][cc] & support;
        if (narrowed != possible[rr][cc]) {
          possible[rr][cc] = narrowed;
          show(world, rr, cc, narrowed);
          if (narrowed == 0) {
            return false;
          }
          stack.emplace_back(rr, cc);
        }
      }
    }
  }
  return true;
}

// Fill the grid; start over after a contradiction. Returns the tile of every cell.
Options wave_function_collapse(TracedGrid& world, Tracer& t, const std::vector<int>& allowed,
                               const std::vector<int>& weights, Prng& prng) {
  const int tiles = static_cast<int>(weights.size());
  const int full = (1 << tiles) - 1;
  Options possible(static_cast<std::size_t>(world.rows()), std::vector<int>(world.cols(), full));
  int attempt = 1;
  t.set("attempt", attempt);
  while (true) {
    const auto cell = lowest(possible, prng);
    if (!cell) {
      Options result = possible;
      for (auto& row : result) {
        for (int& options : row) {
          options = highest(options);
        }
      }
      return result;
    }
    const auto [r, c] = *cell;
    world.mark(r, c, "active");
    possible[r][c] = 1 << choose(possible[r][c], weights, prng);
    show(world, r, c, possible[r][c]);
    if (!propagate(world, possible, allowed, r, c)) {
      t.note("Contradiction: a cell has no tile left. Wave function collapse does not backtrack: clear the grid "
             "and start again.");
      for (int rr = 0; rr < world.rows(); rr++) {
        for (int cc = 0; cc < world.cols(); cc++) {
          if (possible[rr][cc] != full) {
            world.set(rr, cc, tiles);
            world.mark(rr, cc, "idle");
            possible[rr][cc] = full;
          }
        }
      }
      attempt++;
      t.set("attempt", attempt);
    }
  }
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> tiles;
  std::map<std::string, int> index;
  for (const Json& name : input["tiles"].as_array()) {
    index[name.as_string()] = static_cast<int>(tiles.size());
    tiles.push_back(name.as_string());
  }
  const int n = static_cast<int>(tiles.size());
  std::vector<int> allowed(static_cast<std::size_t>(n), 0);  // allowed[a]: the tiles that may sit next to a
  for (const Json& pair : input["neighbours"].as_array()) {
    const int a = index.at(pair[0].as_string());
    const int b = index.at(pair[1].as_string());
    allowed[a] |= 1 << b;
    allowed[b] |= 1 << a;
  }
  t.legend("active", "Collapsing");
  for (int k = 0; k < n; k++) {
    std::string name = tiles[k];
    if (!name.empty() && 'a' <= name[0] && name[0] <= 'z') {
      name[0] = static_cast<char>(name[0] - 'a' + 'A');
    }
    t.legend(TILE_STATES[k], name);
  }
  t.legend("path", "Contradiction: no tile fits");
  Json::Array rules;
  Json::Array labels;
  for (int a = 0; a < n; a++) {
    std::vector<int> row;
    for (int b = 0; b < n; b++) {
      row.push_back(allowed[a] >> b & 1);
    }
    rules.emplace_back(row);
    labels.emplace_back(tiles[a]);
  }
  // 1: the two tiles may be neighbours
  t.grid("rules", Json(Json::Object{{"values", Json(rules)}, {"row_labels", Json(labels)}, {"col_labels", Json(labels)}}));
  const int rows = static_cast<int>(input["rows"].as_int());
  const int cols = static_cast<int>(input["cols"].as_int());
  Json::Array values;
  for (int r = 0; r < rows; r++) {
    values.emplace_back(std::vector<int>(static_cast<std::size_t>(cols), n));
  }
  TracedGrid world = t.grid("world", Json(Json::Object{{"values", Json(std::move(values))}}));
  std::vector<int> weights;
  for (const Json& w : input["weights"].as_array()) {
    weights.push_back(static_cast<int>(w.as_int()));
  }
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  wave_function_collapse(world, t, allowed, weights, prng);
}

ALGOVIZ_TOPIC("simulation/wave-function-collapse", run)

}  // namespace
