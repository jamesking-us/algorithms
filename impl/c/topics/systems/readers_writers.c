// A readers-writers lock: any number of readers may hold it together, but a writer holds it
// alone. With reader preference a reader is let in whenever no writer is writing, so a stream of
// overlapping readers can keep a writer out for ever. With writer preference no new reader is let in
// while a writer is waiting, so a stream of writers can starve the readers instead. The threads
// follow a script: each arrives at a given tick and holds the lock for a given number of ticks.
#include "algoviz/topic.h"

typedef enum { READING, WRITING, READERS_WAITING, WRITERS_WAITING } Row;  // rows of the lock table
typedef enum { ARRIVING, WAITING, HOLDING, FINISHED } State;

typedef struct {
  const char *policy;
  AvTracer *t;
  AvGrid *lock;
  AvGrid *timeline;
  int ticks;
  int n;
  const char **names;
  bool *writes;
  int *arrive;
  int *hold;
  State *state;
  int *until;
  AvInts readers;  // waiting readers, first come first
  AvInts writers;  // waiting writers, first come first
  int counts[4];   // what the lock table shows
} Lock;

static Lock *new_lock(const char *policy, const AvJson *threads, int ticks, AvTracer *t) {
  Lock *lock = AV_NEW(Lock, 1);
  lock->policy = policy;
  lock->t = t;
  const char *rows[] = {"reading", "writing", "readers waiting", "writers waiting"};
  const char *columns[] = {"count"};
  lock->lock = av_table(t, "lock", rows, 4, columns, 1);
  lock->ticks = ticks;
  const int n = av_len(threads);
  lock->n = n;
  lock->names = AV_NEW(const char *, n > 0 ? n : 1);
  lock->writes = AV_NEW(bool, n);
  lock->arrive = AV_NEW(int, n);
  lock->hold = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    const AvJson *thread = av_at(threads, i);
    lock->names[i] = av_at_str(thread, 0);
    lock->writes[i] = strcmp(av_at_str(thread, 1), "write") == 0;
    lock->arrive[i] = (int)av_at_int(thread, 2);
    lock->hold[i] = (int)av_at_int(thread, 3);
  }
  const char **tick_labels = AV_NEW(const char *, ticks > 0 ? ticks : 1);
  for (int tick = 0; tick < ticks; tick++) tick_labels[tick] = av_format("%d", tick);
  lock->timeline = av_table(t, "timeline", lock->names, n, tick_labels, ticks);
  lock->state = AV_NEW(State, n);  // zeroed: ARRIVING
  lock->until = AV_NEW(int, n);    // the tick at which a holder lets go
  for (int row = 0; row < 4; row++) av_grid_set(lock->lock, row, 0, 0);
  return lock;
}

// Show a new value in the lock table if it changed.
static void count(Lock *lock, Row row, int value) {
  if (lock->counts[row] != value) {
    lock->counts[row] = value;
    av_grid_set(lock->lock, row, 0, value);
  }
}

static void grant(Lock *lock, int i, int now) {
  lock->state[i] = HOLDING;
  lock->until[i] = now + lock->hold[i];
  if (lock->writes[i]) {
    count(lock, WRITING, 1);
  } else {
    count(lock, READING, lock->counts[READING] + 1);
  }
}

static int pop_front(AvInts *queue) {
  const int first = queue->items[0];
  av_remove(queue, 0);
  return first;
}

// Let in whoever the policy allows.
static void admit(Lock *lock, int now) {
  if (strcmp(lock->policy, "writers") == 0 && lock->writers.len > 0) {
    // A waiting writer goes next, and no new reader may pass it.
    if (av_grid_get(lock->lock, WRITING, 0) == 0 && av_grid_get(lock->lock, READING, 0) == 0) {
      grant(lock, pop_front(&lock->writers), now);
    }
    return;
  }
  if (lock->readers.len > 0 && av_grid_get(lock->lock, WRITING, 0) == 0) {
    while (lock->readers.len > 0) grant(lock, pop_front(&lock->readers), now);  // readers share: all of them go in together
  }
  if (lock->writers.len > 0 && av_grid_get(lock->lock, WRITING, 0) == 0 && av_grid_get(lock->lock, READING, 0) == 0) {
    grant(lock, pop_front(&lock->writers), now);
  }
}

// Run the script. Return, for each thread, the tick it got the lock, or -1 if it never did.
static int *simulate(Lock *lock) {
  const int n = lock->n;
  int *got = AV_NEW(int, n);
  for (int i = 0; i < n; i++) got[i] = -1;
  for (int now = 0; now < lock->ticks; now++) {
    bool all_finished = true;
    for (int i = 0; i < n; i++) all_finished = all_finished && lock->state[i] == FINISHED;
    if (all_finished) break;
    av_set(lock->t, "tick", av_int(now));
    for (int i = 0; i < n; i++) {  // holders whose time is up let go
      if (lock->state[i] == HOLDING && lock->until[i] == now) {
        lock->state[i] = FINISHED;
        if (lock->writes[i]) {
          count(lock, WRITING, 0);
        } else {
          count(lock, READING, lock->counts[READING] - 1);
        }
      }
    }
    for (int i = 0; i < n; i++) {  // new arrivals queue up
      if (lock->state[i] == ARRIVING && lock->arrive[i] == now) {
        lock->state[i] = WAITING;
        av_push(lock->writes[i] ? &lock->writers : &lock->readers, i);
      }
    }
    count(lock, READERS_WAITING, lock->readers.len);
    count(lock, WRITERS_WAITING, lock->writers.len);
    admit(lock, now);
    count(lock, READERS_WAITING, lock->readers.len);
    count(lock, WRITERS_WAITING, lock->writers.len);
    for (int i = 0; i < n; i++) {  // this tick's column of the timeline
      if (lock->state[i] == HOLDING) {
        if (got[i] < 0) got[i] = now;
        av_grid_mark(lock->timeline, i, now, lock->writes[i] ? "target" : "done");
      } else if (lock->state[i] == WAITING) {
        av_grid_mark(lock->timeline, i, now, "frontier");
      }
    }
  }
  for (int i = 0; i < n; i++) {
    if (got[i] < 0 && lock->state[i] == WAITING) {
      av_notef(lock->t, "%s has waited since tick %d and never got the lock: it is starved", lock->names[i],
               lock->arrive[i]);
    }
  }
  return got;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Reading");
  av_legend(t, "target", "Writing");
  av_legend(t, "frontier", "Waiting");
  Lock *lock = new_lock(av_get_str(input, "policy"), av_get(input, "threads"), (int)av_get_int(input, "ticks"), t);
  simulate(lock);
}

ALGOVIZ_TOPIC("systems/readers-writers", run);
