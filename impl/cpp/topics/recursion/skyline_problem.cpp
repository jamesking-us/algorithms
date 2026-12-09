// The skyline problem by divide and conquer: outline each half of the buildings, then merge the two outlines.
//
// A skyline is a list of key points (x, height): from x on, until the next key point, the outline
// is at that height. It always ends at height 0.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using KeyPoint = std::pair<int, int>;  // (x, height)
using Building = std::vector<int>;     // left, right, height

// Draw a skyline as a staircase: up or down at each key point, then flat to the next one.
void draw(TracedPlane& plane, const std::string& name, const std::vector<KeyPoint>& key_points, const char* state) {
  std::vector<std::pair<double, double>> steps;
  int height = 0;
  for (const auto& [x, h] : key_points) {
    steps.emplace_back(x, height);
    steps.emplace_back(x, h);
    height = h;
  }
  plane.path(name, steps, false, state);
}

// Computes the outline of a row of rectangular buildings and draws each merge on the plane.
class Skyline {
 public:
  Skyline(TracedPlane& plane, Tracer& t, const std::vector<Building>& buildings)
      : plane_(plane), t_(t), buildings_(buildings) {}

  // The skyline of buildings lo..hi.
  std::vector<KeyPoint> outline(int lo, int hi) {
    t_.enter("skyline", {{"lo", lo}, {"hi", hi}});
    std::vector<KeyPoint> result;
    if (lo == hi) {
      const Building& b = buildings_[static_cast<std::size_t>(lo)];
      result = {{b[0], b[2]}, {b[1], 0}};  // one building: up at its left wall, down at its right
    } else {
      const int mid = (lo + hi) / 2;
      const std::vector<KeyPoint> first = outline(lo, mid);
      const std::vector<KeyPoint> second = outline(mid + 1, hi);
      result = merge(first, second);
    }
    t_.exit();
    return result;
  }

 private:
  // Sweep both skylines from left to right. At each key point the outline is the taller of the two.
  std::vector<KeyPoint> merge(const std::vector<KeyPoint>& first, const std::vector<KeyPoint>& second) {
    draw(plane_, "left skyline", first, "frontier");
    draw(plane_, "right skyline", second, "pivot");
    plane_.path("merged", {});
    std::vector<KeyPoint> merged;
    int first_height = 0;  // the height of each skyline just right of the sweep line
    int second_height = 0;
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < first.size() || j < second.size()) {
      // The next key point of either skyline; at a shared x, both move on together.
      int x;
      if (j == second.size() || (i < first.size() && first[i].first < second[j].first)) {
        x = first[i].first;
        first_height = first[i].second;
        i++;
      } else if (i == first.size() || second[j].first < first[i].first) {
        x = second[j].first;
        second_height = second[j].second;
        j++;
      } else {
        x = first[i].first;
        first_height = first[i].second;
        second_height = second[j].second;
        i++;
        j++;
      }
      plane_.path("sweep", {{x, plane_.y_min()}, {x, plane_.y_max()}}, false, "active");
      const int height = std::max(first_height, second_height);
      t_.set("left height", first_height);
      t_.set("right height", second_height);
      if (merged.empty() || merged.back().second != height) {
        // The outline changes height here: a new key point.
        const int before = merged.empty() ? 0 : merged.back().second;
        merged.emplace_back(x, height);
        plane_.extend("merged", x, before);
        plane_.extend("merged", x, height);
      }
    }
    plane_.path("sweep", {});
    return merged;
  }

  TracedPlane& plane_;
  Tracer& t_;
  const std::vector<Building>& buildings_;
};

// Return the key points of the outline of the buildings, each given as {left, right, height}.
std::vector<KeyPoint> skyline(TracedPlane& plane, Tracer& t, const std::vector<Building>& buildings) {
  for (std::size_t k = 0; k < buildings.size(); k++) {
    const int left = buildings[k][0];
    const int right = buildings[k][1];
    const int height = buildings[k][2];
    plane.path("building " + std::to_string(k), {{left, 0}, {right, 0}, {right, height}, {left, height}}, true,
               "rejected");
  }
  if (buildings.empty()) return {};
  Skyline sky(plane, t, buildings);
  const std::vector<KeyPoint> result = sky.outline(0, static_cast<int>(buildings.size()) - 1);
  plane.path("left skyline", {});
  plane.path("right skyline", {});
  plane.path("merged", {});
  draw(plane, "skyline", result, "path");
  t.set("key points", result.size());
  return result;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("city", input["plane"]);
  std::vector<Building> buildings;
  for (const Json& b : input["buildings"].as_array()) buildings.push_back(b.as_int_vector());
  skyline(plane, t, buildings);
}

ALGOVIZ_TOPIC("recursion/skyline-problem", run)

}  // namespace
