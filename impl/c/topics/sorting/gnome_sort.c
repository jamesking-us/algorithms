// Gnome sort: one position that steps forward past values in order and steps back after each swap.
#include "algoviz/topic.h"

static void gnome_sort(AvArray *a) {
  int n = av_array_size(a);
  int pos = 0;       // a[0..pos-1] is always sorted
  int furthest = 0;  // the furthest the gnome has been: a[furthest] is the value joining the sorted part
  while (pos < n) {
    av_array_pointer(a, "gnome", pos);
    if (pos > furthest) {
      furthest = pos;
      av_array_range(a, "prefix", 0, furthest);
    }
    if (pos == 0 || !av_array_less(a, pos, pos - 1)) {
      pos++;  // in order with its left neighbour: step forward
    } else {
      av_array_swap(a, pos - 1, pos);
      pos--;  // out of order: swap, and step back to look at the value again
    }
  }
  av_array_pointer(a, "gnome", -1);
  av_array_range(a, "prefix", 0, -1);
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  gnome_sort(a);
}

ALGOVIZ_TOPIC("sorting/gnome-sort", run);
