// The SIR epidemic model, twice: people on a grid who meet four others a day, and the differential equations.
//
// Everyone is susceptible (S), infected (I) or recovered (R). On the grid, each day every infected person meets four
// people, either the neighbours above, right, below and left or four people picked at random from the whole grid,
// infects each one who is susceptible with probability beta, and then recovers with probability gamma; all changes
// are worked out from the day before. The basic reproduction number R0 is the number of people one case infects in
// a population with no immunity: here R0 = 4 * beta / gamma, so beta = R0 * gamma / 4. The equations describe a
// well-mixed population with the same R0, as fractions of it:
// S' = -b * S * I, I' = b * S * I - gamma * I, R' = gamma * I, with b = R0 * gamma. They are integrated with RK4.
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int SUSCEPTIBLE = 0;
constexpr int INFECTED = 1;
constexpr int RECOVERED = 2;
constexpr int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};  // above, right, below, left
constexpr int SUBSTEPS = 4;                                       // RK4 steps per day

using People = std::vector<std::vector<int>>;
using State = std::array<double, 3>;  // S, I, R

// The people (r, c) meets today: its neighbours on the grid, or four people anywhere.
std::vector<std::pair<int, int>> contacts(int n, int r, int c, const std::string& mixing, Prng& prng) {
  std::vector<std::pair<int, int>> met;
  if (mixing == "neighbours") {
    for (const auto& step : STEPS) {
      const int nr = r + step[0];
      const int nc = c + step[1];
      if (nr >= 0 && nr < n && nc >= 0 && nc < n) met.emplace_back(nr, nc);
    }
    return met;
  }
  for (int k = 0; k < 4; k++) {
    const int cell = prng.next_int(n * n);
    met.emplace_back(cell / n, cell % n);
  }
  return met;
}

// One day on the grid. `people` is the day before and is only read; returns the new day. Infected people act in
// reading order: each meets its contacts and infects them, then may recover.
People spread(TracedGrid& grid, const People& people, const std::string& mixing, double beta, double gamma,
              Prng& prng) {
  const int n = static_cast<int>(people.size());
  People after = people;
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (people[r][c] != INFECTED) continue;
      for (const auto& [mr, mc] : contacts(n, r, c, mixing, prng)) {
        if (after[mr][mc] == SUSCEPTIBLE && prng.next_double() < beta) {
          after[mr][mc] = INFECTED;
          grid.mark(mr, mc, "path");
        }
      }
      if (prng.next_double() < gamma) {
        after[r][c] = RECOVERED;
        grid.mark(r, c, "done");
      }
    }
  }
  return after;
}

// (S', I', R') for the well-mixed model.
State derivative(double s, double i, double b, double gamma) {
  const double infections = b * s * i;
  const double recoveries = gamma * i;
  return {-infections, infections - recoveries, recoveries};
}

// One RK4 step of size h.
State rk4(const State& y, double b, double gamma, double h) {
  const auto [s, i, r] = y;
  const auto [ds1, di1, dr1] = derivative(s, i, b, gamma);
  const auto [ds2, di2, dr2] = derivative(s + h / 2.0 * ds1, i + h / 2.0 * di1, b, gamma);
  const auto [ds3, di3, dr3] = derivative(s + h / 2.0 * ds2, i + h / 2.0 * di2, b, gamma);
  const auto [ds4, di4, dr4] = derivative(s + h * ds3, i + h * di3, b, gamma);
  return {s + h / 6.0 * (ds1 + 2.0 * ds2 + 2.0 * ds3 + ds4), i + h / 6.0 * (di1 + 2.0 * di2 + 2.0 * di3 + di4),
          r + h / 6.0 * (dr1 + 2.0 * dr2 + 2.0 * dr3 + dr4)};
}

int count(const People& people, int state) {
  int total = 0;
  for (const auto& row : people) {
    for (int person : row) total += person == state ? 1 : 0;
  }
  return total;
}

// Add one day to the chart: the grid's fractions, then the equations'.
void plot_day(TracedPlot& chart, int day, const People& people, const State& y) {
  const double total = static_cast<double>(people.size() * people.size());
  chart.add("S grid", day, count(people, SUSCEPTIBLE) / total);
  chart.add("I grid", day, count(people, INFECTED) / total);
  chart.add("R grid", day, count(people, RECOVERED) / total);
  chart.add("S model", day, y[0]);
  chart.add("I model", day, y[1]);
  chart.add("R model", day, y[2]);
}

// Run both models for `days` days, from the same starting fractions. The grid stops when nobody is infected.
People epidemic(TracedGrid& grid, TracedPlot& chart, Tracer& t, People people, const std::string& mixing, double r0,
                double gamma, int days, Prng& prng) {
  const double beta = r0 * gamma / 4.0;
  const double b = r0 * gamma;
  const int total = static_cast<int>(people.size() * people.size());
  State y = {static_cast<double>(count(people, SUSCEPTIBLE)) / total,
             static_cast<double>(count(people, INFECTED)) / total,
             static_cast<double>(count(people, RECOVERED)) / total};
  plot_day(chart, 0, people, y);
  for (int day = 1; day <= days; day++) {
    people = spread(grid, people, mixing, beta, gamma, prng);
    for (int k = 0; k < SUBSTEPS; k++) {
      y = rk4(y, b, gamma, 1.0 / SUBSTEPS);
    }
    t.set("day", day);
    plot_day(chart, day, people, y);
    if (count(people, INFECTED) == 0) {
      t.note("Nobody on the grid is infected any more: " + std::to_string(count(people, SUSCEPTIBLE)) + " of " +
             std::to_string(total) + " never caught it.");
      break;
    }
  }
  return people;
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Infected");
  t.legend("done", "Recovered");
  t.legend("visited", "Vaccinated");
  const int n = static_cast<int>(input["size"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Json::Array lines;
  for (int r = 0; r < n; r++) lines.emplace_back(std::string(static_cast<std::size_t>(n), '.'));
  TracedGrid grid = t.grid("people", Json(Json::Object{{"cells", Json(std::move(lines))}}));
  People people(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(n), SUSCEPTIBLE));
  const int vaccinated = static_cast<int>(input["vaccinated"].as_int());
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (prng.next_int(100) < vaccinated) {
        people[r][c] = RECOVERED;
        grid.mark(r, c, "visited");
      }
    }
  }
  for (const Json& cell : input["infected"].as_array()) {
    const int r = static_cast<int>(cell[0].as_int());
    const int c = static_cast<int>(cell[1].as_int());
    people[r][c] = INFECTED;
    grid.mark(r, c, "path");
  }
  TracedPlot chart = t.plot("epidemic", {"S grid", "I grid", "R grid", "S model", "I model", "R model"}, "day",
                            "fraction of people");
  const double r0 = input["r0"].as_double();
  const double gamma = input["gamma"].as_double();
  t.set("R0", r0);
  t.set("beta", r0 * gamma / 4.0);
  t.set("gamma", gamma);
  epidemic(grid, chart, t, people, input["mixing"].as_string(), r0, gamma, static_cast<int>(input["days"].as_int()),
           prng);
}

ALGOVIZ_TOPIC("simulation/sir-epidemic", run)

}  // namespace
