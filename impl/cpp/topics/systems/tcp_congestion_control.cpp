// TCP congestion control: the sender keeps a congestion window, cwnd, of segments it may have in
// flight in one round trip. Slow start doubles it every round trip until it reaches ssthresh;
// congestion avoidance then adds one segment a round trip. Three duplicate acknowledgements mean one
// segment was lost but later ones got through: Reno halves the window (fast recovery), Tahoe starts
// again from one. A timeout means nothing got through: back to one segment and slow start.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int CWND = 0, SSTHRESH = 1;  // the rows of the window table

// Run for `rtts` round trips and return the window used in each. The path drops segments when more
// than `capacity` are in flight; a timeout happens in the round trips listed in `timeouts`. variant
// is "reno" or "tahoe".
std::vector<int> congestion_control(int rtts, int ssthresh, int capacity, const std::vector<int>& timeouts,
                                    const std::string& variant, Tracer& t) {
  std::vector<std::string> columns;
  for (int r = 1; r <= rtts; r++) columns.push_back(std::to_string(r));
  TracedGrid window = t.table("window", {"cwnd", "ssthresh"}, columns);
  TracedPlot chart = t.plot("congestion window", {"cwnd", "ssthresh"}, "round trip", "segments");
  int cwnd = 1;
  std::vector<int> used;
  int sent = 0;
  bool avoiding = false;  // in congestion avoidance rather than slow start
  for (int r = 1; r <= rtts; r++) {
    const int column = r - 1;
    window.set(CWND, column, cwnd);
    window.set(SSTHRESH, column, ssthresh);
    chart.add("cwnd", r, cwnd);
    chart.add("ssthresh", r, ssthresh);
    used.push_back(cwnd);
    sent += cwnd;
    t.set("segments sent", sent);
    if (std::find(timeouts.begin(), timeouts.end(), r) != timeouts.end()) {
      window.mark(CWND, column, "pivot");
      ssthresh = std::max(cwnd / 2, 2);
      t.note("Timeout in round trip " + std::to_string(r) + ": no acknowledgements came back. ssthresh = " +
             std::to_string(ssthresh) + ", and cwnd starts again from 1");
      cwnd = 1;
      avoiding = false;
    } else if (cwnd > capacity) {
      window.mark(CWND, column, "rejected");
      ssthresh = std::max(cwnd / 2, 2);
      if (variant == "reno") {
        t.note(std::to_string(cwnd) + " segments overflow the path: three duplicate acknowledgements. " +
               "Fast recovery halves cwnd to ssthresh = " + std::to_string(ssthresh));
        cwnd = ssthresh;
        avoiding = true;
      } else {
        t.note(std::to_string(cwnd) + " segments overflow the path: three duplicate acknowledgements. " +
               "ssthresh = " + std::to_string(ssthresh) + ", and Tahoe starts again from 1");
        cwnd = 1;
        avoiding = false;
      }
    } else if (cwnd < ssthresh) {
      window.mark(CWND, column, "frontier");
      cwnd = std::min(2 * cwnd, ssthresh);  // every acknowledgement adds a segment: doubling
    } else {
      window.mark(CWND, column, "visited");
      if (!avoiding) {
        t.note("cwnd has reached ssthresh = " + std::to_string(ssthresh) +
               ": congestion avoidance adds one segment a round trip");
        avoiding = true;
      }
      cwnd++;
    }
  }
  return used;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Slow start");
  t.legend("visited", "Congestion avoidance");
  t.legend("rejected", "Three duplicate acks");
  t.legend("pivot", "Timeout");
  congestion_control(static_cast<int>(input["rtts"].as_int()), static_cast<int>(input["ssthresh"].as_int()),
                     static_cast<int>(input["capacity"].as_int()), input["timeouts"].as_int_vector(),
                     input["variant"].as_string(), t);
}

ALGOVIZ_TOPIC("systems/tcp-congestion-control", run)

}  // namespace
