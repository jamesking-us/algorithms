// The SIR epidemic model, twice: people on a grid who meet four others a day, and the differential equations.
//
// Everyone is susceptible (S), infected (I) or recovered (R). On the grid, each day every infected person meets four
// people, either the neighbours above, right, below and left or four people picked at random from the whole grid,
// infects each one who is susceptible with probability beta, and then recovers with probability gamma; all changes
// are worked out from the day before. The basic reproduction number R0 is the number of people one case infects in
// a population with no immunity: here R0 = 4 * beta / gamma, so beta = R0 * gamma / 4. The equations describe a
// well-mixed population with the same R0, as fractions of it:
// S' = -b * S * I, I' = b * S * I - gamma * I, R' = gamma * I, with b = R0 * gamma. They are integrated with RK4.
#include "algoviz/topic.h"

enum { SUSCEPTIBLE = 0, INFECTED = 1, RECOVERED = 2 };
static const int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};  // above, right, below, left
enum { SUBSTEPS = 4 };                                             // RK4 steps per day

// An n-by-n grid of people, row by row.
typedef struct {
  int *cells;
  int n;
} People;

#define PERSON(p, r, c) ((p)->cells[(r) * (p)->n + (c)])

typedef struct {
  double v[3];  // S, I, R
} State;

typedef struct {
  int r;
  int c;
} Cell;

// The people (r, c) meets today: its neighbours on the grid, or four people anywhere. Returns how many.
static int contacts(int n, int r, int c, const char *mixing, AvPrng *prng, Cell met[4]) {
  int count = 0;
  if (strcmp(mixing, "neighbours") == 0) {
    for (int s = 0; s < 4; s++) {
      const int nr = r + STEPS[s][0];
      const int nc = c + STEPS[s][1];
      if (nr >= 0 && nr < n && nc >= 0 && nc < n) met[count++] = (Cell){nr, nc};
    }
    return count;
  }
  for (int k = 0; k < 4; k++) {
    const int cell = av_prng_next_int(prng, n * n);
    met[count++] = (Cell){cell / n, cell % n};
  }
  return count;
}

// One day on the grid. `people` is the day before and is only read; returns the new day. Infected people act in
// reading order: each meets its contacts and infects them, then may recover.
static People spread(AvGrid *grid, const People *people, const char *mixing, double beta, double gamma,
                     AvPrng *prng) {
  const int n = people->n;
  People after = {AV_NEW(int, n * n), n};
  memcpy(after.cells, people->cells, sizeof(int) * (size_t)(n * n));
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (PERSON(people, r, c) != INFECTED) continue;
      Cell met[4];
      const int count = contacts(n, r, c, mixing, prng, met);
      for (int k = 0; k < count; k++) {
        const int mr = met[k].r;
        const int mc = met[k].c;
        if (PERSON(&after, mr, mc) == SUSCEPTIBLE && av_prng_next_double(prng) < beta) {
          PERSON(&after, mr, mc) = INFECTED;
          av_grid_mark(grid, mr, mc, "path");
        }
      }
      if (av_prng_next_double(prng) < gamma) {
        PERSON(&after, r, c) = RECOVERED;
        av_grid_mark(grid, r, c, "done");
      }
    }
  }
  return after;
}

// (S', I', R') for the well-mixed model.
static State derivative(double s, double i, double b, double gamma) {
  const double infections = b * s * i;
  const double recoveries = gamma * i;
  return (State){{-infections, infections - recoveries, recoveries}};
}

// One RK4 step of size h.
static State rk4(State y, double b, double gamma, double h) {
  const double s = y.v[0], i = y.v[1], r = y.v[2];
  const State d1 = derivative(s, i, b, gamma);
  const State d2 = derivative(s + h / 2.0 * d1.v[0], i + h / 2.0 * d1.v[1], b, gamma);
  const State d3 = derivative(s + h / 2.0 * d2.v[0], i + h / 2.0 * d2.v[1], b, gamma);
  const State d4 = derivative(s + h * d3.v[0], i + h * d3.v[1], b, gamma);
  return (State){{s + h / 6.0 * (d1.v[0] + 2.0 * d2.v[0] + 2.0 * d3.v[0] + d4.v[0]),
                  i + h / 6.0 * (d1.v[1] + 2.0 * d2.v[1] + 2.0 * d3.v[1] + d4.v[1]),
                  r + h / 6.0 * (d1.v[2] + 2.0 * d2.v[2] + 2.0 * d3.v[2] + d4.v[2])}};
}

static int count(const People *people, int state) {
  int total = 0;
  for (int k = 0; k < people->n * people->n; k++) total += people->cells[k] == state ? 1 : 0;
  return total;
}

// Add one day to the chart: the grid's fractions, then the equations'.
static void plot_day(AvPlot *chart, int day, const People *people, const State *y) {
  const double total = (double)(people->n * people->n);
  av_plot_add(chart, "S grid", day, count(people, SUSCEPTIBLE) / total);
  av_plot_add(chart, "I grid", day, count(people, INFECTED) / total);
  av_plot_add(chart, "R grid", day, count(people, RECOVERED) / total);
  av_plot_add(chart, "S model", day, y->v[0]);
  av_plot_add(chart, "I model", day, y->v[1]);
  av_plot_add(chart, "R model", day, y->v[2]);
}

// Run both models for `days` days, from the same starting fractions. The grid stops when nobody is infected.
static People epidemic(AvGrid *grid, AvPlot *chart, AvTracer *t, People people, const char *mixing, double r0,
                       double gamma, int days, AvPrng *prng) {
  const double beta = r0 * gamma / 4.0;
  const double b = r0 * gamma;
  const int total = people.n * people.n;
  State y = {{(double)count(&people, SUSCEPTIBLE) / total, (double)count(&people, INFECTED) / total,
              (double)count(&people, RECOVERED) / total}};
  plot_day(chart, 0, &people, &y);
  for (int day = 1; day <= days; day++) {
    people = spread(grid, &people, mixing, beta, gamma, prng);
    for (int k = 0; k < SUBSTEPS; k++) {
      y = rk4(y, b, gamma, 1.0 / SUBSTEPS);
    }
    av_set(t, "day", av_int(day));
    plot_day(chart, day, &people, &y);
    if (count(&people, INFECTED) == 0) {
      av_notef(t, "Nobody on the grid is infected any more: %d of %d never caught it.", count(&people, SUSCEPTIBLE),
               total);
      break;
    }
  }
  return people;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Infected");
  av_legend(t, "done", "Recovered");
  av_legend(t, "visited", "Vaccinated");
  const int n = (int)av_get_int(input, "size");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  AvJson *spec = av_json_object();
  AvJson *lines = av_json_put(spec, "cells", av_json(av_json_array()));
  char *line = AV_NEW(char, n + 1);
  memset(line, '.', (size_t)n);
  for (int r = 0; r < n; r++) av_json_push(lines, av_str(line));
  AvGrid *grid = av_grid(t, "people", spec);
  People people = {AV_NEW(int, n * n), n};  // all SUSCEPTIBLE
  const int vaccinated = (int)av_get_int(input, "vaccinated");
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (av_prng_next_int(&prng, 100) < vaccinated) {
        PERSON(&people, r, c) = RECOVERED;
        av_grid_mark(grid, r, c, "visited");
      }
    }
  }
  const AvJson *infected = av_get(input, "infected");
  for (int k = 0; k < av_len(infected); k++) {
    const int r = (int)av_at_int(av_at(infected, k), 0);
    const int c = (int)av_at_int(av_at(infected, k), 1);
    PERSON(&people, r, c) = INFECTED;
    av_grid_mark(grid, r, c, "path");
  }
  const char *series[] = {"S grid", "I grid", "R grid", "S model", "I model", "R model"};
  AvPlot *chart = av_plot(t, "epidemic", series, 6, "day", "fraction of people");
  const double r0 = av_get_real(input, "r0");
  const double gamma = av_get_real(input, "gamma");
  av_set(t, "R0", av_real(r0));
  av_set(t, "beta", av_real(r0 * gamma / 4.0));
  av_set(t, "gamma", av_real(gamma));
  epidemic(grid, chart, t, people, av_get_str(input, "mixing"), r0, gamma, (int)av_get_int(input, "days"), &prng);
}

ALGOVIZ_TOPIC("simulation/sir-epidemic", run);
