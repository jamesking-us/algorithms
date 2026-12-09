// Egg dropping: the fewest drops that always find the highest floor an egg survives, with a few eggs to break.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Words for the floors from low to high that are still to be tested.
std::string span(int low, int high) {
  if (low > high) {
    return "nothing is left to test";
  }
  if (low == high) {
    return "floor " + std::to_string(low) + " is left to test";
  }
  return "floors " + std::to_string(low) + " to " + std::to_string(high) + " are left to test";
}

// Return the fewest drops that are always enough, however the eggs land, with this many eggs and floors.
int egg_drop(int eggs, int floors, Tracer& t) {
  std::vector<std::string> row_labels{"1 egg"};
  for (int e = 2; e <= eggs; e++) {
    row_labels.push_back(std::to_string(e) + " eggs");
  }
  std::vector<std::string> col_labels;
  for (int f = 0; f <= floors; f++) {
    col_labels.push_back(std::to_string(f));
  }
  TracedGrid drops = t.table("drops", row_labels, col_labels);
  // drops[e - 1][f]: the fewest drops that are always enough with e eggs and f floors to test
  std::vector<std::vector<int>> first(static_cast<std::size_t>(eggs),
                                      std::vector<int>(static_cast<std::size_t>(floors + 1), 0));
  // first[e - 1][f]: the floor that strategy drops from first
  for (int e = 1; e <= eggs; e++) {
    drops.set(e - 1, 0, 0);  // no floors to test: no drops
  }
  for (int f = 1; f <= floors; f++) {
    drops.set(0, f, f);  // one egg: try every floor from the bottom up
    first[0][static_cast<std::size_t>(f)] = 1;
  }

  for (int e = 2; e <= eggs; e++) {
    for (int f = 1; f <= floors; f++) {
      int best = -1;
      for (int x = 1; x <= f; x++) {  // drop from floor x of the f
        int breaks = drops.get(e - 2, x - 1);    // it breaks: the x - 1 floors below remain, with one egg fewer
        int survives = drops.get(e - 1, f - x);  // it survives: the f - x floors above remain
        int worst = 1 + std::max(breaks, survives);
        if (best == -1 || worst < best) {
          best = worst;
          first[static_cast<std::size_t>(e - 1)][static_cast<std::size_t>(f)] = x;
        }
      }
      drops.set(e - 1, f, best);
    }
  }
  int fewest = drops.value(eggs - 1, floors);
  t.set("fewest drops", fewest);

  // Follow the strategy down its worst case: each drop goes the way that leaves more drops to make.
  int eggs_left = eggs;
  int floors_left = floors;
  int safe = 0;  // floors safe + 1 to safe + floors_left are still in question
  while (floors_left > 0) {
    int x = first[static_cast<std::size_t>(eggs_left - 1)][static_cast<std::size_t>(floors_left)];
    drops.mark(eggs_left - 1, floors_left, "path");
    int floor = safe + x;
    if (eggs_left > 1 && drops.value(eggs_left - 2, x - 1) > drops.value(eggs_left - 1, floors_left - x)) {
      t.note("Drop from floor " + std::to_string(floor) + ". Worst case: it breaks, and " + span(safe + 1, floor - 1) +
             " with one egg fewer");
      eggs_left -= 1;
      floors_left = x - 1;
    } else {
      t.note("Drop from floor " + std::to_string(floor) + ". Worst case: it survives, and " +
             span(floor + 1, safe + floors_left));
      safe = floor;
      floors_left -= x;
    }
  }
  drops.mark(eggs_left - 1, floors_left, "path");
  return fewest;
}

void run(const Json& input, Tracer& t) {
  egg_drop(static_cast<int>(input["eggs"].as_int()), static_cast<int>(input["floors"].as_int()), t);
}

ALGOVIZ_TOPIC("dynamic-programming/egg-dropping", run)

}  // namespace
