// Diffusion-limited aggregation: random walkers that stick to a growing cluster build a branching tree.
//
// Start with a seed. Release a walker at a random cell on the edge of the grid and let it step to a random
// neighbouring cell until it lands next to the cluster; there it sticks (with some probability; otherwise it
// walks on) and becomes part of the cluster. A walker that steps off the grid is lost. Tips of the cluster catch
// walkers before they can reach the fjords between the branches, so the tips grow fastest.
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Cell = std::pair<int, int>;
using Cluster = std::vector<std::vector<bool>>;

const int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

// The cells on the edge of the grid, clockwise from the top left corner.
std::vector<Cell> border(int rows, int cols) {
  std::vector<Cell> cells;
  for (int c = 0; c < cols; c++) cells.emplace_back(0, c);
  for (int r = 1; r < rows; r++) cells.emplace_back(r, cols - 1);
  if (rows > 1) {
    for (int c = cols - 2; c >= 0; c--) cells.emplace_back(rows - 1, c);
  }
  if (cols > 1) {
    for (int r = rows - 2; r > 0; r--) cells.emplace_back(r, 0);
  }
  return cells;
}

// Whether a cell next to (r, c) belongs to the cluster.
bool touches(const Cluster& stuck, int r, int c) {
  for (const auto& step : STEPS) {
    const int rr = r + step[0];
    const int cc = c + step[1];
    if (0 <= rr && rr < static_cast<int>(stuck.size()) && 0 <= cc && cc < static_cast<int>(stuck[0].size()) &&
        stuck[rr][cc]) {
      return true;
    }
  }
  return false;
}

// Follow one walker from `start`. Returns where it stuck and the steps it took, or nothing if it was lost.
std::optional<std::tuple<int, int, int>> walk(TracedGrid& grid, const Cluster& stuck, Cell start, double stickiness,
                                              Prng& prng) {
  auto [r, c] = start;
  int steps = 0;
  grid.mark(r, c, "active");
  while (true) {
    if (touches(stuck, r, c) && (stickiness >= 1.0 || prng.next_double() < stickiness)) {
      return std::make_tuple(r, c, steps);
    }
    const auto& step = STEPS[prng.next_int(4)];
    steps++;
    const int rr = r + step[0];
    const int cc = c + step[1];
    if (0 <= rr && rr < grid.rows() && 0 <= cc && cc < grid.cols() && stuck[rr][cc]) {
      continue;  // the cluster is solid: the walker stays where it is
    }
    grid.mark(r, c, "idle");
    r = rr;
    c = cc;
    if (!(0 <= r && r < grid.rows() && 0 <= c && c < grid.cols())) {
      return std::nullopt;
    }
    grid.mark(r, c, "active");
  }
}

// Grow the cluster from the seeds, releasing walkers from random cells of `release`, until `particles` walkers
// have stuck or one sticks on a release cell. Only the first `detailed` walkers are followed step by step; after
// that only where each one sticks is shown.
Cluster aggregate(TracedGrid& grid, Tracer& t, const std::vector<Cell>& seeds, const std::vector<Cell>& release,
                  int particles, double stickiness, int detailed, Prng& prng) {
  Cluster stuck(static_cast<std::size_t>(grid.rows()), std::vector<bool>(grid.cols(), false));
  for (const auto& [r, c] : seeds) {
    stuck[r][c] = true;
    grid.mark(r, c, "pivot");
  }
  int released = 0;
  int count = 0;
  while (count < particles) {
    if (released == detailed) {
      t.note("From here on only where each walker sticks is shown; the walks themselves are skipped.");
    }
    if (released >= detailed) {
      t.pause();
    }
    released++;
    const Cell start = release[prng.next_int(static_cast<int>(release.size()))];
    const auto end = walk(grid, stuck, start, stickiness, prng);
    if (!end) {  // lost off the edge
      t.set("walkers released", released);  // not shown while paused
      t.resume();
      continue;
    }
    t.resume();
    t.set("walkers released", released);
    const auto [r, c, steps] = *end;
    stuck[r][c] = true;
    count++;
    grid.set(r, c, count);
    grid.mark(r, c, "done");
    t.set("stuck", count);
    t.set("steps", steps);
    if (std::find(release.begin(), release.end(), Cell{r, c}) != release.end()) {
      t.note("The cluster has reached the cells where walkers start: from now on they would stick at once. Stop.");
      break;
    }
  }
  return stuck;
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Seed");
  t.legend("done", "Stuck: part of the cluster");
  t.legend("active", "Walker");
  const int rows = static_cast<int>(input["rows"].as_int());
  const int cols = static_cast<int>(input["cols"].as_int());
  Json::Array cells;
  for (int r = 0; r < rows; r++) {
    cells.emplace_back(std::string(static_cast<std::size_t>(cols), '.'));
  }
  TracedGrid grid = t.grid("world", Json(Json::Object{{"cells", Json(std::move(cells))}}));
  std::vector<Cell> seeds;
  std::vector<Cell> release;
  if (input["seed"].as_string() == "centre") {  // walkers start anywhere on the edge
    seeds.emplace_back(rows / 2, cols / 2);
    release = border(rows, cols);
  } else {  // the bottom row, like frost growing on a window ledge; walkers start on the top row
    for (int c = 0; c < cols; c++) {
      seeds.emplace_back(rows - 1, c);
      release.emplace_back(0, c);
    }
  }
  Prng prng(static_cast<std::uint64_t>(input["random"].as_int()));
  aggregate(grid, t, seeds, release, static_cast<int>(input["particles"].as_int()), input["stickiness"].as_double(),
            static_cast<int>(input["detailed"].as_int()), prng);
}

ALGOVIZ_TOPIC("simulation/diffusion-limited-aggregation", run)

}  // namespace
