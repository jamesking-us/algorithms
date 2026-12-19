// Policy iteration: work out what a fixed plan is worth, improve the plan with that, and repeat until it holds.
#include <string.h>

#include "algoviz/topic.h"

static const char *const ARROWS[4] = {"↑", "→", "↓", "←"};  // the four moves, in the order neighbours are listed
static const int ROW_STEP[4] = {-1, 0, 1, 0};
static const int COL_STEP[4] = {0, 1, 0, -1};

// The open cells of a map as the states of a graph, with an arrow to each open cell next door.
typedef struct {
  int rows;
  int cols;
  int **state;  // the state of each open cell
  AvInts row;
  AvInts col;
} GridWorld;

static GridWorld grid_world(const AvJson *cells) {
  GridWorld world = {av_len(cells), (int)strlen(av_at_str(cells, 0)), NULL, {0}, {0}};
  world.state = AV_NEW(int *, world.rows);
  for (int r = 0; r < world.rows; r++) {
    world.state[r] = AV_NEW(int, world.cols);
    for (int c = 0; c < world.cols; c++) {
      world.state[r][c] = -1;
    }
  }
  for (int r = 0; r < world.rows; r++) {
    const char *line = av_at_str(cells, r);
    for (int c = 0; c < world.cols; c++) {
      if (line[c] != '#') {
        world.state[r][c] = world.row.len;
        av_push(&world.row, r);
        av_push(&world.col, c);
      }
    }
  }
  return world;
}

// The state one move away, or -1 if a wall or the edge is in the way.
static int next_to(const GridWorld *world, int s, int move) {
  const int r = world->row.items[s] + ROW_STEP[move];
  const int c = world->col.items[s] + COL_STEP[move];
  if (r < 0 || r >= world->rows || c < 0 || c >= world->cols) {
    return -1;
  }
  return world->state[r][c];
}

// States where the cells are; the exits have no way out.
static AvJson *drawing(const GridWorld *world, int goal, int pit) {
  AvJson *nodes = av_json_array();
  AvJson *edges = av_json_array();
  for (int s = 0; s < world->row.len; s++) {
    const double x = (world->col.items[s] + 0.5) / world->cols;
    const double y = (world->row.items[s] + 0.5) / world->rows;
    const char *label = av_format("%d,%d", world->row.items[s], world->col.items[s]);
    AvJson *node = av_json_push(nodes, av_json(av_json_object()));
    av_json_put(node, "label", av_str(label));
    av_json_put(node, "x", av_real(x));
    av_json_put(node, "y", av_real(y));
    if (s != goal && s != pit) {
      for (int move = 0; move < 4; move++) {
        if (next_to(world, s, move) != -1) {
          AvJson *edge = av_json_push(edges, av_json(av_json_array()));
          av_json_push(edge, av_int(s));
          av_json_push(edge, av_int(next_to(world, s, move)));
        }
      }
    }
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  av_json_put(spec, "nodes", av_json(nodes));
  av_json_put(spec, "edges", av_json(edges));
  return spec;
}

// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Every
// other move earns the step reward and always succeeds. The policy is an arrow out of every cell.
typedef struct {
  const GridWorld *world;
  AvGraph *graph;
  int goal;
  int pit;
  double step_reward;
  double discount;
  AvTracer *t;
  double *values;
  int *policy;  // the state each state's arrow leads to; -1 at the exits
} PolicyIteration;

static PolicyIteration policy_iteration_new(const GridWorld *world, AvGraph *graph, int goal, int pit,
                                            double step_reward, double discount, AvTracer *t) {
  const int n = av_graph_size(graph);
  PolicyIteration p = {world, graph, goal, pit, step_reward, discount, t, AV_NEW(double, n), AV_NEW(int, n)};
  for (int s = 0; s < n; s++) {
    p.policy[s] = -1;
  }
  p.values[goal] = 1.0;
  p.values[pit] = -1.0;
  return p;
}

// Whether the player has a move to choose in this state.
static bool chooses(const PolicyIteration *p, int s) { return s != p->goal && s != p->pit && p->policy[s] != -1; }

// Every cell starts with the same move where it can make it, or the next one clockwise that it can.
static void first_policy(PolicyIteration *p, int first_move) {
  for (int s = 0; s < av_graph_size(p->graph); s++) {
    if (s == p->goal || s == p->pit) {
      continue;
    }
    for (int turn = 0; turn < 4; turn++) {
      const int target = next_to(p->world, s, (first_move + turn) % 4);
      if (target != -1) {
        p->policy[s] = target;
        av_graph_mark_edge(p->graph, s, target, "tree");
        break;
      }
    }
  }
}

// One pass of the update V(s) = step reward + discount × V(where the arrow leads), in place.
static double sweep(PolicyIteration *p) {
  double largest = 0.0;
  for (int s = 0; s < av_graph_size(p->graph); s++) {
    if (!chooses(p, s)) {
      continue;
    }
    av_graph_mark_node(p->graph, s, "active");
    const double value = p->step_reward + p->discount * p->values[p->policy[s]];
    double change = value - p->values[s];
    if (change < 0) {
      change = -change;
    }
    largest = largest < change ? change : largest;
    p->values[s] = value;
    av_graph_set_value(p->graph, s, value);
    av_graph_mark_node(p->graph, s, "idle");
  }
  return largest;
}

// Find what the current policy is worth from every cell by sweeping until the values settle.
//
// With `shown` the first sweep is recorded state by state; the rest only by their result.
static int evaluate(PolicyIteration *p, double tolerance, int max_sweeps, bool shown) {
  const int n = av_graph_size(p->graph);
  double *before = AV_NEW(double, n);
  memcpy(before, p->values, sizeof(double) * (size_t)n);
  if (!shown) {
    av_pause(p->t);
  }
  int sweeps = 0;
  while (true) {
    const double change = sweep(p);
    sweeps++;
    if (sweeps == 1 && shown) {
      av_note(p->t, "Later sweeps repeat these steps until no value moves by more than the tolerance");
      av_pause(p->t);
    }
    if (change < tolerance || sweeps == max_sweeps) {
      break;
    }
  }
  av_resume(p->t);
  for (int s = 0; s < n; s++) {
    if (p->values[s] != before[s]) {
      av_graph_set_value(p->graph, s, p->values[s]);  // what the unrecorded sweeps changed
    }
  }
  return sweeps;
}

// Point every arrow at the neighbour that is worth most, if it is better than where it points now.
static int improve(PolicyIteration *p) {
  int changed = 0;
  for (int s = 0; s < av_graph_size(p->graph); s++) {
    if (!chooses(p, s)) {
      continue;
    }
    av_graph_mark_node(p->graph, s, "active");
    int best = p->policy[s];
    double best_worth = p->step_reward + p->discount * p->values[best];
    for (int k = 0; k < av_graph_degree(p->graph, s); k++) {
      const int target = av_graph_neighbor(p->graph, s, k);
      const double worth = p->step_reward + p->discount * p->values[target];
      if (worth > best_worth) {  // only a strictly better move replaces the current one
        best = target;
        best_worth = worth;
      }
    }
    if (best != p->policy[s]) {
      av_graph_mark_edge(p->graph, s, p->policy[s], "idle");
      av_graph_mark_edge(p->graph, s, best, "tree");
      p->policy[s] = best;
      changed++;
    }
    av_graph_mark_node(p->graph, s, "idle");
  }
  return changed;
}

// Alternate evaluation and improvement until no arrow changes. Returns the number of rounds.
static int solve(PolicyIteration *p, int first_move, double tolerance, int max_sweeps) {
  first_policy(p, first_move);
  int rounds = 0;
  while (true) {
    rounds++;
    av_set(p->t, "round", av_int(rounds));
    const int sweeps = evaluate(p, tolerance, max_sweeps, rounds == 1);
    if (sweeps == max_sweeps) {
      av_note(p->t, av_format("The values of this policy stopped at the limit of %d sweeps, still changing",
                              max_sweeps));
    } else {
      av_note(p->t, av_format("The values of this policy settled after %d sweeps. Now improve it", sweeps));
    }
    const int changed = improve(p);
    if (changed == 0) {
      av_note(p->t, av_format("No arrow changed: the policy is optimal after %d rounds", rounds));
      return rounds;
    }
    if (changed == 1) {
      av_note(p->t, "1 arrow changed; work out what the new policy is worth");
    } else {
      av_note(p->t, av_format("%d arrows changed; work out what the new policy is worth", changed));
    }
  }
}

// Follow the arrows from the start until the game ends or a state comes round again.
static AvInts follow(PolicyIteration *p, int start) {
  AvInts path = {0};
  av_push(&path, start);
  bool *seen = AV_NEW(bool, av_graph_size(p->graph));
  int s = start;
  av_graph_mark_node(p->graph, s, "path");
  while (chooses(p, s) && !seen[s]) {
    seen[s] = true;
    av_graph_mark_edge(p->graph, s, p->policy[s], "path");
    s = p->policy[s];
    av_graph_mark_node(p->graph, s, "path");
    av_push(&path, s);
  }
  const int steps = path.len - 1;
  if (s == p->goal) {
    av_note(p->t, av_format("From the start the policy reaches the goal in %d steps", steps));
  } else if (s == p->pit) {
    av_note(p->t,
            av_format("From the start the policy walks into the pit after %d steps: every other way costs more", steps));
  } else {
    av_note(p->t, "From the start the policy goes round in a circle: nothing makes an exit worth reaching");
  }
  return path;
}

static int state_at(const GridWorld *world, const AvJson *position) {
  return world->state[av_at_int(position, 0)][av_at_int(position, 1)];
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "tree", "Policy");
  const GridWorld world = grid_world(av_get(av_get(input, "world"), "cells"));
  const int start = state_at(&world, av_get(input, "start"));
  const int goal = state_at(&world, av_get(input, "goal"));
  const int pit = state_at(&world, av_get(input, "pit"));
  AvGraph *graph = av_graph(t, "world", drawing(&world, goal, pit), NULL);
  av_graph_set_value(graph, goal, 1.0);
  av_graph_mark_node(graph, goal, "target");
  av_graph_set_value(graph, pit, -1.0);
  av_graph_mark_node(graph, pit, "rejected");
  PolicyIteration solver = policy_iteration_new(&world, graph, goal, pit, av_get_real(input, "step_reward"),
                                                av_get_real(input, "discount"), t);
  const char *first = av_get_str(input, "first_move");
  int first_move = 0;
  while (strcmp(ARROWS[first_move], first) != 0) {
    first_move++;
  }
  solve(&solver, first_move, av_get_real(input, "tolerance"), (int)av_get_int(input, "max_sweeps"));
  follow(&solver, start);
}

ALGOVIZ_TOPIC("game-search/policy-iteration", run);
