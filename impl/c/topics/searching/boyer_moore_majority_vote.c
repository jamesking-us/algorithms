// Boyer-Moore majority vote: one candidate and one counter find the value held by more than half.
#include "algoviz/topic.h"

// Return the value that fills more than half of a, or -1 if there is none. Values are >= 0.
static int majority(AvArray *a, AvTracer *t) {
  // Pass 1: each value votes for the candidate or against it; a new candidate starts at zero votes.
  int candidate = -1;
  int count = 0;
  int held = -1;
  for (int i = 0; i < av_array_size(a); i++) {
    av_array_pointer(a, "i", i);
    int value = av_array_get(a, i);
    if (count == 0) {
      if (held >= 0) av_array_mark(a, held, "idle");
      candidate = value;
      held = i;
      av_array_mark(a, held, "pivot");
      av_set(t, "candidate", av_int(candidate));
    }
    if (value == candidate) {
      count++;
    } else {
      count--;
    }
    av_set(t, "count", av_int(count));
  }
  av_array_pointer(a, "i", -1);

  // Pass 2: the survivor is the only possible majority. Count it to be sure.
  int occurrences = 0;
  for (int i = 0; i < av_array_size(a); i++) {
    av_array_pointer(a, "i", i);
    if (av_array_get(a, i) == candidate) {
      occurrences++;
      av_array_mark(a, i, "target");
      av_set(t, "occurrences", av_int(occurrences));
    } else {
      av_array_mark(a, i, "rejected");
    }
  }
  av_array_pointer(a, "i", -1);
  if (2 * occurrences > av_array_size(a)) {
    av_set(t, "majority", av_int(candidate));
    return candidate;
  }
  av_note(t, "The candidate fills only half or less: there is no majority");
  return -1;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  majority(a, t);
}

ALGOVIZ_TOPIC("searching/boyer-moore-majority-vote", run);
