// STRIPS planning in the blocks world. A state is the set of facts that are true, such as
// on(A,B) or clear(C). An action applies when its preconditions are all true, and then deletes
// some facts and adds others. A breadth-first search forward from the start state finds a shortest
// sequence of actions after which every goal fact is true.
#include "algoviz/topic.h"

enum { kGoal = 0, kState = 1 };  // rows of the facts table
static const char *const kTrue = "✓";

// A set of facts as the bits of an integer.
static int mask(const int *facts, int n) {
  int bits = 0;
  for (int k = 0; k < n; k++) bits |= 1 << facts[k];
  return bits;
}

typedef struct {
  const char *name;
  int pre[3], add[3], del[3];
  int npre, nadd, ndel;
  int pre_mask, add_mask, delete_mask;
} Action;

typedef AV_VEC(Action) Actions;

// The facts and actions of the blocks world for the given blocks, and a hand that holds one block.
typedef struct {
  const char *const *blocks;
  int block_count;
  AvStrs facts;
  Actions actions;
} BlocksWorld;

static int fact(const BlocksWorld *world, const char *name) {
  const int at = av_strs_index(&world->facts, name);
  return at == -1 ? world->facts.len : at;
}

static void add_action(BlocksWorld *world, const char *name, int npre, const int *pre, int nadd, const int *add,
                       int ndel, const int *del) {
  Action action = {name, {0}, {0}, {0}, npre, nadd, ndel, mask(pre, npre), mask(add, nadd), mask(del, ndel)};
  memcpy(action.pre, pre, sizeof(int) * (size_t)npre);
  memcpy(action.add, add, sizeof(int) * (size_t)nadd);
  memcpy(action.del, del, sizeof(int) * (size_t)ndel);
  av_push(&world->actions, action);
}

static BlocksWorld new_world(const char *const *blocks, int block_count) {
  BlocksWorld w = {blocks, block_count, {0}, {0}};
  for (int i = 0; i < block_count; i++) {
    for (int j = 0; j < block_count; j++) {
      if (strcmp(blocks[i], blocks[j]) != 0) av_push(&w.facts, av_format("on(%s,%s)", blocks[i], blocks[j]));
    }
  }
  const char *kinds[] = {"ontable", "clear", "holding"};
  for (int k = 0; k < 3; k++) {
    for (int i = 0; i < block_count; i++) av_push(&w.facts, av_format("%s(%s)", kinds[k], blocks[i]));
  }
  av_push(&w.facts, "handempty");
  const int hand = fact(&w, "handempty");
  for (int i = 0; i < block_count; i++) {
    const char *x = blocks[i];
    const int clear = fact(&w, av_format("clear(%s)", x));
    const int ontable = fact(&w, av_format("ontable(%s)", x));
    const int holding = fact(&w, av_format("holding(%s)", x));
    add_action(&w, av_format("pickup(%s)", x), 3, (int[]){clear, ontable, hand}, 1, (int[]){holding}, 3,
               (int[]){ontable, clear, hand});
  }
  for (int i = 0; i < block_count; i++) {
    const char *x = blocks[i];
    const int holding = fact(&w, av_format("holding(%s)", x));
    const int ontable = fact(&w, av_format("ontable(%s)", x));
    const int clear = fact(&w, av_format("clear(%s)", x));
    add_action(&w, av_format("putdown(%s)", x), 1, (int[]){holding}, 3, (int[]){ontable, clear, hand}, 1,
               (int[]){holding});
  }
  for (int i = 0; i < block_count; i++) {
    for (int j = 0; j < block_count; j++) {
      const char *x = blocks[i];
      const char *y = blocks[j];
      if (strcmp(x, y) == 0) continue;
      const int holding_x = fact(&w, av_format("holding(%s)", x));
      const int clear_y = fact(&w, av_format("clear(%s)", y));
      const int on = fact(&w, av_format("on(%s,%s)", x, y));
      const int clear_x = fact(&w, av_format("clear(%s)", x));
      add_action(&w, av_format("stack(%s,%s)", x, y), 2, (int[]){holding_x, clear_y}, 3, (int[]){on, clear_x, hand},
                 2, (int[]){holding_x, clear_y});
    }
  }
  for (int i = 0; i < block_count; i++) {
    for (int j = 0; j < block_count; j++) {
      const char *x = blocks[i];
      const char *y = blocks[j];
      if (strcmp(x, y) == 0) continue;
      const int on = fact(&w, av_format("on(%s,%s)", x, y));
      const int clear_x = fact(&w, av_format("clear(%s)", x));
      const int holding_x = fact(&w, av_format("holding(%s)", x));
      const int clear_y = fact(&w, av_format("clear(%s)", y));
      add_action(&w, av_format("unstack(%s,%s)", x, y), 3, (int[]){on, clear_x, hand}, 2,
                 (int[]){holding_x, clear_y}, 3, (int[]){on, clear_x, hand});
    }
  }
  return w;
}

// Is the named fact true in `state`?
static bool holds(const BlocksWorld *world, int state, const char *name) {
  return ((state >> fact(world, name)) & 1) != 0;
}

// The state of towers listed bottom to top, with the hand empty.
static int from_towers(const BlocksWorld *world, const AvJson *towers) {
  AvInts facts = {0};
  av_push(&facts, fact(world, "handempty"));
  for (int i = 0; i < av_len(towers); i++) {
    const AvJson *tower = av_at(towers, i);
    const int height = av_len(tower);
    av_push(&facts, fact(world, av_format("ontable(%s)", av_at_str(tower, 0))));
    for (int k = 1; k < height; k++) {
      av_push(&facts, fact(world, av_format("on(%s,%s)", av_at_str(tower, k), av_at_str(tower, k - 1))));
    }
    av_push(&facts, fact(world, av_format("clear(%s)", av_at_str(tower, height - 1))));
  }
  return mask(facts.items, facts.len);
}

// A state as its towers, bottom to top, and the block in the hand in brackets: "AC (B)".
static const char *describe(const BlocksWorld *world, int state) {
  AvStrs towers = {0};
  for (int i = 0; i < world->block_count; i++) {
    const char *x = world->blocks[i];
    if (!holds(world, state, av_format("ontable(%s)", x))) continue;
    const char *tower = x;
    const char *top = x;
    while (true) {
      const char *above = "";
      for (int j = 0; j < world->block_count; j++) {
        const char *y = world->blocks[j];
        if (strcmp(y, top) != 0 && holds(world, state, av_format("on(%s,%s)", y, top))) {
          above = y;
          break;
        }
      }
      if (above[0] == '\0') break;
      top = above;
      tower = av_format("%s%s", tower, top);
    }
    av_push(&towers, tower);
  }
  for (int i = 0; i < world->block_count; i++) {
    const char *x = world->blocks[i];
    if (holds(world, state, av_format("holding(%s)", x))) av_push(&towers, av_format("(%s)", x));
  }
  const char *text = "";
  for (int k = 0; k < towers.len; k++) text = av_format("%s%s%s", text, k == 0 ? "" : " ", towers.items[k]);
  return text;
}

// A state the search has reached: its node in the tree, and the state and action it was reached by.
typedef struct {
  int state;
  AvNode *view;
  int before;
  const Action *action;
} Reached;

typedef AV_VEC(Reached) ReachedList;

typedef struct {
  const BlocksWorld *world;
  AvTracer *t;
  AvGrid *table;
  AvNodes *tree;
  int shown;  // the state the table's state row shows
} Planner;

static Planner new_planner(const BlocksWorld *world, AvTracer *t) {
  const char *rows[] = {"goal", "state"};
  Planner p = {world, t, NULL, NULL, 0};
  p.table = av_table(t, "facts", rows, 2, world->facts.items, world->facts.len);
  p.tree = av_nodes(t, "search", "tree");
  return p;
}

// The entry for a reached state, or NULL.
static const Reached *find_reached(const ReachedList *views, int state) {
  for (int k = 0; k < views->len; k++) {
    if (views->items[k].state == state) return &views->items[k];
  }
  return NULL;
}

// Make the state row show `state`, changing only the facts that differ.
static void show(Planner *p, int state) {
  const int count = p->world->facts.len;
  for (int f = 0; f < count; f++) {
    const int now = (state >> f) & 1;
    const int before = (p->shown >> f) & 1;
    if (now && !before) {
      av_grid_set_text(p->table, kState, f, kTrue);
    } else if (before && !now) {
      av_grid_clear(p->table, kState, f);
    }
  }
  p->shown = state;
}

// Follow the search tree back from the goal state, then carry the plan out from the start.
static int plan(Planner *p, int start, int end, const ReachedList *views) {
  AvTracer *t = p->t;
  AvStrs names = {0};
  AvInts reversed = {0};  // the indexes of the actions, last first
  int state = end;
  while (state != start) {
    const Reached *at = find_reached(views, state);
    av_node_mark(at->view, "path");
    av_push(&reversed, (int)(at->action - p->world->actions.items));
    state = at->before;
  }
  av_node_mark(find_reached(views, start)->view, "path");
  av_notef(t, "%s satisfies the goal: a plan of %d actions. Now carry it out", describe(p->world, end), reversed.len);
  show(p, start);
  state = start;
  for (int k = reversed.len - 1; k >= 0; k--) {
    const Action *action = &p->world->actions.items[reversed.items[k]];
    av_push(&names, action->name);
    av_set(t, "action", av_str(action->name));
    for (int i = 0; i < action->npre; i++) av_grid_get(p->table, kState, action->pre[i]);  // every precondition holds
    for (int i = 0; i < action->ndel; i++) av_grid_clear(p->table, kState, action->del[i]);
    for (int i = 0; i < action->nadd; i++) av_grid_set_text(p->table, kState, action->add[i], kTrue);
    state = (state & ~action->delete_mask) | action->add_mask;
  }
  p->shown = state;
  av_set(t, "action", av_null());
  return names.len;
}

// Breadth-first search from `start` to a state containing every fact of `goal`.
static int search(Planner *p, int start, int goal) {
  AvTracer *t = p->t;
  const int count = p->world->facts.len;
  for (int f = 0; f < count; f++) {
    if ((goal >> f) & 1) av_grid_set_text(p->table, kGoal, f, kTrue);
  }
  AvNode *root = av_nodes_create_label(p->tree, 0, describe(p->world, start));
  av_nodes_pointer(p->tree, "start", root);
  ReachedList views = {0};
  av_push(&views, (Reached){start, root, -1, NULL});
  AvInts frontier = {0};
  av_push(&frontier, start);
  int head = 0;
  av_node_mark(root, "frontier");
  int expanded = 0;
  while (head < frontier.len) {
    const int state = frontier.items[head++];
    AvNode *view = find_reached(&views, state)->view;
    av_node_mark(view, "active");
    show(p, state);
    expanded++;
    av_set(t, "expanded", av_int(expanded));
    if ((state & goal) == goal) return plan(p, start, state, &views);
    for (int a = 0; a < p->world->actions.len; a++) {
      const Action *action = &p->world->actions.items[a];
      if ((state & action->pre_mask) != action->pre_mask) continue;  // a precondition is false
      const int after = (state & ~action->delete_mask) | action->add_mask;
      if (find_reached(&views, after) != NULL) continue;  // reached already, by a plan no longer than this one
      AvNode *child = av_nodes_create_label(p->tree, views.len, describe(p->world, after));
      av_node_set_child(view, action->name, child);
      av_node_mark(child, "frontier");
      av_push(&views, (Reached){after, child, state, action});
      av_push(&frontier, after);
    }
    av_node_mark(view, "visited");
  }
  av_note(t, "Every reachable state has been expanded and none satisfies the goal: there is no plan");
  return 0;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "In the queue");
  av_legend(t, "visited", "Expanded");
  av_legend(t, "active", "Expanding");
  av_legend(t, "path", "Plan");
  const AvJson *blocks = av_get(input, "blocks");
  const BlocksWorld world = new_world(av_as_strs(blocks), av_len(blocks));
  const AvJson *names = av_get(input, "goal");
  int *goal_facts = AV_NEW(int, av_len(names));
  for (int k = 0; k < av_len(names); k++) goal_facts[k] = fact(&world, av_at_str(names, k));
  Planner planner = new_planner(&world, t);
  const int start = from_towers(&world, av_get(input, "start"));
  search(&planner, start, mask(goal_facts, av_len(names)));
}

ALGOVIZ_TOPIC("game-search/strips-planning", run);
