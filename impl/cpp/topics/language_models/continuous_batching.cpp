// Continuous batching: an inference server runs a fixed number of requests side by side, one token
// for each of them per step. Static batching fills the slots once and admits nobody until the whole
// batch has finished, so a slot whose request ended early sits idle. Continuous batching gives a slot
// to the next waiting request in the step it becomes free.
//
// Nothing is generated here: a request is an arrival time and a number of output tokens, both made up.
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kArrives = 0, kTokens = 1, kStatic = 2, kContinuous = 3;  // the rows of the requests table
const std::vector<std::string> ROWS = {"arrives", "tokens", "static latency", "continuous latency"};
constexpr int kFree = -1;

struct Request {
  int arrives = 0;
  int tokens = 0;
};

// total / count to one decimal place, written the same way in every language.
std::string tenths(int total, int count) {
  const int scaled = (total * 10 + count / 2) / count;
  return std::to_string(scaled / 10) + "." + std::to_string(scaled % 10);
}

// Run every request to its end. Returns each one's finishing step.
std::vector<int> serve(const std::vector<Request>& requests, int slots, bool continuous, TracedGrid& timeline,
                       TracedQueue& waiting, TracedGrid& summary, Tracer& t) {
  const int n = static_cast<int>(requests.size());
  std::vector<int> running(static_cast<std::size_t>(slots), kFree);  // the request in each slot
  std::vector<int> left;                                              // tokens each request still has to write
  for (const Request& request : requests) left.push_back(request.tokens);
  std::vector<int> finished(requests.size(), 0);
  int arrived = 0;
  int done = 0;
  int step = 0;
  while (done < n) {
    t.set("step", step);
    while (arrived < n && requests[static_cast<std::size_t>(arrived)].arrives <= step) {
      waiting.push(arrived + 1);
      arrived++;
    }

    // Admission. Static batching waits until every slot is free; continuous batching fills any free slot.
    const bool batch_over = std::all_of(running.begin(), running.end(), [](int request) { return request == kFree; });
    for (int s = 0; s < slots; s++) {
      if (running[static_cast<std::size_t>(s)] == kFree && (continuous || batch_over) && !waiting.empty()) {
        running[static_cast<std::size_t>(s)] = waiting.pop() - 1;
      }
    }

    // One step of the model: every running request writes one token.
    for (int s = 0; s < slots; s++) {
      const int request = running[static_cast<std::size_t>(s)];
      if (request != kFree) {
        const std::size_t r = static_cast<std::size_t>(request);
        timeline.set(s, step, request + 1);
        left[r]--;
        if (left[r] == 0) {
          timeline.mark(s, step, "done");
          finished[r] = step + 1;
          done++;
          summary.set(continuous ? kContinuous : kStatic, request, finished[r] - requests[r].arrives);
        }
      } else if (!waiting.empty()) {
        timeline.mark(s, step, "rejected");  // a free slot while somebody waits
      }
    }
    for (int s = 0; s < slots; s++) {
      const int request = running[static_cast<std::size_t>(s)];
      if (request != kFree && left[static_cast<std::size_t>(request)] == 0) running[static_cast<std::size_t>(s)] = kFree;
    }
    step++;
  }
  return finished;
}

int total_latency(const std::vector<Request>& requests, const std::vector<int>& finished) {
  int total = 0;
  for (std::size_t i = 0; i < requests.size(); i++) total += finished[i] - requests[i].arrives;
  return total;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Last token of a request");
  t.legend("rejected", "Idle slot while a request waits");
  std::vector<Request> requests;
  for (const Json& item : input["requests"].as_array()) {
    requests.push_back({static_cast<int>(item[0].as_int()), static_cast<int>(item[1].as_int())});
  }
  const int slots = static_cast<int>(input["slots"].as_int());
  const int n = static_cast<int>(requests.size());
  std::vector<std::string> numbers;
  for (int i = 0; i < n; i++) numbers.push_back(std::to_string(i + 1));
  TracedGrid summary = t.table("requests", ROWS, numbers);
  int total_tokens = 0;
  for (int i = 0; i < n; i++) {
    summary.set(kArrives, i, requests[static_cast<std::size_t>(i)].arrives);
    summary.set(kTokens, i, requests[static_cast<std::size_t>(i)].tokens);
    total_tokens += requests[static_cast<std::size_t>(i)].tokens;
  }

  // A first run of each policy without drawing tells how many steps the timelines need.
  Tracer quiet = Tracer::none();
  std::vector<std::string> slot_names;
  for (int s = 0; s < slots; s++) slot_names.push_back("slot " + std::to_string(s + 1));
  const std::vector<std::string> longest(static_cast<std::size_t>(requests.back().arrives + total_tokens), "");
  int horizon = 0;
  for (const bool continuous : {false, true}) {
    TracedGrid blank = quiet.table("timeline", slot_names, longest);
    TracedQueue nobody = quiet.queue("waiting");
    TracedGrid unseen = quiet.table("requests", ROWS, numbers);
    const std::vector<int> finished = serve(requests, slots, continuous, blank, nobody, unseen, quiet);
    horizon = std::max(horizon, *std::max_element(finished.begin(), finished.end()));
  }
  std::vector<std::string> steps;
  for (int c = 0; c < horizon; c++) steps.push_back(std::to_string(c));
  TracedQueue waiting = t.queue("waiting");

  t.note("Static batching: nobody is admitted until every request of the batch has finished");
  TracedGrid static_timeline = t.table("static", slot_names, steps);
  const std::vector<int> fixed = serve(requests, slots, false, static_timeline, waiting, summary, t);
  t.set("static: all finished at", *std::max_element(fixed.begin(), fixed.end()));
  t.set("static: mean latency", tenths(total_latency(requests, fixed), n));

  t.note("Continuous batching: a free slot is filled in the same step");
  TracedGrid continuous_timeline = t.table("continuous", slot_names, steps);
  const std::vector<int> rolling = serve(requests, slots, true, continuous_timeline, waiting, summary, t);
  t.set("continuous: all finished at", *std::max_element(rolling.begin(), rolling.end()));
  t.set("continuous: mean latency", tenths(total_latency(requests, rolling), n));
}

ALGOVIZ_TOPIC("language-models/continuous-batching", run)

}  // namespace
