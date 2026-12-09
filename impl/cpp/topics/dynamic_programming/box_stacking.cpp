// Box stacking: the tallest stack of boxes, each base strictly smaller in both directions than the one below.
//
// Every box may be used in any of its three rotations, as often as wanted. Sort the rotations by base,
// widest first, and the problem becomes a longest increasing subsequence weighted by height.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int HEIGHT = 0, WIDTH = 1, DEPTH = 2, BEST = 3;  // the columns of the table

struct Rotation {
  int height;
  int width;
  int depth;
  std::string name;
};

// Each box three ways up, with width <= depth, widest base first.
// The rotations of box A are called A1, A2 and A3.
std::vector<Rotation> rotations(const Json& boxes) {
  std::vector<Rotation> found;
  for (int b = 0; b < static_cast<int>(boxes.size()); b++) {
    const int x = static_cast<int>(boxes[b][0].as_int());
    const int y = static_cast<int>(boxes[b][1].as_int());
    const int z = static_cast<int>(boxes[b][2].as_int());
    const int ways[3][3] = {{x, y, z}, {y, x, z}, {z, x, y}};
    for (int r = 0; r < 3; r++) {
      const int p = ways[r][1];
      const int q = ways[r][2];
      found.push_back({ways[r][0], std::min(p, q), std::max(p, q), std::string(1, static_cast<char>('A' + b)) + std::to_string(r + 1)});
    }
  }
  // Stable: rotations with the same base keep the order in which they were made.
  std::stable_sort(found.begin(), found.end(), [](const Rotation& a, const Rotation& b) {
    return a.width != b.width ? a.width > b.width : a.depth > b.depth;
  });
  return found;
}

// Fill in the tallest stack with each rotation on top. Return the rows of a tallest stack, bottom first.
std::vector<int> box_stacking(TracedGrid& table, Tracer& t) {
  const int n = table.rows();
  std::vector<int> below(n, -1);  // the rotation under row i in its tallest stack, or -1 if it stands on the floor
  for (int i = 0; i < n; i++) {
    int height = table.get(i, HEIGHT);
    int width = table.get(i, WIDTH);
    int depth = table.get(i, DEPTH);
    int best = height;  // on the floor
    for (int j = 0; j < i; j++) {  // only rows above have a wider base
      int below_width = table.get(j, WIDTH);
      int below_depth = table.get(j, DEPTH);
      if (below_width > width && below_depth > depth) {
        int candidate = table.get(j, BEST) + height;  // on top of the best stack ending in rotation j
        if (candidate > best) {
          best = candidate;
          below[i] = j;
        }
      }
    }
    table.set(i, BEST, best);
  }

  int top = 0;
  for (int i = 1; i < n; i++) {
    if (table.value(i, BEST) > table.value(top, BEST)) {
      top = i;
    }
  }
  t.set("tallest", table.value(top, BEST));

  std::vector<int> stack;
  int k = top;
  while (k != -1) {
    for (int c = 0; c < 4; c++) {
      table.mark(k, c, "path");
    }
    stack.push_back(k);
    k = below[k];
  }
  std::reverse(stack.begin(), stack.end());
  return stack;
}

// Draw the stack from the side: each box as a rectangle as wide as its base, centred.
void draw(TracedGrid& table, const std::vector<std::string>& names, const std::vector<int>& stack, Tracer& t) {
  const int reach = table.value(stack.front(), WIDTH) / 2 + 1;  // the bottom box is the widest
  TracedPlane plane = t.plane("stack", Json(Json::Object{{"x_min", -reach}, {"x_max", reach}, {"y_min", 0},
                                                         {"y_max", table.value(stack.back(), BEST)},
                                                         {"x_label", "width"}, {"y_label", "height"}}));
  int floor = 0;
  for (int k : stack) {
    const double half = table.value(k, WIDTH) / 2.0;
    const int top = floor + table.value(k, HEIGHT);
    plane.path(names[k], {{-half, floor}, {half, floor}, {half, top}, {-half, top}}, true, "path");
    floor = top;
  }
}

void run(const Json& input, Tracer& t) {
  std::vector<Rotation> found = rotations(input["boxes"]);
  Json::Array values;
  Json::Array names_json;
  std::vector<std::string> names;
  for (const Rotation& r : found) {
    values.push_back(Json(Json::Array{r.height, r.width, r.depth, Json()}));
    names_json.push_back(Json(r.name));
    names.push_back(r.name);
  }
  TracedGrid table = t.grid("boxes", Json(Json::Object{
                                         {"values", Json(std::move(values))},
                                         {"row_labels", Json(std::move(names_json))},
                                         {"col_labels", Json(Json::Array{"height", "width", "depth", "tallest stack"})},
                                     }));
  std::vector<int> stack = box_stacking(table, t);
  draw(table, names, stack, t);
}

ALGOVIZ_TOPIC("dynamic-programming/box-stacking", run)

}  // namespace
