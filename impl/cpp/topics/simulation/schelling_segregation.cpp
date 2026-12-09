// Schelling's segregation model: mild preferences of individuals add up to a sharply divided town.
//
// Agents of two groups live on a grid with some empty cells. An agent is content if at least a given share of its
// occupied neighbours (the up to eight cells around it) belong to its own group, and an agent with no neighbours is
// content. In every round each agent that is not content moves to an empty cell chosen at random. Rounds go on until
// everyone is content or the rounds run out. Even agents who would happily be in a minority end up in large
// single-group neighbourhoods.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int EMPTY = 0;
constexpr int AROUND[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};

using Town = std::vector<std::vector<int>>;

// The mark of each group.
const char* state(int group) { return group == 1 ? "visited" : "active"; }

// How many of the occupied cells around (r, c) hold the same group as (r, c), and how many are occupied.
std::pair<int, int> neighbours(const Town& town, int r, int c) {
  const int n = static_cast<int>(town.size());
  int same = 0;
  int occupied = 0;
  for (const auto& step : AROUND) {
    const int nr = r + step[0];
    const int nc = c + step[1];
    if (nr >= 0 && nr < n && nc >= 0 && nc < n && town[nr][nc] != EMPTY) {
      occupied++;
      if (town[nr][nc] == town[r][c]) same++;
    }
  }
  return {same, occupied};
}

// At least `similar` percent of the agent's neighbours are like it (in whole numbers: no rounding).
bool content(const Town& town, int r, int c, int similar) {
  const auto [same, occupied] = neighbours(town, r, c);
  return same * 100 >= similar * occupied;
}

// The percentage of all agents' neighbours that belong to the agent's own group.
double similarity(const Town& town) {
  const int n = static_cast<int>(town.size());
  int same_total = 0;
  int occupied_total = 0;
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (town[r][c] != EMPTY) {
        const auto [same, occupied] = neighbours(town, r, c);
        same_total += same;
        occupied_total += occupied;
      }
    }
  }
  return occupied_total > 0 ? 100.0 * same_total / occupied_total : 100.0;
}

// Visit the agents in reading order, as they stood when the round began; move each one that is not content to a
// random empty cell. Returns the number of moves.
int one_round(TracedGrid& grid, Town& town, int similar, Prng& prng) {
  const int n = static_cast<int>(town.size());
  std::vector<std::pair<int, int>> agents;
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (town[r][c] != EMPTY) agents.emplace_back(r, c);
    }
  }
  int moves = 0;
  for (const auto& [r, c] : agents) {
    if (content(town, r, c, similar)) continue;
    std::vector<std::pair<int, int>> empties;
    for (int er = 0; er < n; er++) {
      for (int ec = 0; ec < n; ec++) {
        if (town[er][ec] == EMPTY) empties.emplace_back(er, ec);
      }
    }
    const auto [er, ec] = empties[static_cast<std::size_t>(prng.next_int(static_cast<int>(empties.size())))];
    const int group = town[r][c];
    grid.mark(r, c, "target");
    town[er][ec] = group;
    town[r][c] = EMPTY;
    grid.mark(r, c, "idle");
    grid.mark(er, ec, state(group));
    moves++;
  }
  return moves;
}

// Run rounds until nobody moves or `rounds` have passed. Returns the number of rounds that had moves.
int schelling(TracedGrid& grid, TracedPlot& chart, Tracer& t, Town& town, int similar, int rounds, Prng& prng) {
  int agents = 0;
  for (const auto& row : town) {
    for (int cell : row) agents += cell != EMPTY ? 1 : 0;
  }
  chart.add("similar neighbours", 0, similarity(town));
  for (int number = 1; number <= rounds; number++) {
    t.set("round", number);
    const int moves = one_round(grid, town, similar, prng);
    chart.add("similar neighbours", number, similarity(town));
    chart.add("agents moving", number, agents > 0 ? 100.0 * moves / agents : 0.0);
    if (moves == 0) {
      t.note("Every agent is content: nobody moves any more.");
      return number - 1;
    }
  }
  return rounds;
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Blue group");
  t.legend("active", "Orange group");
  t.legend("target", "Not content: moving");
  const int n = static_cast<int>(input["size"].as_int());
  const int blue = static_cast<int>(input["blue"].as_int());
  const int orange = static_cast<int>(input["orange"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  std::vector<int> cells(static_cast<std::size_t>(blue), 1);
  cells.insert(cells.end(), static_cast<std::size_t>(orange), 2);
  cells.insert(cells.end(), static_cast<std::size_t>(n * n - blue - orange), EMPTY);
  prng.shuffle(cells);
  Town town(static_cast<std::size_t>(n));
  for (int r = 0; r < n; r++) {
    town[r].assign(cells.begin() + r * n, cells.begin() + (r + 1) * n);
  }
  Json::Array lines;
  for (int r = 0; r < n; r++) lines.emplace_back(std::string(static_cast<std::size_t>(n), '.'));
  TracedGrid grid = t.grid("town", Json(Json::Object{{"cells", Json(std::move(lines))}}));
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (town[r][c] != EMPTY) grid.mark(r, c, state(town[r][c]));
    }
  }
  TracedPlot chart = t.plot("segregation", {"similar neighbours", "agents moving"}, "round", "percent");
  const int similar = static_cast<int>(input["similar"].as_int());
  t.set("wants alike (%)", similar);
  schelling(grid, chart, t, town, similar, static_cast<int>(input["rounds"].as_int()), prng);
}

ALGOVIZ_TOPIC("simulation/schelling-segregation", run)

}  // namespace
