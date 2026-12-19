// Hierarchical task network planning in a small travel domain. The planner is given a task, not a
// goal: travel(home, office). A compound task is decomposed by the first of its methods whose
// precondition holds into subtasks, and those in turn, until only primitive actions remain; each action
// is applied to the state when its preconditions hold. If a later task cannot be done, the planner
// backtracks to the latest choice and tries that task's next method. For contrast, a breadth-first
// search over the same primitive actions, with no methods to guide it, looks for any sequence that
// reaches the destination.
#include "algoviz/topic.h"

enum { AT = 0, CASH = 1, TICKET = 2 };  // the columns of the state table
static const char *const METHODS[3] = {"by taxi", "on foot", "by train"};  // tried in this order

// A task: travel, walk, taxi or train between two places, or buy a ticket at a station (b unused).
typedef struct {
  const char *kind;
  int a;
  int b;
} Task;

typedef AV_VEC(Task) Tasks;

static bool is_kind(const Task *task, const char *kind) { return strcmp(task->kind, kind) == 0; }

// Where the traveller is, their cash, and whether they hold a ticket.
typedef struct {
  int at;
  int cash;
  bool ticket;
} State;

typedef struct {
  const char *const *places;
  int place_count;
  AvInts stations;
  const AvJson *distance;
  int walk_limit;
  int taxi_base;
  int ticket_price;
} Domain;

static int index_of(const Domain *domain, const char *place) {
  for (int k = 0; k < domain->place_count; k++) {
    if (strcmp(domain->places[k], place) == 0) return k;
  }
  return -1;
}

static int dist(const Domain *domain, int a, int b) { return (int)av_at_int(av_at(domain->distance, a), b); }

static int fare(const Domain *domain, int a, int b) { return domain->taxi_base + dist(domain, a, b); }

static int nearest_station(const Domain *domain, int place) {
  int best = domain->stations.items[0];
  for (int k = 0; k < domain->stations.len; k++) {
    const int s = domain->stations.items[k];
    if (dist(domain, place, s) < dist(domain, place, best)) best = s;
  }
  return best;
}

static bool is_station(const Domain *domain, int place) { return av_ints_contains(&domain->stations, place); }

// The state after a primitive action in *after, or false if a precondition is false.
static bool apply(const Domain *domain, const Task *action, const State *state, State *after) {
  if (is_kind(action, "walk")) {
    if (state->at != action->a || dist(domain, action->a, action->b) > domain->walk_limit) return false;
    *after = (State){action->b, state->cash, state->ticket};
    return true;
  }
  if (is_kind(action, "taxi")) {
    if (state->at != action->a || state->cash < fare(domain, action->a, action->b)) return false;
    *after = (State){action->b, state->cash - fare(domain, action->a, action->b), state->ticket};
    return true;
  }
  if (is_kind(action, "buy")) {
    if (state->at != action->a || state->ticket || state->cash < domain->ticket_price) return false;
    *after = (State){state->at, state->cash - domain->ticket_price, true};
    return true;
  }
  if (state->at != action->a || !state->ticket || !is_station(domain, action->a) || !is_station(domain, action->b)) {
    return false;
  }
  *after = (State){action->b, state->cash, false};
  return true;
}

static const char *name_of(const Domain *domain, const Task *task) {
  if (is_kind(task, "buy")) return av_format("buy(%s)", domain->places[task->a]);
  return av_format("%s(%s,%s)", task->kind, domain->places[task->a], domain->places[task->b]);
}

// The subtasks method m gives travel(x, y) in *subtasks, or false if its precondition is false.
static bool method_of(const Domain *domain, int m, const Task *task, const State *state, Tasks *subtasks) {
  const int x = task->a, y = task->b;
  subtasks->len = 0;
  if (m == 0) {  // by taxi, if the fare can be paid
    if (state->cash < fare(domain, x, y)) return false;
    av_push(subtasks, (Task){"taxi", x, y});
    return true;
  }
  if (m == 1) {  // on foot, if it is close enough
    if (dist(domain, x, y) > domain->walk_limit) return false;
    av_push(subtasks, (Task){"walk", x, y});
    return true;
  }
  const int sx = nearest_station(domain, x), sy = nearest_station(domain, y);  // by train, between different stations
  if (sx == sy) return false;
  if (x != sx) av_push(subtasks, (Task){"travel", x, sx});
  av_push(subtasks, (Task){"buy", sx, -1});
  av_push(subtasks, (Task){"train", sx, sy});
  if (sy != y) av_push(subtasks, (Task){"travel", sy, y});
  return true;
}

// A task in the decomposition tree: its node on screen and the entries built below it.
typedef struct Entry Entry;
typedef AV_VEC(Entry *) Entries;
struct Entry {
  AvNode *node;
  Entries children;
};

typedef struct {
  Task task;
  Entry *entry;
} Item;

typedef AV_VEC(Item) Agenda;

typedef struct {
  const Domain *domain;
  AvTracer *t;
  AvNodes *tree;
  AvGrid *state_table;
  AvSymbolStack *plan;
  bool has_shown;
  State shown;
  int decompositions;
  Entry *root;
} Planner;

static Planner new_planner(const Domain *domain, AvTracer *t) {
  Planner p = {domain, t, NULL, NULL, NULL, false, {0, 0, false}, 0, NULL};
  p.tree = av_nodes(t, "decomposition", "tree");
  const char *rows[] = {"now"};
  const char *cols[] = {"at", "cash", "ticket"};
  p.state_table = av_table(t, "state", rows, 1, cols, 3);
  p.plan = av_symbol_stack(t, "plan");
  return p;
}

static Entry *make_entry(AvNode *node) {
  Entry *entry = AV_NEW(Entry, 1);
  entry->node = node;
  return entry;
}

// Make the state table show `state`, changing only the cells that differ.
static void show(Planner *p, const State *state) {
  if (!p->has_shown || p->shown.at != state->at) {
    av_grid_set_text(p->state_table, 0, AT, p->domain->places[state->at]);
  }
  if (!p->has_shown || p->shown.cash != state->cash) av_grid_set(p->state_table, 0, CASH, state->cash);
  if (!p->has_shown || p->shown.ticket != state->ticket) {
    av_grid_set_text(p->state_table, 0, TICKET, state->ticket ? "yes" : "no");
  }
  p->shown = *state;
  p->has_shown = true;
}

static void count(Planner *p) {
  p->decompositions++;
  av_set(p->t, "tasks expanded", av_int(p->decompositions));
}

// Mark an entry and everything below it as abandoned.
static void reject(Entry *entry) {
  av_node_mark(entry->node, "rejected");
  for (int k = 0; k < entry->children.len; k++) reject(entry->children.items[k]);
}

// Remove what an earlier, abandoned attempt built below a task that is tried again.
static void discard(Planner *p, Entry *entry) {
  for (int k = 0; k < entry->children.len; k++) {
    Entry *child = entry->children.items[k];
    discard(p, child);
    av_nodes_free(p->tree, child->node);
  }
  entry->children.len = 0;
}

static Entry *add(Planner *p, Entry *parent, const char *field, int value, const char *label) {
  Entry *child = make_entry(av_nodes_create_label(p->tree, value, label));
  av_node_set_child(parent->node, field, child->node);
  av_push(&parent->children, child);
  return child;
}

// Plan the tasks on the agenda in order, from `state`. Put the actions in *plan, or return false.
static bool seek(Planner *p, const State *state, const Agenda *agenda, Tasks *plan) {
  const Domain *domain = p->domain;
  AvTracer *t = p->t;
  if (agenda->len == 0) {
    plan->len = 0;
    return true;
  }
  const Task task = agenda->items[0].task;
  Entry *entry = agenda->items[0].entry;
  Agenda rest = {0};
  for (int k = 1; k < agenda->len; k++) av_push(&rest, agenda->items[k]);
  AvNode *node = entry->node;
  show(p, state);
  count(p);
  if (!is_kind(&task, "travel")) {
    av_node_mark(node, "active");
    State after;
    if (!apply(domain, &task, state, &after)) {
      av_node_mark(node, "rejected");
      av_notef(t, "%s cannot be done: a precondition is false", name_of(domain, &task));
      return false;
    }
    av_symbol_stack_push(p->plan, name_of(domain, &task));
    av_node_mark(node, "done");
    if (!seek(p, &after, &rest, plan)) {
      av_symbol_stack_pop(p->plan);
      show(p, state);
      return false;
    }
    av_insert(plan, 0, task);
    return true;
  }
  discard(p, entry);
  av_node_mark(node, "active");
  for (int m = 0; m < 3; m++) {
    Tasks subtasks = {0};
    const bool applies = method_of(domain, m, &task, state, &subtasks);
    Entry *method = add(p, entry, av_format("m%d", m + 1), m + 1, METHODS[m]);
    if (!applies) {
      av_node_mark(method->node, "rejected");
      continue;
    }
    av_node_mark(method->node, "frontier");
    Agenda children = {0};
    for (int k = 0; k < subtasks.len; k++) {
      const Task subtask = subtasks.items[k];
      Entry *child = add(p, method, av_format("s%d", k + 1), k + 1, name_of(domain, &subtask));
      av_push(&children, (Item){subtask, child});
    }
    for (int k = 0; k < rest.len; k++) av_push(&children, rest.items[k]);
    if (seek(p, state, &children, plan)) {
      av_node_mark(method->node, "done");
      av_node_mark(node, "done");
      return true;
    }
    reject(method);
    show(p, state);
    av_notef(t, "%s %s leads to a dead end: back up and try the next method", name_of(domain, &task), METHODS[m]);
  }
  av_node_mark(node, "rejected");
  if (entry != p->root) {
    av_notef(t, "No method of %s works from here: it fails, and so does the choice above it", name_of(domain, &task));
  }
  return false;
}

// Breadth-first search over the primitive actions alone. Return the number of states expanded, and set
// *length to the length of the shortest plan (-1 if there is none).
static int flat_search(const Domain *domain, const State *start, int goal, int *length) {
  const int n = domain->place_count;
  Tasks actions = {0};
  for (int a = 0; a < n; a++) {
    for (int b = 0; b < n; b++) {
      if (a != b) {
        av_push(&actions, (Task){"walk", a, b});
        av_push(&actions, (Task){"taxi", a, b});
      }
    }
  }
  for (int i = 0; i < domain->stations.len; i++) {
    const int s = domain->stations.items[i];
    av_push(&actions, (Task){"buy", s, -1});
    for (int j = 0; j < domain->stations.len; j++) {
      const int s2 = domain->stations.items[j];
      if (s != s2) av_push(&actions, (Task){"train", s, s2});
    }
  }
  // The depth of every state reached, indexed by place, cash and ticket (cash never grows): -1 if not reached.
  const int cash_values = start->cash + 1;
  int *depth = AV_NEW(int, n * cash_values * 2);
  for (int k = 0; k < n * cash_values * 2; k++) depth[k] = -1;
#define KEY(s) (((s).at * cash_values + (s).cash) * 2 + ((s).ticket ? 1 : 0))
  depth[KEY(*start)] = 0;
  AV_VEC(State) frontier = {0};
  av_push(&frontier, *start);
  int head = 0;
  int expanded = 0;
  while (head < frontier.len) {
    const State state = frontier.items[head++];
    expanded++;
    const int here = depth[KEY(state)];
    if (state.at == goal) {
      *length = here;
      return expanded;
    }
    for (int k = 0; k < actions.len; k++) {
      State after;
      if (!apply(domain, &actions.items[k], &state, &after)) continue;
      if (depth[KEY(after)] == -1) {
        depth[KEY(after)] = here + 1;
        av_push(&frontier, after);
      }
    }
  }
#undef KEY
  *length = -1;
  return expanded;
}

// Plan travel(start, goal) with the methods, then compare with a flat search.
static bool htn_plan(const Domain *domain, int start, int goal, int cash, AvTracer *t, Tasks *plan) {
  Planner planner = new_planner(domain, t);
  const Task task = {"travel", start, goal};
  Entry *root = make_entry(av_nodes_create_label(planner.tree, 0, name_of(domain, &task)));
  planner.root = root;
  const State state = {start, cash, false};
  Agenda agenda = {0};
  av_push(&agenda, (Item){task, root});
  const bool found = seek(&planner, &state, &agenda, plan);
  if (!found) {
    av_notef(t, "Every method has been tried: there is no way to do %s with %d in cash", name_of(domain, &task), cash);
  } else {
    av_notef(t, "A plan of %d actions, found by expanding %d tasks", plan->len, planner.decompositions);
  }
  int length = 0;
  const int expanded = flat_search(domain, &state, goal, &length);
  av_set(t, "flat search expanded", av_int(expanded));
  if (length < 0) {
    av_notef(t, "A breadth-first search over the primitive actions expands all %d reachable states and also finds no "
                "plan",
             expanded);
  } else {
    av_notef(t, "A breadth-first search over the primitive actions, with no methods, expands %d states to find a plan "
                "of %d actions",
             expanded, length);
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Expanding");
  av_legend(t, "frontier", "Method chosen");
  av_legend(t, "done", "Done");
  av_legend(t, "rejected", "Failed");
  const AvJson *places = av_get(input, "places");
  Domain domain = {av_as_strs(places),
                   av_len(places),
                   {0},
                   av_get(input, "distance"),
                   (int)av_get_int(input, "walk_limit"),
                   (int)av_get_int(input, "taxi_base"),
                   (int)av_get_int(input, "ticket_price")};
  const AvJson *stations = av_get(input, "stations");
  for (int k = 0; k < av_len(stations); k++) av_push(&domain.stations, index_of(&domain, av_at_str(stations, k)));
  Tasks plan = {0};
  htn_plan(&domain, index_of(&domain, av_get_str(input, "start")), index_of(&domain, av_get_str(input, "goal")),
           (int)av_get_int(input, "cash"), t, &plan);
}

ALGOVIZ_TOPIC("game-search/htn-planning", run);
