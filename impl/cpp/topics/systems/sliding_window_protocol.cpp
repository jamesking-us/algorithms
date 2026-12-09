// Sliding-window protocol, Go-Back-N: the sender may have up to `window` frames sent but not yet
// acknowledged. The receiver accepts frames only in order and answers each arrival with a cumulative
// acknowledgement, the number of the next frame it expects. When the oldest unacknowledged frame
// times out, the sender goes back and sends it and every frame after it again.
#include <algorithm>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Send the characters of data, one frame each, over a link that takes `delay` ticks each way and can
// send one frame a tick. lost_frames lists (frame, attempt) transmissions that are lost; lost_acks
// lists frames whose first arrival's acknowledgement is lost. Return what the receiver delivered and
// the number of transmissions.
std::pair<std::string, int> go_back_n(const std::string& data, int window, int delay, int timeout,
                                      const std::vector<std::pair<int, int>>& lost_frames,
                                      const std::vector<int>& lost_acks, Tracer& t) {
  const int n = static_cast<int>(data.size());
  TracedText frames = t.text("frames", data);
  TracedText delivered = t.text("delivered", "");
  TracedQueue channel = t.queue("to receiver");  // frame numbers on their way
  TracedQueue acks = t.queue("to sender");       // acknowledgement numbers on their way
  std::deque<int> channel_arrives;
  std::deque<int> acks_arrives;
  std::vector<int> sent(static_cast<std::size_t>(n), 0);           // transmissions of each frame
  std::vector<bool> ack_lost(lost_acks.size(), false);  // which lost acknowledgements have happened
  int send_base = 0;        // the oldest frame not yet acknowledged
  int next_frame = 0;  // the next frame to send
  int expected = 0;    // the receiver's next frame
  int deadline = -1;   // when the timer for frame `send_base` fires; -1 when it is not running
  int transmissions = 0;
  bool discarding = false;
  frames.range("window", send_base, std::min(send_base + window, n) - 1);
  frames.pointer("next", next_frame);
  int now = 0;
  while (send_base < n) {
    now++;
    t.set("time", now);

    // Acknowledgements arrive at the sender. Each one acknowledges every frame before it.
    while (!acks_arrives.empty() && acks_arrives.front() == now) {
      acks_arrives.pop_front();
      const int ack = acks.pop();
      if (ack > send_base) {
        for (int k = send_base; k < ack; k++) {
          frames.mark(k, "done");
        }
        send_base = ack;
        frames.range("window", send_base, std::min(send_base + window, n) - 1);
        deadline = send_base < next_frame ? now + timeout : -1;  // restart the timer, or stop it
        t.set("timer", deadline >= 0 ? Json(deadline) : Json());
      }
    }

    // Frames arrive at the receiver, which takes only the one it expects.
    while (!channel_arrives.empty() && channel_arrives.front() == now) {
      channel_arrives.pop_front();
      const int frame = channel.pop();
      if (frame == expected) {
        delivered.append(std::string(1, data[frame]));
        expected++;
        discarding = false;
      } else if (frame < expected) {
        t.note("Frame " + std::to_string(frame) +
               " arrives again: the receiver has it already, so it discards the copy and acknowledges " +
               std::to_string(expected) + " again");
      } else if (!discarding) {
        t.note("Frame " + std::to_string(frame) + " arrives but frame " + std::to_string(expected) +
               " is missing: the receiver discards it and acknowledges " + std::to_string(expected) + " again");
        discarding = true;
      }
      int lost = -1;
      for (int k = 0; k < static_cast<int>(lost_acks.size()); k++) {
        if (lost_acks[k] == frame && !ack_lost[k]) {
          lost = k;
          break;
        }
      }
      if (lost >= 0) {
        ack_lost[lost] = true;
        t.note("The acknowledgement " + std::to_string(expected) + " is lost on the way back");
      } else {
        acks.push(expected);
        acks_arrives.push_back(now + delay);
      }
    }

    // The timer for the oldest unacknowledged frame fires: go back and send it all again.
    if (deadline >= 0 && now >= deadline) {
      if (next_frame - 1 == send_base) {
        t.note("Timeout: frame " + std::to_string(send_base) + " was never acknowledged. Send it again");
      } else {
        t.note("Timeout: frame " + std::to_string(send_base) + " was never acknowledged. Go back and send frames " +
               std::to_string(send_base) + " to " + std::to_string(next_frame - 1) + " again");
      }
      for (int k = send_base; k < next_frame; k++) {
        frames.mark(k, "idle");
      }
      next_frame = send_base;
      frames.pointer("next", next_frame);
      deadline = now + timeout;
      t.set("timer", deadline);
    }

    // Send the next frame if the window has room: one frame a tick.
    if (next_frame < send_base + window && next_frame < n) {
      sent[next_frame]++;
      transmissions++;
      t.set("transmissions", transmissions);
      const std::pair<int, int> attempt{next_frame, sent[next_frame]};
      if (std::find(lost_frames.begin(), lost_frames.end(), attempt) != lost_frames.end()) {
        frames.mark(next_frame, "rejected");  // it never arrives
      } else {
        frames.mark(next_frame, "frontier");
        channel.push(next_frame);
        channel_arrives.push_back(now + delay);
      }
      if (deadline < 0) {
        deadline = now + timeout;  // the timer runs for the oldest frame in flight
        t.set("timer", deadline);
      }
      next_frame++;
      frames.pointer("next", next_frame < n ? next_frame : -1);
    }
  }
  t.note("All " + std::to_string(n) + " frames delivered in " + std::to_string(now) + " ticks with " +
         std::to_string(transmissions) + " transmissions");
  return {delivered.str(), transmissions};
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "In flight");
  t.legend("done", "Acknowledged");
  t.legend("rejected", "Lost");
  std::vector<std::pair<int, int>> lost_frames;
  for (const Json& lost : input["lost_frames"].as_array()) {
    lost_frames.emplace_back(static_cast<int>(lost[0].as_int()), static_cast<int>(lost[1].as_int()));
  }
  go_back_n(input["data"].as_string(), static_cast<int>(input["window"].as_int()),
            static_cast<int>(input["delay"].as_int()), static_cast<int>(input["timeout"].as_int()), lost_frames,
            input["lost_acks"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("systems/sliding-window-protocol", run)

}  // namespace
