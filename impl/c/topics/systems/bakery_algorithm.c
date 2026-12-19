// Lamport's bakery algorithm: mutual exclusion for n threads from plain reads and writes. A thread
// takes a number one larger than any it can see, then waits until every thread with a smaller
// (number, thread) pair is done. The `choosing` flag makes a thread wait for anyone still picking
// a number. A seeded scheduler interleaves the threads one atomic step at a time.
#include "algoviz/topic.h"

enum { CHOOSING = 0, NUMBER = 1 };  // columns of the shared table
// Where each thread is in its loop.
typedef enum { OUTSIDE, READING, TAKING, CHOSEN, WAIT_CHOOSING, WAIT_NUMBER, INSIDE, DONE } At;
enum { MAX_STEPS = 400 };  // the scheduler stops here even if some thread has not finished

// The next thread from j on that is not thread i itself.
static int after(int i, int j) { return j == i ? j + 1 : j; }

// Does thread j, holding `other`, go before thread i, holding `mine`? Lower numbers go
// first, and equal numbers are ordered by thread.
static bool goes_first(int other, int j, int mine, int i) {
  return other != 0 && (other < mine || (other == mine && j < i));
}

static void mark_row(AvGrid *shared, int i, const char *state) {
  av_grid_mark(shared, i, CHOOSING, state);
  av_grid_mark(shared, i, NUMBER, state);
}

// Run n threads that each enter the critical section `rounds` times. Return the most threads
// that were ever inside it at once.
static int simulate(int n, int rounds, uint64_t seed, bool use_choosing, AvTracer *t) {
  const char **names = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) names[i] = av_format("T%d", i);
  const char *columns[] = {"choosing", "number"};
  AvGrid *shared = av_table(t, "shared", names, n, columns, 2);
  const char *series[] = {"threads inside"};
  AvPlot *chart = av_plot(t, "critical section", series, 1, "step", "threads");
  for (int i = 0; i < n; i++) {
    av_grid_set(shared, i, CHOOSING, 0);
    av_grid_set(shared, i, NUMBER, 0);
  }
  AvPrng prng = av_prng(seed);
  At *at = AV_NEW(At, n);  // zeroed: OUTSIDE
  int *j = AV_NEW(int, n);        // the thread each one is reading or waiting for
  int *largest = AV_NEW(int, n);  // the largest number each has seen while choosing
  int *entered = AV_NEW(int, n);
  int inside = 0;
  int most = 0;
  int running = -1;
  av_plot_add(chart, "threads inside", 0, 0);
  for (int step = 1; step <= MAX_STEPS; step++) {
    AvInts ready = {0};
    for (int k = 0; k < n; k++) {
      if (at[k] != DONE) av_push(&ready, k);
    }
    if (ready.len == 0) break;
    const int i = ready.items[av_prng_next_int(&prng, ready.len)];
    const int me = i;
    if (i != running) {
      running = i;
      av_set(t, "running", av_str(names[me]));
    }

    if (at[me] == OUTSIDE) {  // the doorway: announce, then look at every number
      mark_row(shared, i, "active");
      if (use_choosing) av_grid_set(shared, i, CHOOSING, 1);
      largest[me] = 0;
      j[me] = after(i, 0);
      at[me] = READING;
    } else if (at[me] == READING) {
      const int seen = av_grid_get(shared, j[me], NUMBER);
      if (largest[me] < seen) largest[me] = seen;
      j[me] = after(i, j[me] + 1);
      if (j[me] == n) at[me] = TAKING;
    } else if (at[me] == TAKING) {
      const int number = largest[me] + 1;
      av_grid_set(shared, i, NUMBER, number);
      for (int k = 0; k < n; k++) {
        if (k != i && av_grid_value(shared, k, NUMBER) == number) {
          av_notef(t, "%s takes number %d, the same as %s: a tie goes to the lower thread", names[me], number, names[k]);
        }
      }
      at[me] = CHOSEN;
    } else if (at[me] == CHOSEN) {  // leave the doorway and start waiting for the others in turn
      if (use_choosing) av_grid_set(shared, i, CHOOSING, 0);
      mark_row(shared, i, "frontier");
      j[me] = after(i, 0);
      at[me] = use_choosing ? WAIT_CHOOSING : WAIT_NUMBER;
    } else if (at[me] == WAIT_CHOOSING) {
      const int choosing = av_grid_get(shared, j[me], CHOOSING);
      if (choosing == 0) at[me] = WAIT_NUMBER;  // otherwise spin: j is still choosing
    } else if (at[me] == WAIT_NUMBER) {
      const int other = av_grid_get(shared, j[me], NUMBER);
      if (!goes_first(other, j[me], av_grid_value(shared, i, NUMBER), i)) {  // otherwise spin: j goes first
        j[me] = after(i, j[me] + 1);
        at[me] = use_choosing ? WAIT_CHOOSING : WAIT_NUMBER;
        if (j[me] == n) {  // nobody goes first: enter
          at[me] = INSIDE;
          mark_row(shared, i, "path");
          av_plot_add(chart, "threads inside", step, inside);
          inside++;
          av_plot_add(chart, "threads inside", step, inside);
          if (most < inside) most = inside;
          if (inside > 1) {
            av_notef(t, "%d threads are in the critical section at once: mutual exclusion is broken", inside);
          }
        }
      }
    } else if (at[me] == INSIDE) {  // leave the critical section
      av_grid_set(shared, i, NUMBER, 0);
      av_plot_add(chart, "threads inside", step, inside);
      inside--;
      av_plot_add(chart, "threads inside", step, inside);
      entered[me]++;
      if (entered[me] == rounds) {
        at[me] = DONE;
        mark_row(shared, i, "done");
      } else {
        at[me] = OUTSIDE;
        mark_row(shared, i, "idle");
      }
    }
  }
  av_set(t, "most inside at once", av_int(most));
  return most;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Choosing");
  av_legend(t, "frontier", "Waiting");
  av_legend(t, "path", "In critical section");
  av_legend(t, "done", "Finished");
  simulate((int)av_get_int(input, "threads"), (int)av_get_int(input, "rounds"), (uint64_t)av_get_int(input, "seed"),
           av_get_bool(input, "choosing"), t);
}

ALGOVIZ_TOPIC("systems/bakery-algorithm", run);
