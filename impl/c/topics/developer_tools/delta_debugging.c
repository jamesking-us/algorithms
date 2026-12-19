// Delta debugging (the ddmin algorithm): a long input makes a program fail, and most of it has nothing
// to do with the failure. Cut the input into chunks and test each chunk alone, then the input without each
// chunk; keep any smaller input that still fails and start again from it. When nothing can be dropped, cut
// finer, until no single element can be removed. The program is a stand-in: it fails when its input holds
// certain elements in a certain order.
#include "algoviz/topic.h"

// Stand-in for running the program: it fails when the elements of `trigger` all occur in the input, in
// that order, with anything in between.
static bool fails(const AvStrs *candidate, const char *const *trigger, int ntrigger) {
  int matched = 0;
  for (int k = 0; k < candidate->len; k++) {
    if (matched < ntrigger && strcmp(candidate->items[k], trigger[matched]) == 0) {
      matched++;
    }
  }
  return matched == ntrigger;
}

typedef AV_VEC(AvInts) IntsList;

typedef struct {
  const char *const *elements;
  const char *const *trigger;
  int ntrigger;
  AvTracer *t;
  AvGrid *table;
  int verdict;  // the column that says whether the program failed
  int tests;
  IntsList passed;  // the inputs already seen to pass, which need no second run
  int smallest;     // the row of the smallest failing input so far
} Reducer;

static void new_reducer(Reducer *r, const char *const *elements, int n, const char *const *trigger, int ntrigger,
                        AvTracer *t) {
  *r = (Reducer){0};
  r->elements = elements;
  r->trigger = trigger;
  r->ntrigger = ntrigger;
  r->t = t;
  const char **labels = AV_NEW(const char *, n + 1);
  for (int i = 0; i < n; i++) {
    labels[i] = av_format("%d", i + 1);
  }
  labels[n] = "fails?";
  static const char *const no_rows[] = {""};
  r->table = av_table(t, "tests", no_rows, 0, labels, n + 1);
  r->verdict = n;
  r->smallest = -1;
}

// Mark the smallest failing input: the latest test that failed.
static void mark_smallest(Reducer *r, const AvInts *kept) {
  for (int k = 0; k < kept->len; k++) {
    av_grid_mark(r->table, r->smallest, kept->items[k], "done");
  }
  av_grid_mark(r->table, r->smallest, r->verdict, "done");
}

static bool same_ints(const AvInts *a, const AvInts *b) {
  return a->len == b->len && (a->len == 0 || memcmp(a->items, b->items, sizeof(int) * (size_t)a->len) == 0);
}

// Run the program on the elements numbered in `kept`, a part of the `current` input, and add the
// test to the table. Return true if the program still fails. An input that has passed before is not
// run again.
static bool test(Reducer *r, const char *label, const AvInts *kept, const AvInts *current) {
  for (int k = 0; k < r->passed.len; k++) {
    if (same_ints(&r->passed.items[k], kept)) {
      return false;
    }
  }
  const int row = av_grid_add_row(r->table, label);
  int at = 0;
  AvStrs candidate = {0};
  for (int k = 0; k < current->len; k++) {
    const int i = current->items[k];
    if (at < kept->len && kept->items[at] == i) {
      av_grid_set_text(r->table, row, i, r->elements[i]);
      av_push(&candidate, r->elements[i]);
      at++;
    } else {
      av_grid_mark(r->table, row, i, "rejected");
    }
  }
  const bool failed = fails(&candidate, r->trigger, r->ntrigger);
  r->tests++;
  av_set(r->t, "tests run", av_int(r->tests));
  av_grid_set_text(r->table, row, r->verdict, failed ? "yes" : "no");
  av_grid_mark(r->table, row, r->verdict, failed ? "target" : "visited");
  if (failed) {
    r->smallest = row;
    av_set(r->t, "smallest failing", av_int(kept->len));
  } else {
    av_push(&r->passed, av_ints_copy(kept));
  }
  return failed;
}

// Reduce the input to elements that are all needed. Return their numbers; removing any one of them
// makes the failure go away.
static AvInts ddmin(Reducer *r) {
  AvInts current = {0};
  for (int i = 0; i < r->verdict; i++) {
    av_push(&current, i);
  }
  int pieces = 2;  // how many chunks the input is cut into
  while (current.len >= 2) {
    const int size = current.len;
    AvInts *chunks = AV_NEW(AvInts, pieces);
    for (int k = 0; k < pieces; k++) {
      for (int j = k * size / pieces; j < (k + 1) * size / pieces; j++) {
        av_push(&chunks[k], current.items[j]);
      }
    }
    bool reduced = false;
    for (int k = 0; k < pieces; k++) {  // does one chunk fail alone?
      const AvInts *chunk = &chunks[k];
      if (test(r, av_format("only %d of %d", k + 1, pieces), chunk, &current)) {
        current = *chunk;
        pieces = 2;
        reduced = true;
        break;
      }
    }
    if (!reduced && pieces > 2) {  // does the input fail without one chunk? (With two chunks that is the other chunk.)
      for (int k = 0; k < pieces; k++) {
        const AvInts *chunk = &chunks[k];
        AvInts rest = {0};
        for (int j = 0; j < current.len; j++) {
          if (!av_ints_contains(chunk, current.items[j])) {
            av_push(&rest, current.items[j]);
          }
        }
        if (test(r, av_format("drop %d of %d", k + 1, pieces), &rest, &current)) {
          current = rest;
          pieces--;
          reduced = true;
          break;
        }
      }
    }
    if (!reduced) {
      if (pieces >= current.len) {
        break;  // every chunk is one element, and none can go
      }
      pieces = 2 * pieces < current.len ? 2 * pieces : current.len;
    }
  }
  return current;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Left out of this test");
  av_legend(t, "target", "Still fails: keep this input");
  av_legend(t, "visited", "Passes: put it back");
  av_legend(t, "done", "Smallest failing input");
  const AvJson *element_list = av_get(input, "elements");
  const int n = av_len(element_list);
  const char **elements = av_as_strs(element_list);
  const AvJson *trigger = av_get(input, "trigger");
  Reducer reducer;
  new_reducer(&reducer, elements, n, av_as_strs(trigger), av_len(trigger), t);
  AvInts everything = {0};
  for (int i = 0; i < n; i++) {
    av_push(&everything, i);
  }
  if (!test(&reducer, "input", &everything, &everything)) {
    av_note(t, "The program passes on this input: there is no failure to reduce");
    return;
  }
  const AvInts smallest = ddmin(&reducer);
  mark_smallest(&reducer, &smallest);
  av_notef(t, "Reduced from %d elements to %d: the program passes if any one more is removed. That took %d tests", n,
           smallest.len, reducer.tests);
}

ALGOVIZ_TOPIC("developer-tools/delta-debugging", run);
