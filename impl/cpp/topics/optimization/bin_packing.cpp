// Bin packing: put items into as few bins of a fixed capacity as possible. Four quick rules (next fit, first
// fit, best fit, first fit decreasing) against the lower bound and the true optimum, found by exhaustive search
// on these small inputs.
#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> RULES = {"next fit", "first fit", "best fit", "first fit decreasing"};

// The open bin the item goes into under the rule, or -1 to open a new bin. `space` is the room left in each.
int choose_bin(const std::string& rule, const std::vector<int>& space, int size) {
  if (rule == "next fit") {
    const int last = static_cast<int>(space.size()) - 1;
    return last >= 0 && space[last] >= size ? last : -1;  // only the newest bin is still open
  }
  int choice = -1;
  for (int b = 0; b < static_cast<int>(space.size()); b++) {
    if (space[b] >= size) {
      if (rule != "best fit") return b;  // first fit: the first bin with room
      if (choice == -1 || space[b] < space[choice]) choice = b;  // best fit: the least room that is still enough
    }
  }
  return choice;
}

// The positions of the items, largest first, ties in input order (insertion sort).
std::vector<int> largest_first(const std::vector<int>& sizes) {
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(sizes.size()); i++) order.push_back(i);
  for (std::size_t i = 1; i < order.size(); i++) {
    for (std::size_t k = i; k > 0 && sizes[order[k - 1]] < sizes[order[k]]; k--) std::swap(order[k - 1], order[k]);
  }
  return order;
}

// The sizes in the order the rule takes them: first fit decreasing sorts them first.
std::vector<int> in_order(const std::string& rule, const std::vector<int>& sizes) {
  if (rule != "first fit decreasing") return sizes;
  std::vector<int> sorted;
  for (int i : largest_first(sizes)) sorted.push_back(sizes[i]);
  return sorted;
}

// The bins drawn on a plane: an outline per bin and a shaded box per item, with its label.
struct View {
  TracedPlane& plane;
  int capacity;
  std::vector<std::string> labels;
  TracedArray* items = nullptr;
  int opened = 0;
  std::vector<std::string> placed;
  std::vector<int> points;

  void open_bin(int b) {
    const double c = capacity;
    plane.path("bin " + std::to_string(b + 1), {{b + 0.05, 0.0}, {b + 0.95, 0.0}, {b + 0.95, c}, {b + 0.05, c}}, true);
    opened++;
  }

  void place(int i, int b, int level, int size) {
    const std::string& name = labels[i];
    plane.path(name,
               {{b + 0.15, level + 0.1}, {b + 0.85, level + 0.1}, {b + 0.85, level + size - 0.1}, {b + 0.15, level + size - 0.1}},
               true, "visited", true);
    points.push_back(plane.add(b + 0.5, level + size / 2.0, name + " " + std::to_string(size)));
    placed.push_back(name);
  }

  // Empty every bin before the next rule runs.
  void clear() {
    plane.remove_all(points);
    for (const std::string& name : placed) plane.path(name, {});
    for (int b = 0; b < opened; b++) plane.path("bin " + std::to_string(b + 1), {});
    points.clear();
    placed.clear();
    opened = 0;
  }
};

// Place the items in order, by the rule. Returns the number of bins. `view`, if given, draws each step.
int pack(const std::string& rule, const std::vector<int>& sizes, int capacity, View* view) {
  std::vector<int> space;
  for (int i = 0; i < static_cast<int>(sizes.size()); i++) {
    if (view != nullptr) view->items->pointer("item", i);
    const int size = view == nullptr ? sizes[i] : view->items->get(i);
    int b = choose_bin(rule, space, size);
    if (b == -1) {
      space.push_back(capacity);
      b = static_cast<int>(space.size()) - 1;
      if (view != nullptr) view->open_bin(b);
    }
    if (view != nullptr) view->place(i, b, capacity - space[b], size);
    space[b] -= size;
  }
  if (view != nullptr) view->items->pointer("item", -1);
  return static_cast<int>(space.size());
}

void place_rest(const std::vector<int>& order, int capacity, std::size_t i, std::vector<int>& space, int& best) {
  if (static_cast<int>(space.size()) >= best) return;
  if (i == order.size()) {
    best = static_cast<int>(space.size());
    return;
  }
  for (std::size_t b = 0; b < space.size(); b++) {
    if (space[b] >= order[i]) {
      space[b] -= order[i];
      place_rest(order, capacity, i + 1, space, best);
      space[b] += order[i];
    }
  }
  space.push_back(capacity - order[i]);
  place_rest(order, capacity, i + 1, space, best);
  space.pop_back();
}

// The optimum, by trying every bin for every item, largest first, and cutting off branches that cannot win.
int fewest_bins(const std::vector<int>& sizes, int capacity) {
  std::vector<int> order = sizes;
  std::sort(order.begin(), order.end(), [](int a, int b) { return a > b; });
  int best = static_cast<int>(order.size());
  std::vector<int> space;
  place_rest(order, capacity, 0, space, best);
  return best;
}

// Pack the items by each rule in turn and return the number of bins each one used.
std::vector<int> bin_packing(const std::vector<int>& sizes, int capacity, Tracer& t) {
  const int n = static_cast<int>(sizes.size());
  std::vector<std::string> labels;
  for (int i = 0; i < n; i++) labels.push_back(std::string(1, static_cast<char>('a' + i)));
  int widest = 0;
  for (const std::string& rule : RULES) widest = std::max(widest, pack(rule, in_order(rule, sizes), capacity, nullptr));
  TracedPlane plane = t.plane("bins", Json(Json::Object{{"x_min", 0},
                                                        {"x_max", widest},
                                                        {"y_min", 0},
                                                        {"y_max", capacity},
                                                        {"x_label", "bin"},
                                                        {"y_label", "space used"}}));
  std::vector<std::string> rows = RULES;
  rows.push_back("lower bound");
  rows.push_back("optimum");
  TracedGrid table = t.table("bins used", rows, {"bins"});
  int total = 0;
  for (int size : sizes) total += size;
  const int lower = (total + capacity - 1) / capacity;
  table.set(4, 0, lower);
  t.note("Total size " + std::to_string(total) + ", capacity " + std::to_string(capacity) +
         ": no packing can use fewer than " + std::to_string(lower) + " bins");
  View view{plane, capacity, labels, nullptr, 0, {}, {}};
  TracedArray items = t.labelled_array("items", sizes, labels);
  view.items = &items;
  std::vector<int> sorted_sizes;
  std::vector<std::string> sorted_labels;
  for (int i : largest_first(sizes)) {
    sorted_sizes.push_back(sizes[i]);
    sorted_labels.push_back(labels[i]);
  }
  std::optional<TracedArray> sorted;  // made when first fit decreasing starts
  std::vector<int> used;
  for (const std::string& rule : RULES) {
    if (rule == "first fit decreasing") {
      view.labels = sorted_labels;
      sorted.emplace(t.labelled_array("items, largest first", sorted_sizes, sorted_labels));
      view.items = &*sorted;
      t.note("First fit decreasing: sort the items, largest first, then use first fit");
    }
    if (rule != RULES[0]) view.clear();
    t.set("rule", rule);
    std::vector<int> current;
    for (int i = 0; i < n; i++) current.push_back(view.items->peek(i));
    const int count = pack(rule, current, capacity, &view);
    table.set(static_cast<int>(used.size()), 0, count);
    used.push_back(count);
  }
  const int best = fewest_bins(sizes, capacity);
  table.set(5, 0, best);
  for (int row = 0; row < 4; row++) table.mark(row, 0, used[row] == best ? "done" : "rejected");
  t.note("Trying every placement finds " + std::to_string(best) + " bins. Next fit used " + std::to_string(used[0]) +
         ", first fit " + std::to_string(used[1]) + ", best fit " + std::to_string(used[2]) + ", first fit decreasing " +
         std::to_string(used[3]));
  return used;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Optimal");
  t.legend("rejected", "More than optimal");
  bin_packing(input["items"].as_int_vector(), static_cast<int>(input["capacity"].as_int()), t);
}

ALGOVIZ_TOPIC("optimization/bin-packing", run)

}  // namespace
