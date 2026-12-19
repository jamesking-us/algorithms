// TCP congestion control: the sender keeps a congestion window, cwnd, of segments it may have in
// flight in one round trip. Slow start doubles it every round trip until it reaches ssthresh;
// congestion avoidance then adds one segment a round trip. Three duplicate acknowledgements mean one
// segment was lost but later ones got through: Reno halves the window (fast recovery), Tahoe starts
// again from one. A timeout means nothing got through: back to one segment and slow start.
#include "algoviz/topic.h"

enum { CWND = 0, SSTHRESH = 1 };  // the rows of the window table

// Run for `rtts` round trips and return the window used in each. The path drops segments when more
// than `capacity` are in flight; a timeout happens in the round trips listed in `timeouts`. variant
// is "reno" or "tahoe".
static int *congestion_control(int rtts, int ssthresh, int capacity, const int *timeouts, int ntimeouts,
                               const char *variant, AvTracer *t) {
  const char **columns = AV_NEW(const char *, rtts > 0 ? rtts : 1);
  for (int r = 1; r <= rtts; r++) columns[r - 1] = av_format("%d", r);
  const char *rows[] = {"cwnd", "ssthresh"};
  AvGrid *window = av_table(t, "window", rows, 2, columns, rtts);
  AvPlot *chart = av_plot(t, "congestion window", rows, 2, "round trip", "segments");
  int cwnd = 1;
  int *used = AV_NEW(int, rtts > 0 ? rtts : 1);
  int sent = 0;
  bool avoiding = false;  // in congestion avoidance rather than slow start
  for (int r = 1; r <= rtts; r++) {
    const int column = r - 1;
    av_grid_set(window, CWND, column, cwnd);
    av_grid_set(window, SSTHRESH, column, ssthresh);
    av_plot_add(chart, "cwnd", r, cwnd);
    av_plot_add(chart, "ssthresh", r, ssthresh);
    used[column] = cwnd;
    sent += cwnd;
    av_set(t, "segments sent", av_int(sent));
    bool timeout = false;
    for (int k = 0; k < ntimeouts; k++) timeout = timeout || timeouts[k] == r;
    if (timeout) {
      av_grid_mark(window, CWND, column, "pivot");
      ssthresh = cwnd / 2 < 2 ? 2 : cwnd / 2;
      av_notef(t, "Timeout in round trip %d: no acknowledgements came back. ssthresh = %d, and cwnd starts again from 1",
               r, ssthresh);
      cwnd = 1;
      avoiding = false;
    } else if (cwnd > capacity) {
      av_grid_mark(window, CWND, column, "rejected");
      ssthresh = cwnd / 2 < 2 ? 2 : cwnd / 2;
      if (strcmp(variant, "reno") == 0) {
        av_notef(t,
                 "%d segments overflow the path: three duplicate acknowledgements. Fast recovery halves cwnd to "
                 "ssthresh = %d",
                 cwnd, ssthresh);
        cwnd = ssthresh;
        avoiding = true;
      } else {
        av_notef(t,
                 "%d segments overflow the path: three duplicate acknowledgements. ssthresh = %d, and Tahoe starts "
                 "again from 1",
                 cwnd, ssthresh);
        cwnd = 1;
        avoiding = false;
      }
    } else if (cwnd < ssthresh) {
      av_grid_mark(window, CWND, column, "frontier");
      cwnd = ssthresh < 2 * cwnd ? ssthresh : 2 * cwnd;  // every acknowledgement adds a segment: doubling
    } else {
      av_grid_mark(window, CWND, column, "visited");
      if (!avoiding) {
        av_notef(t, "cwnd has reached ssthresh = %d: congestion avoidance adds one segment a round trip", ssthresh);
        avoiding = true;
      }
      cwnd++;
    }
  }
  return used;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Slow start");
  av_legend(t, "visited", "Congestion avoidance");
  av_legend(t, "rejected", "Three duplicate acks");
  av_legend(t, "pivot", "Timeout");
  const AvJson *timeouts = av_get(input, "timeouts");
  congestion_control((int)av_get_int(input, "rtts"), (int)av_get_int(input, "ssthresh"),
                     (int)av_get_int(input, "capacity"), av_as_ints(timeouts), av_len(timeouts),
                     av_get_str(input, "variant"), t);
}

ALGOVIZ_TOPIC("systems/tcp-congestion-control", run);
