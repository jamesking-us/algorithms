// The (1+1) evolution strategy: one parent, one mutated child per generation, and the better survives.
//
// The child is the parent plus Gaussian noise of standard deviation sigma, the step size. The
// step size adapts by the one-fifth success rule: after a success it grows by a factor `grow`,
// after a failure it shrinks by grow^(1/4). It settles where about one child in five succeeds:
// long steps while the way ahead is easy, short ones near the minimum.
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double LN10 = 2.302585092994046;
constexpr int RING = 24;  // corners of the polygon drawn for the circle of radius sigma

using Positions = std::vector<std::pair<double, double>>;

// A surface is [cx, cy, stretch, bend]. With dx = x − cx,
// f = dx² + stretch·(y − cy − bend·dx²)²: a round bowl when stretch is 1 and bend 0,
// a long valley bent into a parabola otherwise. Its minimum is 0, at (cx, cy).
struct Surface {
  double cx, cy, stretch, bend;
};

// The function to minimise. Lower is better.
double value(const Surface& s, double x, double y) {
  const double dx = x - s.cx;
  const double r = y - s.cy - s.bend * dx * dx;
  return dx * dx + s.stretch * r * r;
}

double digits(double v) { return fmath::log(std::max(v, 1e-30)) / LN10; }

// Draw the circle of radius sigma round the parent: most children land within it.
void show_reach(TracedPlane& plane, const Positions& ring, double x, double y, double sigma) {
  Positions circle;
  for (const auto& [c, s] : ring) circle.emplace_back(x + sigma * c, y + sigma * s);
  plane.path("step size", circle, true, "frontier");
}

// Run the strategy for a number of generations. Returns the final parent.
std::pair<double, double> evolve(TracedPlane& plane, TracedPlot& chart, Tracer& t, const Surface& s, double start_x,
                                 double start_y, double sigma, double grow, int generations, Prng& prng) {
  const double shrink = fmath::exp(-fmath::log(grow) / 4.0);  // grow^(-1/4): four failures undo one success
  Positions ring;
  for (int k = 0; k < RING; k++) {
    ring.emplace_back(fmath::cos(2.0 * fmath::PI * k / RING), fmath::sin(2.0 * fmath::PI * k / RING));
  }
  double x = start_x;
  double y = start_y;
  double here = value(s, x, y);
  const int parent = plane.add(x, y, "parent");
  plane.path("trail", {{x, y}}, false, "path");
  show_reach(plane, ring, x, y, sigma);
  chart.add("value", 0, digits(here));
  chart.add("step size", 0, digits(sigma));
  int successes = 0;

  for (int generation = 1; generation <= generations; generation++) {
    const double nx = prng.next_gaussian();
    const double cx = x + sigma * nx;
    const double ny = prng.next_gaussian();
    const double cy = y + sigma * ny;
    const int child = plane.add(cx, cy, "child");
    plane.probe(child);
    const double there = value(s, cx, cy);
    if (there <= here) {  // the child is at least as good: it replaces the parent, and the steps grow
      x = cx;
      y = cy;
      here = there;
      plane.move(parent, x, y);
      plane.extend("trail", x, y);
      successes++;
      t.set("successes", successes);
      sigma = sigma * grow;
    } else {  // the parent survives, and the steps shrink
      plane.mark(child, "rejected");
      sigma = sigma * shrink;
    }
    plane.remove(child);
    t.set("sigma", sigma);
    show_reach(plane, ring, x, y, sigma);
    chart.add("value", generation, digits(here));
    chart.add("step size", generation, digits(sigma));
  }

  plane.mark(parent, "done");
  t.set("success rate", generations > 0 ? static_cast<double>(successes) / generations : 0.0);
  return {x, y};
}

void run(const Json& input, Tracer& t) {
  const Json& given = input["surface"];
  const Surface s{given[0].as_double(), given[1].as_double(), given[2].as_double(), given[3].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(41, 41, [&](double x, double y) { return fmath::log(1.0 + value(s, x, y)); });
  t.legend("path", "Parent's trail");
  t.legend("frontier", "Circle of radius sigma");
  t.legend("rejected", "Worse child");
  t.legend("done", "Final parent");
  t.note("The colours show log(1 + f), lower is better");
  TracedPlot chart = t.plot("progress", {"value", "step size"}, "generation", "log₁₀");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  evolve(plane, chart, t, s, input["start"][0].as_double(), input["start"][1].as_double(), input["sigma"].as_double(),
         input["grow"].as_double(), static_cast<int>(input["generations"].as_int()), prng);
}

ALGOVIZ_TOPIC("optimization/evolution-strategy", run)

}  // namespace
