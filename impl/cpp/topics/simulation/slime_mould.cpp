// Slime mould simulation: many simple agents that follow and lay a chemical trail, after Jeff Jones's
// model of Physarum polycephalum.
//
// Each agent has a position and a heading. Every step it reads the trail at three sensors, ahead and to
// either side, turns towards the strongest, moves one cell forward and deposits trail where it lands.
// Then the trail spreads to neighbouring cells and fades. Agents reinforce the paths other agents made,
// and unused paths evaporate: a network of trails appears and then prunes itself. Food cells give off
// trail of their own, which pulls the network towards them.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double kTau = 6.283185307179586;
constexpr int kHeadings = 16;  // an agent faces one of sixteen directions, 22.5 degrees apart
constexpr int kTracked = 8;    // how many of the agents are drawn as points
constexpr double kNear = 4.0;  // an agent this many cells from a food cell, or closer, counts as near it
const std::string kTopTenth = "trail in the strongest tenth of cells";  // the chart's series
const std::string kNearFood = "agents near food";

using Cells = std::vector<std::pair<int, int>>;  // (column, row) pairs

// The agents and the trail they share, in a square dish of `size` by `size` cells.
class Colony {
 public:
  Colony(int size, int agents, double reach, int spread, int turn, double deposit, double decay, bool sensing,
         Prng& prng)
      : size_(size),
        reach_(reach),
        spread_(spread),
        turn_(turn),
        deposit_(deposit),
        decay_(decay),
        sensing_(sensing),
        prng_(&prng),
        trail_(static_cast<std::size_t>(size), std::vector<double>(static_cast<std::size_t>(size), 0.0)) {
    for (int h = 0; h < kHeadings; h++) {
      dx_.push_back(fmath::cos(kTau * h / kHeadings));
      dy_.push_back(fmath::sin(kTau * h / kHeadings));
    }
    for (int i = 0; i < agents; i++) {
      const double x = prng.next_double() * size;
      const double y = prng.next_double() * size;
      x_.push_back(x);
      y_.push_back(y);
      const int heading = prng.next_int(kHeadings);
      heading_.push_back(heading);
    }
  }

  int size() const { return size_; }
  int agents() const { return static_cast<int>(x_.size()); }
  double x(int i) const { return x_[static_cast<std::size_t>(i)]; }
  double y(int i) const { return y_[static_cast<std::size_t>(i)]; }
  // The trail in the cell at (column, row); row 0 is the bottom of the dish.
  double trail(int column, int row) const { return trail_[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)]; }

  // Every agent senses, turns, moves and deposits, in order; then food adds trail, and the trail spreads and fades.
  void step(const Cells& food, double food_amount) {
    for (std::size_t i = 0; i < x_.size(); i++) {
      const int heading = steer(i);
      const double x = x_[i] + dx_[static_cast<std::size_t>(heading)];
      const double y = y_[i] + dy_[static_cast<std::size_t>(heading)];
      if (!inside(x, y)) {  // at the wall: stay put and face a random way
        heading_[i] = prng_->next_int(kHeadings);
        continue;
      }
      heading_[i] = heading;
      x_[i] = x;
      y_[i] = y;
      trail_[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] += deposit_;
    }
    for (const auto& [column, row] : food) {
      trail_[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)] += food_amount;
    }
    trail_ = blurred();
  }

  // The percentage of all the trail that lies in the strongest tenth of the cells.
  double concentration() const {
    std::vector<double> values;
    for (const std::vector<double>& row : trail_) {
      for (double value : row) values.push_back(value);
    }
    std::sort(values.begin(), values.end());
    double total = 0.0;
    for (double value : values) total += value;
    if (total <= 0.0) return 0.0;
    double top = 0.0;
    for (std::size_t k = 0; k < values.size() / 10; k++) {
      top += values[values.size() - 1 - k];
    }
    return 100.0 * top / total;
  }

 private:
  bool inside(double x, double y) const { return 0.0 <= x && x < size_ && 0.0 <= y && y < size_; }

  // The trail under agent i's sensor in the given direction; -1 where the sensor is over the edge.
  double sensed(std::size_t i, int heading) const {
    const double x = x_[i] + reach_ * dx_[static_cast<std::size_t>(heading)];
    const double y = y_[i] + reach_ * dy_[static_cast<std::size_t>(heading)];
    if (!inside(x, y)) return -1.0;
    return trail_[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
  }

  // The heading agent i takes this step.
  int steer(std::size_t i) {
    const int heading = heading_[i];
    const int left = (heading + turn_) % kHeadings;
    const int right = (heading + kHeadings - turn_) % kHeadings;
    if (!sensing_) {  // a blind agent wanders: straight on, left or right at random
      const int choice = prng_->next_int(3);
      return choice == 0 ? heading : choice == 1 ? left : right;
    }
    const double ahead = sensed(i, heading);
    const double to_left = sensed(i, (heading + spread_) % kHeadings);
    const double to_right = sensed(i, (heading + kHeadings - spread_) % kHeadings);
    if (ahead > to_left && ahead > to_right) return heading;
    if (ahead < to_left && ahead < to_right) {  // stronger on both sides: pick one at random
      const int choice = prng_->next_int(2);
      return choice == 0 ? left : right;
    }
    if (to_left > to_right) return left;
    if (to_right > to_left) return right;
    return heading;
  }

  // Each cell becomes the average of the nine cells around it (cells beyond the edge count as empty),
  // times the decay factor.
  std::vector<std::vector<double>> blurred() const {
    const int n = size_;
    std::vector<std::vector<double>> fresh(static_cast<std::size_t>(n), std::vector<double>(static_cast<std::size_t>(n), 0.0));
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        double total = 0.0;
        for (int rr = r - 1; rr < r + 2; rr++) {
          for (int cc = c - 1; cc < c + 2; cc++) {
            if (0 <= rr && rr < n && 0 <= cc && cc < n) {
              total += trail_[static_cast<std::size_t>(rr)][static_cast<std::size_t>(cc)];
            }
          }
        }
        fresh[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = decay_ * total / 9.0;
      }
    }
    return fresh;
  }

  int size_;
  double reach_;   // how far ahead the sensors are, in cells
  int spread_;     // how many headings the side sensors are from straight ahead
  int turn_;       // how many headings an agent turns at a time
  double deposit_;
  double decay_;
  bool sensing_;
  Prng* prng_;
  std::vector<double> dx_;
  std::vector<double> dy_;
  std::vector<double> x_;
  std::vector<double> y_;
  std::vector<int> heading_;
  std::vector<std::vector<double>> trail_;  // trail_[row][column]
};

// The percentage of the agents that are within `kNear` cells of the centre of a food cell.
double near_food(const Colony& colony, const Cells& food) {
  int count = 0;
  for (int i = 0; i < colony.agents(); i++) {
    bool close = false;
    for (const auto& [column, row] : food) {
      const double dx = colony.x(i) - (column + 0.5);
      const double dy = colony.y(i) - (row + 0.5);
      if (dx * dx + dy * dy <= kNear * kNear) close = true;
    }
    if (close) count++;
  }
  return 100.0 * count / colony.agents();
}

// Colour the plane by the trail, clipped at `bright` so that food does not outshine the paths.
void show(const Colony& colony, TracedPlane& plane, TracedPlot& chart, const std::vector<int>& points, const Cells& food,
          double bright, int steps, Tracer& t) {
  t.set("step", steps);
  plane.set_field(colony.size(), colony.size(), [&](double x, double y) {
    double value = colony.trail(static_cast<int>(x), static_cast<int>(y));
    if (value > bright) value = bright;
    return static_cast<int>(value * 1000.0 + 0.5) / 1000.0;
  });
  for (std::size_t k = 0; k < points.size(); k++) {
    const int i = static_cast<int>(k);
    plane.move(points[k], static_cast<int>(colony.x(i)), static_cast<int>(colony.y(i)));
  }
  chart.add(kTopTenth, steps, colony.concentration());
  if (!food.empty()) {
    chart.add(kNearFood, steps, near_food(colony, food));
  }
}

void run(const Json& input, Tracer& t) {
  const int size = static_cast<int>(input["size"].as_int());
  const int agents = static_cast<int>(input["agents"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Colony colony(size, agents, input["reach"].as_double(), static_cast<int>(input["spread"].as_int()),
                static_cast<int>(input["turn"].as_int()), input["deposit"].as_double(), input["decay"].as_double(),
                input["sensing"].as_bool(), prng);
  const Json spec(Json::Object{{"x_min", 0}, {"x_max", size - 1}, {"y_min", 0}, {"y_max", size - 1}});
  TracedPlane plane = t.plane("dish", spec);
  Cells food;
  for (const Json& cell : input["food"].as_array()) {
    food.emplace_back(static_cast<int>(cell[0].as_int()), static_cast<int>(cell[1].as_int()));
  }
  std::vector<std::string> series = {kTopTenth};
  if (!food.empty()) series.push_back(kNearFood);
  TracedPlot chart = t.plot("gathering", series, "step", "percent");
  t.set("agents", agents);
  for (const auto& [column, row] : food) {
    plane.add(column, row, "food", "diamond");
  }
  std::vector<int> points;
  for (int k = 0; k < std::min(kTracked, agents); k++) {
    points.push_back(plane.add(static_cast<int>(colony.x(k)), static_cast<int>(colony.y(k))));
  }
  const double bright = input["bright"].as_double();
  const double food_amount = input["food_amount"].as_double();
  const int total = static_cast<int>(input["steps"].as_int());
  const int show_every = static_cast<int>(input["show_every"].as_int());
  show(colony, plane, chart, points, food, bright, 0, t);
  for (int steps = 1; steps <= total; steps++) {
    colony.step(food, food_amount);
    if (steps % show_every == 0 || steps == total) {
      show(colony, plane, chart, points, food, bright, steps, t);
    }
  }
}

ALGOVIZ_TOPIC("simulation/slime-mould", run)

}  // namespace
