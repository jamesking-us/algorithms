// Abelian sandpile: drop grains one at a time; a cell holding four or more topples, one grain to each neighbour.
//
// A toppling can push neighbours to four in turn, so one grain may set off an avalanche. Grains
// pushed over the edge of the grid are lost, which is why every avalanche ends. The pile it settles
// into does not depend on the order in which unstable cells topple: that is what "abelian" means.
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Heights = std::vector<std::vector<int>>;

const char* const SHADES[4] = {"idle", "tree", "done", "frontier"};  // 0, 1, 2 and 3 grains; four or more is unstable
const int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

const char* shade(int height) { return height < 4 ? SHADES[height] : "path"; }

// Write a cell's new height, coloured by how many grains it holds.
void place(TracedGrid& pile, int r, int c, int height) {
  pile.set(r, c, height);
  pile.mark(r, c, shade(height));
}

// Drop one grain on (r, c) and topple until no cell holds four. Returns the topplings and the grains lost.
std::pair<int, int> add_grain(TracedGrid& pile, TracedQueue& unstable, int r, int c) {
  int height = pile.value(r, c) + 1;
  place(pile, r, c, height);
  if (height == 4) {
    unstable.push(pile.cell(r, c));
  }
  int topplings = 0;
  int lost = 0;
  while (!unstable.empty()) {
    const int cell = unstable.pop();
    r = pile.row(cell);
    c = pile.col(cell);
    height = pile.value(r, c) - 4;
    place(pile, r, c, height);
    topplings++;
    for (const auto& step : STEPS) {
      const int nr = r + step[0];
      const int nc = c + step[1];
      if (nr < 0 || nr >= pile.rows() || nc < 0 || nc >= pile.cols()) {
        lost++;  // over the edge: this grain leaves the pile
        continue;
      }
      const int grown = pile.value(nr, nc) + 1;
      place(pile, nr, nc, grown);
      if (grown == 4) {
        unstable.push(pile.cell(nr, nc));
      }
    }
    if (height >= 4) {
      unstable.push(cell);  // it still holds four or more: it topples again later
    }
  }
  return {topplings, lost};
}

Heights heights(const TracedGrid& pile) {
  Heights out(static_cast<std::size_t>(pile.rows()), std::vector<int>(static_cast<std::size_t>(pile.cols())));
  for (int r = 0; r < pile.rows(); r++) {
    for (int c = 0; c < pile.cols(); c++) {
      out[r][c] = pile.value(r, c);
    }
  }
  return out;
}

// Drop `grains` grains, at the centre or, given a Prng, on random cells. Returns the grains lost.
//
// The first `detailed` grains are shown toppling by toppling. After that the pile is shown
// every `show_every` grains: only the cells that changed are redrawn.
int sandpile(TracedGrid& pile, TracedQueue& unstable, TracedPlot& chart, Tracer& t, int grains, Prng* prng,
             int detailed, int show_every) {
  for (int r = 0; r < pile.rows(); r++) {
    for (int c = 0; c < pile.cols(); c++) {
      if (pile.value(r, c) > 0) {
        pile.mark(r, c, shade(pile.value(r, c)));
      }
    }
  }
  Heights shown;  // what the picture shows while recording is paused
  std::vector<std::pair<int, int>> avalanches;  // (grain, topplings), charted when the pile is next shown
  int lost = 0;
  for (int grain = 1; grain <= grains; grain++) {
    if (grain == detailed + 1) {
      t.note("Skipping ahead: from here on the pile is shown every " + std::to_string(show_every) + " grains.");
      shown = heights(pile);
      t.pause();
    }
    int r = pile.rows() / 2;
    int c = pile.cols() / 2;
    if (prng != nullptr) {
      r = prng->next_int(pile.rows());
      c = prng->next_int(pile.cols());
    }
    const auto [topplings, fallen] = add_grain(pile, unstable, r, c);
    lost += fallen;
    if (topplings > 0) {
      avalanches.emplace_back(grain, topplings);
    }
    if (grain > detailed) {
      if (grain % show_every != 0 && grain != grains) {
        continue;
      }
      t.resume();
      for (int rr = 0; rr < pile.rows(); rr++) {
        for (int cc = 0; cc < pile.cols(); cc++) {
          if (pile.value(rr, cc) != shown[rr][cc]) {
            place(pile, rr, cc, pile.value(rr, cc));
          }
        }
      }
      shown = heights(pile);
    }
    for (const auto& [when, size] : avalanches) {
      chart.add("topplings", when, size);
    }
    avalanches.clear();
    t.set("grains dropped", grain);
    t.set("topplings", topplings);
    t.set("grains lost", lost);
    if (grain > detailed) {
      t.pause();
    }
  }
  t.resume();
  return lost;
}

void run(const Json& input, Tracer& t) {
  t.legend("tree", "1 grain");
  t.legend("done", "2 grains");
  t.legend("frontier", "3 grains");
  t.legend("path", "Unstable: 4 or more");
  const int n = static_cast<int>(input["size"].as_int());
  std::optional<Prng> prng;
  if (input.contains("seed")) {
    prng.emplace(static_cast<std::uint64_t>(input["seed"].as_int()));
  }
  Json::Array start;
  const bool random_start = input.contains("start") && input["start"].as_string() == "random";
  for (int r = 0; r < n; r++) {
    std::vector<int> row;
    for (int c = 0; c < n; c++) {
      row.push_back(random_start ? prng->next_int(4) : 0);
    }
    start.emplace_back(row);
  }
  TracedGrid pile = t.grid("pile", Json(Json::Object{{"values", Json(std::move(start))}}));
  TracedQueue unstable = t.queue("unstable", "pile");
  TracedPlot chart = t.plot("avalanches", {"topplings"}, "grain", "topplings");
  const bool random_drops = input["drop"].as_string() == "random";
  sandpile(pile, unstable, chart, t, static_cast<int>(input["grains"].as_int()), random_drops ? &*prng : nullptr,
           static_cast<int>(input["detailed"].as_int()), static_cast<int>(input["show_every"].as_int()));
}

ALGOVIZ_TOPIC("simulation/abelian-sandpile", run)

}  // namespace
