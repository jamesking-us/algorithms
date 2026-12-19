// Contract-net task allocation: a manager announces each task to every worker agent, the workers that
// can do it bid the time at which they would finish it, and the manager awards the task to the earliest
// bid. A worker that already holds as many tasks as it will take declines. The schedule is then compared
// with two allocations that use no bids: dealing the tasks round robin, and dealing them round robin
// while idle workers steal queued tasks from busy ones.
//
// No language model runs here: each worker's estimate is a scripted cost per unit of work, which may
// differ from what the work really costs it.
#include "algoviz/topic.h"

enum { MANAGER = 0 };  // node 0 of the graph; worker w is node w + 1

typedef struct {
  const char *name;
  const int *cost;    // ticks per unit of each kind of task; 0 means it lacks the skill
  const int *claims;  // what it believes those costs are, and bids with
} Worker;

static bool can(const Worker *worker, int kind) { return worker->cost[kind] > 0; }

typedef struct {
  int kind;
  int size;
} Task;

// When a worker believes it will finish its queue.
static int promised_finish(const Worker *worker, const Task *tasks, const AvInts *queue) {
  int total = 0;
  for (int k = 0; k < queue->len; k++) {
    const Task *task = &tasks[queue->items[k]];
    total += task->size * worker->claims[task->kind];
  }
  return total;
}

// Deal the tasks in turn to the next worker that has the skill. Return each worker's queue.
static AvInts *round_robin(const Worker *workers, int n, const Task *tasks, int ntasks) {
  AvInts *queues = AV_NEW(AvInts, n);
  int turn = 0;
  for (int i = 0; i < ntasks; i++) {
    while (!can(&workers[turn % n], tasks[i].kind)) {
      turn++;
    }
    av_push(&queues[turn % n], i);
    turn++;
  }
  return queues;
}

// When each worker finishes its queue, at its real costs.
static int *finish_times(const Worker *workers, int n, const Task *tasks, const AvInts *queues) {
  int *out = AV_NEW(int, n);
  for (int w = 0; w < n; w++) {
    int total = 0;
    for (int k = 0; k < queues[w].len; k++) {
      const Task *task = &tasks[queues[w].items[k]];
      total += task->size * workers[w].cost[task->kind];
    }
    out[w] = total;
  }
  return out;
}

static int max_of(const int *values, int n) {
  int best = values[0];
  for (int k = 1; k < n; k++) {
    if (values[k] > best) {
      best = values[k];
    }
  }
  return best;
}

// Deal round robin, then let a worker whose queue is empty take the last task from the longest queue it
// has the skill for. Return when the last task finishes.
static int work_stealing(const Worker *workers, int n, const Task *tasks, int ntasks) {
  AvInts *queues = round_robin(workers, n, tasks, ntasks);
  int *free_at = AV_NEW(int, n);
  bool *retired = AV_NEW(bool, n);
  for (;;) {
    bool any = false;
    for (int v = 0; v < n; v++) {
      any = any || !retired[v];
    }
    if (!any) {
      break;
    }
    int w = n;
    for (int v = 0; v < n; v++) {
      if (!retired[v] && (w == n || free_at[v] < free_at[w])) {
        w = v;
      }
    }
    int task;
    if (queues[w].len > 0) {
      task = queues[w].items[0];
      av_remove(&queues[w], 0);
    } else {
      int victim = -1;
      for (int v = 0; v < n; v++) {
        if (queues[v].len > 0 && can(&workers[w], tasks[av_last(&queues[v])].kind) &&
            (victim < 0 || queues[v].len > queues[victim].len)) {
          victim = v;
        }
      }
      if (victim < 0) {
        retired[w] = true;  // nothing left that it can do
        continue;
      }
      task = av_pop(&queues[victim]);
    }
    const Task *t = &tasks[task];
    free_at[w] += t->size * workers[w].cost[t->kind];
  }
  return max_of(free_at, n);
}

// Announce every task in order and award it to the earliest bid. Return each worker's tasks; the number
// of messages sent goes to *messages_out.
static AvInts *contract_net(AvGraph *g, AvGrid *bids, const Worker *workers, int n, const Task *tasks, int ntasks,
                            const char *const *names, int capacity, AvTracer *t, int *messages_out) {
  AvInts *queues = AV_NEW(AvInts, n);
  int *promised = AV_NEW(int, n);  // when each worker believes it will be done with what it has won
  int messages = 0;
  for (int i = 0; i < ntasks; i++) {
    const Task *task = &tasks[i];
    av_set(t, "announced", av_str(names[i]));
    av_graph_mark_node(g, MANAGER, "active");
    messages += n;
    int best = -1;
    int best_bid = 0;
    for (int w = 0; w < n; w++) {
      const Worker *worker = &workers[w];
      if (!can(worker, task->kind)) {
        av_grid_set_text(bids, i, w, "-");
        continue;
      }
      if (queues[w].len >= capacity) {
        av_grid_set_text(bids, i, w, "busy");
        av_graph_label_edge(g, MANAGER, w + 1, "busy");
        messages++;
        continue;
      }
      int bid = promised[w] + task->size * worker->claims[task->kind];
      av_grid_set(bids, i, w, bid);
      av_graph_label_edge(g, MANAGER, w + 1, av_format("bid %d", bid));
      messages++;
      if (best < 0 || bid < best_bid) {
        best = w;
        best_bid = bid;
      }
    }
    if (best < 0) {  // every worker that could do it is full: give it to the one that will be free first
      for (int w = 0; w < n; w++) {
        if (can(&workers[w], task->kind) && (best < 0 || promised[w] < promised[best])) {
          best = w;
        }
      }
      const Worker *chosen = &workers[best];
      best_bid = promised[best] + task->size * chosen->claims[task->kind];
      av_notef(t, "Every worker that can do %s is busy: the manager waits for %s, the first to free up", names[i],
               chosen->name);
      av_grid_set(bids, i, best, best_bid);
    }
    av_grid_mark(bids, i, best, "done");
    av_graph_label_edge(g, MANAGER, best + 1, av_format("award %s", names[i]));
    messages++;
    av_push(&queues[best], i);
    promised[best] = best_bid;
    av_graph_set_value(g, best + 1, best_bid);
    av_set(t, "messages", av_int(messages));
  }
  av_graph_mark_node(g, MANAGER, "done");
  *messages_out = messages;
  return queues;
}

// Run the contract net, then compare it with round robin and work stealing.
static void allocate(AvGraph *g, const Worker *workers, int n, const Task *tasks, int ntasks,
                     const char *const *names, int capacity, AvTracer *t) {
  const char **columns = AV_NEW(const char *, n);
  for (int w = 0; w < n; w++) {
    columns[w] = workers[w].name;
  }
  AvGrid *bids = av_table(t, "bids", names, ntasks, columns, n);
  int messages = 0;
  AvInts *queues = contract_net(g, bids, workers, n, tasks, ntasks, names, capacity, t, &messages);
  int *actual = finish_times(workers, n, tasks, queues);
  for (int w = 0; w < n; w++) {
    int node = w + 1;
    av_graph_set_value(g, node, actual[w]);
    int promised = promised_finish(&workers[w], tasks, &queues[w]);
    if (actual[w] > promised) {
      av_graph_mark_node(g, node, "rejected");
      av_notef(t, "%s promised to finish at %d but takes until %d: its estimates were too low", workers[w].name,
               promised, actual[w]);
    }
  }
  int *dealt = finish_times(workers, n, tasks, round_robin(workers, n, tasks, ntasks));
  int makespans[3] = {max_of(actual, n), max_of(dealt, n), work_stealing(workers, n, tasks, ntasks)};
  const char *labels[] = {"contract net", "round robin", "work stealing"};
  AvArray *chart = av_labelled_array(t, "last task done", makespans, 3, labels);
  int best = makespans[0];
  for (int k = 1; k < 3; k++) {
    if (makespans[k] < best) {
      best = makespans[k];
    }
  }
  for (int k = 0; k < 3; k++) {
    if (makespans[k] == best) {
      av_array_mark(chart, k, "done");
    }
  }
  av_notef(t,
           "Last task done at tick %d with the contract net, %d round robin, %d with work stealing. The contract net "
           "sent %d messages; dealing sends %d",
           makespans[0], makespans[1], makespans[2], messages, ntasks);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Announcing");
  av_legend(t, "done", "Awarded");
  av_legend(t, "rejected", "Late");
  const AvJson *kinds = av_get(input, "kinds");
  const AvJson *worker_specs = av_get(input, "workers");
  const int n = av_len(worker_specs);
  Worker *workers = AV_NEW(Worker, n);
  for (int w = 0; w < n; w++) {
    const AvJson *spec = av_at(worker_specs, w);
    const int *cost = av_as_ints(av_get(spec, "cost"));
    const int *claims = av_has(spec, "claims") ? av_as_ints(av_get(spec, "claims")) : cost;
    workers[w] = (Worker){av_get_str(spec, "name"), cost, claims};
  }
  const AvJson *task_specs = av_get(input, "tasks");
  const int ntasks = av_len(task_specs);
  Task *tasks = AV_NEW(Task, ntasks);
  const char **names = AV_NEW(const char *, ntasks);
  for (int i = 0; i < ntasks; i++) {
    const AvJson *task = av_at(task_specs, i);
    const char *kind = av_get_str(task, "kind");
    int size = (int)av_get_int(task, "size");
    int index = 0;
    while (index < av_len(kinds) && strcmp(av_at_str(kinds, index), kind) != 0) {
      index++;
    }
    tasks[i] = (Task){index, size};
    names[i] = av_format("%s %s %d", av_get_str(task, "name"), kind, size);
  }
  AvGraph *g = av_graph(t, "agents", av_get(input, "graph"), NULL);
  allocate(g, workers, n, tasks, ntasks, names, (int)av_get_int(input, "capacity"), t);
}

ALGOVIZ_TOPIC("agents/contract-net", run);
