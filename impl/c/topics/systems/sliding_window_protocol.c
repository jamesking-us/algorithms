// Sliding-window protocol, Go-Back-N: the sender may have up to `window` frames sent but not yet
// acknowledged. The receiver accepts frames only in order and answers each arrival with a cumulative
// acknowledgement, the number of the next frame it expects. When the oldest unacknowledged frame
// times out, the sender goes back and sends it and every frame after it again.
#include "algoviz/topic.h"

static int min_int(int a, int b) { return b < a ? b : a; }

// Send the characters of data, one frame each, over a link that takes `delay` ticks each way and can
// send one frame a tick. lost_frames lists (frame, attempt) transmissions that are lost; lost_acks
// lists frames whose first arrival's acknowledgement is lost. Return the number of transmissions.
static int go_back_n(const char *data, int window, int delay, int timeout, const int (*lost_frames)[2], int nlost_frames,
                     const int *lost_acks, int nlost_acks, AvTracer *t) {
  const int n = (int)strlen(data);
  AvText *frames = av_text(t, "frames", data);
  AvText *delivered = av_text(t, "delivered", "");
  AvQueue *channel = av_queue(t, "to receiver", NULL);  // frame numbers on their way
  AvQueue *acks = av_queue(t, "to sender", NULL);       // acknowledgement numbers on their way
  AvInts channel_arrives = {0};
  AvInts acks_arrives = {0};
  int *sent = AV_NEW(int, n);                   // transmissions of each frame
  bool *ack_lost = AV_NEW(bool, nlost_acks);    // which lost acknowledgements have happened
  int send_base = 0;   // the oldest frame not yet acknowledged
  int next_frame = 0;  // the next frame to send
  int expected = 0;    // the receiver's next frame
  int deadline = -1;   // when the timer for frame `send_base` fires; -1 when it is not running
  int transmissions = 0;
  bool discarding = false;
  av_text_range(frames, "window", send_base, min_int(send_base + window, n) - 1);
  av_text_pointer(frames, "next", next_frame);
  int now = 0;
  while (send_base < n) {
    now++;
    av_set(t, "time", av_int(now));

    // Acknowledgements arrive at the sender. Each one acknowledges every frame before it.
    while (acks_arrives.len > 0 && acks_arrives.items[0] == now) {
      av_remove(&acks_arrives, 0);
      const int ack = av_queue_pop(acks);
      if (ack > send_base) {
        for (int k = send_base; k < ack; k++) {
          av_text_mark(frames, k, "done");
        }
        send_base = ack;
        av_text_range(frames, "window", send_base, min_int(send_base + window, n) - 1);
        deadline = send_base < next_frame ? now + timeout : -1;  // restart the timer, or stop it
        av_set(t, "timer", deadline >= 0 ? av_int(deadline) : av_null());
      }
    }

    // Frames arrive at the receiver, which takes only the one it expects.
    while (channel_arrives.len > 0 && channel_arrives.items[0] == now) {
      av_remove(&channel_arrives, 0);
      const int frame = av_queue_pop(channel);
      if (frame == expected) {
        av_text_append(delivered, av_format("%c", data[frame]));
        expected++;
        discarding = false;
      } else if (frame < expected) {
        av_notef(t,
                 "Frame %d arrives again: the receiver has it already, so it discards the copy and acknowledges %d "
                 "again",
                 frame, expected);
      } else if (!discarding) {
        av_notef(t, "Frame %d arrives but frame %d is missing: the receiver discards it and acknowledges %d again",
                 frame, expected, expected);
        discarding = true;
      }
      int lost = -1;
      for (int k = 0; k < nlost_acks; k++) {
        if (lost_acks[k] == frame && !ack_lost[k]) {
          lost = k;
          break;
        }
      }
      if (lost >= 0) {
        ack_lost[lost] = true;
        av_notef(t, "The acknowledgement %d is lost on the way back", expected);
      } else {
        av_queue_push(acks, expected);
        av_push(&acks_arrives, now + delay);
      }
    }

    // The timer for the oldest unacknowledged frame fires: go back and send it all again.
    if (deadline >= 0 && now >= deadline) {
      if (next_frame - 1 == send_base) {
        av_notef(t, "Timeout: frame %d was never acknowledged. Send it again", send_base);
      } else {
        av_notef(t, "Timeout: frame %d was never acknowledged. Go back and send frames %d to %d again", send_base,
                 send_base, next_frame - 1);
      }
      for (int k = send_base; k < next_frame; k++) {
        av_text_mark(frames, k, "idle");
      }
      next_frame = send_base;
      av_text_pointer(frames, "next", next_frame);
      deadline = now + timeout;
      av_set(t, "timer", av_int(deadline));
    }

    // Send the next frame if the window has room: one frame a tick.
    if (next_frame < send_base + window && next_frame < n) {
      sent[next_frame]++;
      transmissions++;
      av_set(t, "transmissions", av_int(transmissions));
      bool lost = false;
      for (int k = 0; k < nlost_frames; k++) {
        if (lost_frames[k][0] == next_frame && lost_frames[k][1] == sent[next_frame]) lost = true;
      }
      if (lost) {
        av_text_mark(frames, next_frame, "rejected");  // it never arrives
      } else {
        av_text_mark(frames, next_frame, "frontier");
        av_queue_push(channel, next_frame);
        av_push(&channel_arrives, now + delay);
      }
      if (deadline < 0) {
        deadline = now + timeout;  // the timer runs for the oldest frame in flight
        av_set(t, "timer", av_int(deadline));
      }
      next_frame++;
      av_text_pointer(frames, "next", next_frame < n ? next_frame : -1);
    }
  }
  av_notef(t, "All %d frames delivered in %d ticks with %d transmissions", n, now, transmissions);
  return transmissions;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "In flight");
  av_legend(t, "done", "Acknowledged");
  av_legend(t, "rejected", "Lost");
  const AvJson *lost_list = av_get(input, "lost_frames");
  const int nlost = av_len(lost_list);
  int (*lost_frames)[2] = av_alloc(sizeof(int[2]) * (size_t)(nlost > 0 ? nlost : 1));
  for (int k = 0; k < nlost; k++) {
    const AvJson *lost = av_at(lost_list, k);
    lost_frames[k][0] = (int)av_at_int(lost, 0);
    lost_frames[k][1] = (int)av_at_int(lost, 1);
  }
  const AvJson *lost_acks = av_get(input, "lost_acks");
  go_back_n(av_get_str(input, "data"), (int)av_get_int(input, "window"), (int)av_get_int(input, "delay"),
            (int)av_get_int(input, "timeout"), (const int(*)[2])lost_frames, nlost, av_as_ints(lost_acks),
            av_len(lost_acks), t);
}

ALGOVIZ_TOPIC("systems/sliding-window-protocol", run);
