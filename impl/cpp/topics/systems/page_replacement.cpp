// Page replacement: when a page is needed and every frame is full, FIFO evicts the page loaded
// longest ago, LRU the page used longest ago, and the optimal policy the page not needed for the
// longest time to come.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> kPolicies = {"FIFO", "LRU", "optimal"};

// The next position after `now` at which `page` is referenced, or references.size() if never.
int next_use(const std::vector<int>& references, int now, int page) {
  for (int i = now + 1; i < static_cast<int>(references.size()); i++) {
    if (references[i] == page) return i;
  }
  return static_cast<int>(references.size());
}

// The frame whose page is evicted. Every frame is full.
int victim(const std::string& policy, const std::vector<int>& references, int now, const std::vector<int>& pages,
           const std::vector<int>& last_used, std::optional<TracedQueue>& order, Tracer& t) {
  const int frame_count = static_cast<int>(pages.size());
  if (policy == "FIFO") {
    int oldest = order->pop();
    int frame = 0;
    while (pages[frame] != oldest) frame++;
    return frame;
  }
  if (policy == "LRU") {
    int frame = 0;
    for (int f = 1; f < frame_count; f++) {
      if (last_used[f] < last_used[frame]) frame = f;
    }
    t.note("Evict page " + std::to_string(pages[frame]) + ": its last use, at reference " +
           std::to_string(last_used[frame]) + ", is the oldest");
    return frame;
  }
  int frame = 0;
  int farthest = next_use(references, now, pages[0]);
  for (int f = 1; f < frame_count; f++) {
    int upcoming = next_use(references, now, pages[f]);
    if (upcoming > farthest) {
      frame = f;
      farthest = upcoming;
    }
  }
  if (farthest == static_cast<int>(references.size())) {
    t.note("Evict page " + std::to_string(pages[frame]) + ": it is never needed again");
  } else {
    t.note("Evict page " + std::to_string(pages[frame]) + ": it is next needed at reference " +
           std::to_string(farthest) + ", the furthest ahead");
  }
  return frame;
}

// Serve every reference under one policy. Column i of the table shows the frames after
// reference i, with a fault or a hit marked. Return the number of faults.
int simulate(const std::string& policy, const std::vector<int>& references, int frame_count, Tracer& t) {
  std::vector<std::string> rows;
  for (int f = 0; f < frame_count; f++) rows.push_back("frame " + std::to_string(f));
  std::vector<std::string> columns;
  for (int page : references) columns.push_back(std::to_string(page));
  TracedGrid table = t.table(policy, rows, columns);
  std::optional<TracedQueue> order;  // pages in the order they were loaded
  if (policy == "FIFO") order.emplace(t.queue("FIFO queue"));
  std::vector<int> pages(static_cast<std::size_t>(frame_count), -1);     // the page in each frame, or -1 for an empty frame
  std::vector<int> last_used(static_cast<std::size_t>(frame_count), 0);  // for LRU: when each frame's page was last referenced
  int faults = 0;
  for (int now = 0; now < static_cast<int>(references.size()); now++) {
    int page = references[now];
    int frame = -1;
    for (int f = 0; f < frame_count; f++) {
      if (pages[f] == page) {
        frame = f;
        break;
      }
    }
    bool hit = frame >= 0;
    if (!hit) {
      faults++;
      t.set(policy + " faults", faults);
      for (int f = 0; f < frame_count; f++) {
        if (pages[f] < 0) {
          frame = f;  // an empty frame needs no eviction
          break;
        }
      }
      if (frame < 0) {
        frame = victim(policy, references, now, pages, last_used, order, t);
      }
      pages[frame] = page;
      if (order) order->push(page);
    }
    last_used[frame] = now;

    for (int f = 0; f < frame_count; f++) {  // draw this step's column
      if (pages[f] >= 0) table.set(f, now, pages[f]);
    }
    table.mark(frame, now, hit ? "target" : "frontier");  // a hit finds its page; a fault brings one in
  }
  return faults;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Fault");
  t.legend("target", "Hit");
  std::vector<int> references = input["references"].as_int_vector();
  int frames = static_cast<int>(input["frames"].as_int());
  for (const std::string& policy : kPolicies) {
    simulate(policy, references, frames, t);
  }
}

ALGOVIZ_TOPIC("systems/page-replacement", run)

}  // namespace
