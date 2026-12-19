// Continuous batching: an inference server runs a fixed number of requests side by side, one token
// for each of them per step. Static batching fills the slots once and admits nobody until the whole
// batch has finished, so a slot whose request ended early sits idle. Continuous batching gives a slot
// to the next waiting request in the step it becomes free.
//
// Nothing is generated here: a request is an arrival time and a number of output tokens, both made up.
#include "algoviz/topic.h"

enum { ARRIVES = 0, TOKENS = 1, STATIC = 2, CONTINUOUS = 3 };  // the rows of the requests table
static const char *const ROWS[] = {"arrives", "tokens", "static latency", "continuous latency"};
enum { FREE = -1 };

typedef struct {
  int arrives;
  int tokens;
} Request;

// total / count to one decimal place, written the same way in every language.
static const char *tenths(int total, int count) {
  const int scaled = (total * 10 + count / 2) / count;
  return av_format("%d.%d", scaled / 10, scaled % 10);
}

// Run every request to its end. Returns each one's finishing step.
static int *serve(const Request *requests, int n, int slots, bool continuous, AvGrid *timeline, AvQueue *waiting,
                  AvGrid *summary, AvTracer *t) {
  int *running = AV_NEW(int, slots > 0 ? slots : 1);  // the request in each slot
  for (int s = 0; s < slots; s++) running[s] = FREE;
  int *left = AV_NEW(int, n > 0 ? n : 1);  // tokens each request still has to write
  for (int i = 0; i < n; i++) left[i] = requests[i].tokens;
  int *finished = AV_NEW(int, n > 0 ? n : 1);
  int arrived = 0;
  int done = 0;
  int step = 0;
  while (done < n) {
    av_set(t, "step", av_int(step));
    while (arrived < n && requests[arrived].arrives <= step) {
      av_queue_push(waiting, arrived + 1);
      arrived++;
    }

    // Admission. Static batching waits until every slot is free; continuous batching fills any free slot.
    bool batch_over = true;
    for (int s = 0; s < slots; s++) {
      if (running[s] != FREE) batch_over = false;
    }
    for (int s = 0; s < slots; s++) {
      if (running[s] == FREE && (continuous || batch_over) && !av_queue_empty(waiting)) {
        running[s] = av_queue_pop(waiting) - 1;
      }
    }

    // One step of the model: every running request writes one token.
    for (int s = 0; s < slots; s++) {
      const int request = running[s];
      if (request != FREE) {
        av_grid_set(timeline, s, step, request + 1);
        left[request]--;
        if (left[request] == 0) {
          av_grid_mark(timeline, s, step, "done");
          finished[request] = step + 1;
          done++;
          av_grid_set(summary, continuous ? CONTINUOUS : STATIC, request, finished[request] - requests[request].arrives);
        }
      } else if (!av_queue_empty(waiting)) {
        av_grid_mark(timeline, s, step, "rejected");  // a free slot while somebody waits
      }
    }
    for (int s = 0; s < slots; s++) {
      const int request = running[s];
      if (request != FREE && left[request] == 0) running[s] = FREE;
    }
    step++;
  }
  return finished;
}

static int total_latency(const Request *requests, int n, const int *finished) {
  int total = 0;
  for (int i = 0; i < n; i++) total += finished[i] - requests[i].arrives;
  return total;
}

static int largest_of(const int *values, int n) {
  int largest = values[0];
  for (int i = 1; i < n; i++) {
    if (values[i] > largest) largest = values[i];
  }
  return largest;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Last token of a request");
  av_legend(t, "rejected", "Idle slot while a request waits");
  const AvJson *items = av_get(input, "requests");
  const int n = av_len(items);
  Request *requests = AV_NEW(Request, n > 0 ? n : 1);
  for (int i = 0; i < n; i++) {
    const AvJson *item = av_at(items, i);
    requests[i] = (Request){(int)av_at_int(item, 0), (int)av_at_int(item, 1)};
  }
  const int slots = (int)av_get_int(input, "slots");
  const char **numbers = AV_NEW(const char *, n > 0 ? n : 1);
  for (int i = 0; i < n; i++) numbers[i] = av_format("%d", i + 1);
  AvGrid *summary = av_table(t, "requests", ROWS, 4, numbers, n);
  int total_tokens = 0;
  for (int i = 0; i < n; i++) {
    av_grid_set(summary, ARRIVES, i, requests[i].arrives);
    av_grid_set(summary, TOKENS, i, requests[i].tokens);
    total_tokens += requests[i].tokens;
  }

  // A first run of each policy without drawing tells how many steps the timelines need.
  AvTracer *quiet = av_tracer_none();
  const char **slot_names = AV_NEW(const char *, slots > 0 ? slots : 1);
  for (int s = 0; s < slots; s++) slot_names[s] = av_format("slot %d", s + 1);
  const int longest_count = requests[n - 1].arrives + total_tokens;
  const char **longest = AV_NEW(const char *, longest_count > 0 ? longest_count : 1);
  for (int c = 0; c < longest_count; c++) longest[c] = "";
  int horizon = 0;
  static const bool POLICIES[] = {false, true};
  for (int p = 0; p < 2; p++) {
    const bool continuous = POLICIES[p];
    AvGrid *blank = av_table(quiet, "timeline", slot_names, slots, longest, longest_count);
    AvQueue *nobody = av_queue(quiet, "waiting", NULL);
    AvGrid *unseen = av_table(quiet, "requests", ROWS, 4, numbers, n);
    const int *finished = serve(requests, n, slots, continuous, blank, nobody, unseen, quiet);
    const int last = largest_of(finished, n);
    if (last > horizon) horizon = last;
  }
  const char **steps = AV_NEW(const char *, horizon > 0 ? horizon : 1);
  for (int c = 0; c < horizon; c++) steps[c] = av_format("%d", c);
  AvQueue *waiting = av_queue(t, "waiting", NULL);

  av_note(t, "Static batching: nobody is admitted until every request of the batch has finished");
  AvGrid *static_timeline = av_table(t, "static", slot_names, slots, steps, horizon);
  const int *fixed = serve(requests, n, slots, false, static_timeline, waiting, summary, t);
  av_set(t, "static: all finished at", av_int(largest_of(fixed, n)));
  av_set(t, "static: mean latency", av_str(tenths(total_latency(requests, n, fixed), n)));

  av_note(t, "Continuous batching: a free slot is filled in the same step");
  AvGrid *continuous_timeline = av_table(t, "continuous", slot_names, slots, steps, horizon);
  const int *rolling = serve(requests, n, slots, true, continuous_timeline, waiting, summary, t);
  av_set(t, "continuous: all finished at", av_int(largest_of(rolling, n)));
  av_set(t, "continuous: mean latency", av_str(tenths(total_latency(requests, n, rolling), n)));
}

ALGOVIZ_TOPIC("language-models/continuous-batching", run);
