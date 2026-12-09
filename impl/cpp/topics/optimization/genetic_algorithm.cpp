// A genetic algorithm: breed a population of candidate answers towards the top of a landscape.
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Hill {
  double cx, cy, tall, wide;
};

// The landscape: a sum of smooth hills. This is the fitness the algorithm tries to raise.
double height(const std::vector<Hill>& hills, double x, double y) {
  double total = 0.0;
  for (const Hill& hill : hills) {
    const double dx = x - hill.cx;
    const double dy = y - hill.cy;
    total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
  }
  return total;
}

// The index of the largest fitness; the earliest one if several are equal.
int fittest(const std::vector<double>& fitness) {
  int best = 0;
  for (int i = 1; i < static_cast<int>(fitness.size()); i++) {
    if (fitness[i] > fitness[best]) best = i;
  }
  return best;
}

// Selection: pick two individuals at random and return the fitter one.
int tournament(TracedPlane& plane, Prng& prng, const std::vector<int>& population, const std::vector<double>& fitness) {
  const int a = prng.next_int(static_cast<int>(population.size()));
  const int b = prng.next_int(static_cast<int>(population.size()));
  plane.pair(population[a], population[b]);
  const int winner = fitness[a] >= fitness[b] ? a : b;
  plane.mark(population[winner], "active");
  return winner;
}

// Mutation: now and then, nudge a gene by a random amount. The result stays within bounds.
double mutate(Prng& prng, double gene, double rate, double spread, double low, double high) {
  if (prng.next_double() < rate) gene += prng.next_gaussian() * spread;
  return std::min(std::max(gene, low), high);
}

// Add this generation's best and mean fitness to the chart.
void record(TracedPlot& chart, Tracer& t, int generation, const std::vector<double>& fitness) {
  double total = 0.0;
  for (double value : fitness) total += value;
  const double best = fitness[fittest(fitness)];
  chart.add("best", generation, best);
  chart.add("mean", generation, total / static_cast<double>(fitness.size()));
  t.set("best fitness", best);
}

// Return the best position found. An individual's two genes are its x and y.
std::pair<double, double> genetic_algorithm(TracedPlane& plane, TracedPlot& chart, Tracer& t, const std::vector<Hill>& hills,
                                            int size, int generations, double rate, double spread, Prng& prng) {
  std::vector<int> population;
  std::vector<double> fitness;
  for (int k = 0; k < size; k++) {
    const double x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min());
    const double y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min());
    const int individual = plane.add(x, y);
    plane.probe(individual);
    population.push_back(individual);
    fitness.push_back(height(hills, x, y));
  }
  record(chart, t, 0, fitness);

  for (int generation = 1; generation <= generations; generation++) {
    t.set("generation", generation);
    // Elitism: the best individual passes to the next generation unchanged.
    const int elite = fittest(fitness);
    int child = plane.add(plane.x(population[elite]), plane.y(population[elite]));
    plane.mark(child, "frontier");
    std::vector<int> children{child};
    std::vector<double> child_fitness{fitness[elite]};

    while (static_cast<int>(children.size()) < size) {
      const int first = tournament(plane, prng, population, fitness);
      const int second = tournament(plane, prng, population, fitness);
      // Crossover: each gene comes from one parent or the other.
      const int x_parent = prng.next_int(2) == 0 ? first : second;
      const int y_parent = prng.next_int(2) == 0 ? first : second;
      const double x = plane.x(population[x_parent]);
      const double y = plane.y(population[y_parent]);
      child = plane.add(x, y);
      plane.mark(child, "frontier");
      const double mutated_x = mutate(prng, x, rate, spread, plane.x_min(), plane.x_max());
      const double mutated_y = mutate(prng, y, rate, spread, plane.y_min(), plane.y_max());
      if (mutated_x != x || mutated_y != y) plane.move(child, mutated_x, mutated_y);
      plane.probe(child);
      children.push_back(child);
      child_fitness.push_back(height(hills, mutated_x, mutated_y));
      plane.mark(population[first], "idle");
      plane.mark(population[second], "idle");
    }

    // The children replace their parents.
    plane.remove_all(population);
    plane.mark_all(children, "idle");
    population = children;
    fitness = child_fitness;
    record(chart, t, generation, fitness);
  }

  const int best = fittest(fitness);
  plane.mark(population[best], "path");
  return {plane.x(population[best]), plane.y(population[best])};
}

void run(const Json& input, Tracer& t) {
  std::vector<Hill> hills;
  for (const Json& hill : input["hills"].as_array()) {
    hills.push_back({hill[0].as_double(), hill[1].as_double(), hill[2].as_double(), hill[3].as_double()});
  }
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(33, 33, [&](double x, double y) { return height(hills, x, y); }, true);
  TracedPlot chart = t.plot("fitness", {"best", "mean"}, "generation", "fitness");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  genetic_algorithm(plane, chart, t, hills, static_cast<int>(input["population"].as_int()),
                    static_cast<int>(input["generations"].as_int()), input["mutation_rate"].as_double(),
                    input["mutation_spread"].as_double(), prng);
}

ALGOVIZ_TOPIC("optimization/genetic-algorithm", run);

}  // namespace
