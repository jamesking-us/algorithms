// Work stealing: every worker has its own double-ended queue of tasks. A worker takes tasks from the
// front of its own queue, and puts the subtasks a task spawns there too. A worker with nothing to do picks
// another worker at random and steals the task at the back of that worker's queue. The same workload is
// then run with no stealing and with one queue shared by all, to compare the finish times. The tasks are
// stand-ins: each takes its given number of time units and may spawn further tasks when it ends.
#include "algoviz/topic.h"

// A double-ended queue of tasks: items[head] is the back, items[len - 1] the front.
typedef struct {
  AvInts items;
  int head;
} Tasks;

static bool tasks_empty(const Tasks *tasks) { return tasks->items.len == tasks->head; }
static int tasks_size(const Tasks *tasks) { return tasks->items.len - tasks->head; }

static void tasks_push(Tasks *tasks, int task) {
  if (tasks_empty(tasks)) tasks->items.len = tasks->head = 0;
  av_push(&tasks->items, task);
}

static int tasks_pop_back(Tasks *tasks) { return tasks->items.items[--tasks->items.len]; }
static int tasks_pop_front(Tasks *tasks) { return tasks->items.items[tasks->head++]; }

// A worker's queue as a row of the table. Slot 0 is the back, where thieves take; the owner pushes and
// takes at the other end. Slots count from the right-hand side of the row, so the front of the queue is
// its left-most task.
typedef struct {
  AvGrid *table;
  int row;
  Tasks tasks;  // back first
  int back;     // the slot of the task at the back
  int widest;   // the most slots ever in use
} Deque;

static int column(const Deque *deque, int slot) { return av_grid_cols(deque->table) - 1 - slot; }

static void push_front(Deque *deque, int task) {
  if (tasks_empty(&deque->tasks)) deque->back = 0;  // an empty queue starts again at the edge
  const int slot = deque->back + tasks_size(&deque->tasks);
  tasks_push(&deque->tasks, task);
  if (deque->widest < slot + 1) deque->widest = slot + 1;
  av_grid_set(deque->table, deque->row, column(deque, slot), task + 1);
}

static int take_front(Deque *deque) {
  const int task = tasks_pop_back(&deque->tasks);
  av_grid_clear(deque->table, deque->row, column(deque, deque->back + tasks_size(&deque->tasks)));
  return task;
}

static int steal_back(Deque *deque) {
  av_grid_get(deque->table, deque->row, column(deque, deque->back));  // the thief looks at the far end of the queue
  av_grid_clear(deque->table, deque->row, column(deque, deque->back));
  deque->back++;
  return tasks_pop_front(&deque->tasks);
}

typedef struct {
  AvInts durations;
  AvInts *spawns;  // the tasks each task spawns when it ends
  AvInts *start;   // each worker's tasks, front first
  int workers;
  uint64_t seed;
} Workload;

typedef struct {
  int time;
  int steals;
  int widest;  // the most slots any queue needed
} Finished;

// Run every task. `mode` is "steal", "none" (a worker with an empty queue stays idle) or "shared" (one
// queue for all, served in order). Time moves in units: in each, the idle workers look for work in turn,
// then every busy worker works one unit.
static Finished simulate(AvGrid *queues, AvGrid *timeline, AvTracer *t, const Workload *work, const char *mode,
                         AvPrng *prng) {
  const int workers = work->workers;
  const bool is_shared = strcmp(mode, "shared") == 0;
  Deque *deques = AV_NEW(Deque, workers);
  for (int w = 0; w < workers; w++) deques[w] = (Deque){queues, w, {{0}, 0}, 0, 0};
  Tasks shared = {{0}, 0};
  int left = 0;  // tasks not finished yet
  for (int w = 0; w < workers; w++) {
    const AvInts *tasks = &work->start[w];
    if (is_shared) {
      for (int k = 0; k < tasks->len; k++) tasks_push(&shared, tasks->items[k]);
    } else {
      for (int k = tasks->len - 1; k >= 0; k--) push_front(&deques[w], tasks->items[k]);  // the first of the list ends up at the front
    }
    left += tasks->len;
  }
  int *running = AV_NEW(int, workers);
  for (int w = 0; w < workers; w++) running[w] = -1;
  int *remaining = AV_NEW(int, workers);
  bool *stolen = AV_NEW(bool, workers);
  int steals = 0;
  int misses = 0;  // attempts to steal from a worker whose queue was empty
  int now = 0;
  while (left > 0) {
    av_set(t, "time", av_int(now));
    for (int w = 0; w < workers; w++) {
      if (running[w] >= 0) continue;
      int task = -1;
      stolen[w] = false;
      if (is_shared) {
        if (!tasks_empty(&shared)) task = tasks_pop_front(&shared);
      } else if (!tasks_empty(&deques[w].tasks)) {
        task = take_front(&deques[w]);
      } else if (strcmp(mode, "steal") == 0 && workers > 1) {
        int victim = av_prng_next_int(prng, workers - 1);  // any worker but itself
        if (victim >= w) victim++;
        Deque *other = &deques[victim];
        if (!tasks_empty(&other->tasks)) {
          task = steal_back(other);
          stolen[w] = true;
          steals++;
          av_set(t, "steals", av_int(steals));
        } else {
          misses++;
          av_set(t, "failed steal attempts", av_int(misses));
        }
      }
      if (task >= 0) {
        running[w] = task;
        remaining[w] = work->durations.items[task];
      }
    }
    for (int w = 0; w < workers; w++) {
      const int task = running[w];
      if (task < 0) continue;
      av_grid_set(timeline, w, now, task + 1);
      av_grid_mark(timeline, w, now, stolen[w] ? "frontier" : "done");
      remaining[w]--;
      if (remaining[w] > 0) continue;
      running[w] = -1;
      left--;
      const AvInts *children = &work->spawns[task];
      for (int c = 0; c < children->len; c++) {
        left++;  // subtasks go to the front of the queue of the worker that made them
        if (is_shared) {
          tasks_push(&shared, children->items[c]);
        } else {
          push_front(&deques[w], children->items[c]);
        }
      }
    }
    now++;
  }
  int widest = 0;
  for (int w = 0; w < workers; w++) {
    if (widest < deques[w].widest) widest = deques[w].widest;
  }
  return (Finished){now, steals, widest};
}

// `count` copies of the empty string, as table labels.
static const char **blanks(int count) {
  const char **labels = AV_NEW(const char *, count > 0 ? count : 1);
  for (int k = 0; k < count; k++) labels[k] = "";
  return labels;
}

// The same simulation with nothing drawn, in tables large enough for any run: a queue never holds more
// than every task, and some worker is busy in every time unit.
static Finished dry_run(const Workload *work, const char *mode) {
  AvTracer *quiet = av_tracer_none();
  int total = 0;
  for (int k = 0; k < work->durations.len; k++) total += work->durations.items[k];
  AvGrid *queues = av_table(quiet, "queues", blanks(work->workers), work->workers, blanks(work->durations.len),
                            work->durations.len);
  AvGrid *timeline = av_table(quiet, "timeline", blanks(work->workers), work->workers, blanks(total), total);
  AvPrng prng = av_prng(work->seed);
  return simulate(queues, timeline, quiet, work, mode, &prng);
}

static const char **numbered(const char *name, int count) {
  const char **labels = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) labels[k] = av_format("%s%d", name, k + 1);
  return labels;
}

static AvInts ints_of(const AvJson *list) {
  AvInts out = {0};
  for (int k = 0; k < av_len(list); k++) av_push(&out, (int)av_at_int(list, k));
  return out;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Own task");
  av_legend(t, "frontier", "Stolen task");
  av_legend(t, "path", "This run");
  const AvJson *spawns = av_get(input, "spawns");
  const AvJson *start = av_get(input, "queues");
  Workload work = {ints_of(av_get(input, "durations")), AV_NEW(AvInts, av_len(spawns)), AV_NEW(AvInts, av_len(start)),
                   av_len(start), (uint64_t)av_get_int(input, "seed")};
  for (int k = 0; k < av_len(spawns); k++) work.spawns[k] = ints_of(av_at(spawns, k));
  for (int w = 0; w < work.workers; w++) work.start[w] = ints_of(av_at(start, w));
  const int workers = work.workers;
  const Finished sized = dry_run(&work, "steal");  // how large the two tables must be
  AvGrid *queues = av_table(t, "queues", numbered("queue ", workers), workers, blanks(sized.widest), sized.widest);
  const char **units = AV_NEW(const char *, sized.time);
  for (int s = 0; s < sized.time; s++) units[s] = av_format("%d", s);
  AvGrid *timeline = av_table(t, "timeline", numbered("worker ", workers), workers, units, sized.time);
  av_set(t, "steals", av_int(0));
  av_set(t, "failed steal attempts", av_int(0));
  AvPrng prng = av_prng(work.seed);
  const Finished stealing = simulate(queues, timeline, t, &work, "steal", &prng);
  static const char *const ways[] = {"work stealing", "no stealing", "one shared queue"};
  static const char *const time_column[] = {"time"};
  AvGrid *compare = av_table(t, "finish time", ways, 3, time_column, 1);
  av_grid_set(compare, 0, 0, stealing.time);
  av_grid_mark(compare, 0, 0, "path");
  const int alone = dry_run(&work, "none").time;
  av_grid_set(compare, 1, 0, alone);
  const int together = dry_run(&work, "shared").time;
  av_grid_set(compare, 2, 0, together);
  av_notef(t,
           "With %d %s the work is done at time %d. Without stealing it takes %d; one shared queue takes %d, but every "
           "take from it is a point where the workers contend",
           stealing.steals, stealing.steals == 1 ? "steal" : "steals", stealing.time, alone, together);
}

ALGOVIZ_TOPIC("agents/work-stealing", run);
