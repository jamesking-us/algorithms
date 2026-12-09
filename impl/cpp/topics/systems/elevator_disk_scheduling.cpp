// Disk scheduling: the head of a disk serves a queue of cylinder requests. FCFS takes them in the
// order they came, SSTF always the nearest, SCAN sweeps to the end of the disk and back like an
// elevator, and C-SCAN sweeps one way only, jumping back to the start for the next sweep.
#include <cstdlib>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> kPolicies = {"FCFS", "SSTF", "SCAN", "C-SCAN"};
constexpr int kUp = 1;
constexpr int kDown = -1;
constexpr int kEither = 0;

// The waiting request closest to the head, looking only up, only down or either way.
// Ties go to the request that came first. -1 if there is none.
int nearest(TracedArray& queue, const std::vector<bool>& served, int head, int direction) {
  int best = -1;
  int best_distance = 0;
  for (int i = 0; i < queue.size(); i++) {
    if (served[static_cast<std::size_t>(i)]) continue;
    int cylinder = queue.get(i);
    if ((direction == kUp && cylinder < head) || (direction == kDown && cylinder > head)) continue;
    int distance = std::abs(cylinder - head);
    if (best < 0 || distance < best_distance) {
      best = i;
      best_distance = distance;
    }
  }
  return best;
}

// Serve every request under one policy, plotting the head's cylinder against the distance it
// has travelled. Return the total seek distance.
int serve(const std::string& policy, TracedArray& queue, int cylinders, int start, int direction, TracedPlot& chart,
          Tracer& t) {
  int n = queue.size();
  std::vector<bool> served(static_cast<std::size_t>(n), false);
  int head = start;
  int moved = 0;
  chart.add(policy, moved, head);
  int left = n;
  int fcfs_next = 0;
  while (left > 0) {
    int k;
    if (policy == "FCFS") {
      k = fcfs_next;
      queue.get(k);
      fcfs_next++;
    } else if (policy == "SSTF") {
      k = nearest(queue, served, head, kEither);
    } else {
      k = nearest(queue, served, head, direction);
    }
    if (k < 0) {
      // Nothing is left ahead: run on to the edge of the disk.
      int edge = direction == kUp ? cylinders - 1 : 0;
      moved += std::abs(edge - head);
      head = edge;
      chart.add(policy, moved, head);
      if (policy == "SCAN") {
        t.note("SCAN: no request left ahead, so the head runs on to cylinder " + std::to_string(edge) +
               " and turns round");
        direction = -direction;
      } else {
        int other = direction == kUp ? 0 : cylinders - 1;
        t.note("C-SCAN: the head runs on to cylinder " + std::to_string(edge) + " and returns to cylinder " +
               std::to_string(other) + " without serving");
        moved += std::abs(other - head);
        head = other;
        chart.add(policy, moved, head);
      }
      continue;
    }
    int cylinder = queue.peek(k);
    moved += std::abs(cylinder - head);
    head = cylinder;
    served[static_cast<std::size_t>(k)] = true;
    left--;
    queue.mark(k, "done");
    chart.add(policy, moved, head);
  }
  t.set(policy + " seek", moved);
  return moved;
}

// Run the four policies on the same queue. Return each one's total seek distance.
std::vector<int> compare(const std::vector<int>& requests, int cylinders, int start, int direction, Tracer& t) {
  TracedArray queue = t.array("requests", requests);
  TracedPlot chart = t.plot("head", kPolicies, "distance travelled", "cylinder");
  const std::vector<std::string> explanations = {
      "First come, first served: the requests in the order they came",
      "Shortest seek time first: always the nearest request, in either direction",
      "SCAN: keep moving one way, serving what is passed, to the end of the disk; then turn",
      "C-SCAN: serve in one direction only; from the end, return to the other end without serving",
  };
  std::vector<int> seeks;
  for (std::size_t p = 0; p < kPolicies.size(); p++) {
    if (p > 0) {
      for (int i = 0; i < queue.size(); i++) queue.mark(i, "idle");  // every request waits again
    }
    t.note(explanations[p]);
    seeks.push_back(serve(kPolicies[p], queue, cylinders, start, direction, chart, t));
  }
  return seeks;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Served");
  int direction = input["direction"].as_string() == "up" ? kUp : kDown;
  compare(input["requests"].as_int_vector(), static_cast<int>(input["cylinders"].as_int()),
          static_cast<int>(input["head"].as_int()), direction, t);
}

ALGOVIZ_TOPIC("systems/elevator-disk-scheduling", run)

}  // namespace
