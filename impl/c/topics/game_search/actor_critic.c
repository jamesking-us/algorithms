// One-step actor-critic: learn a policy (the actor) and an estimate of how good each state is (the critic)
// together. After every single move the critic compares what it expected with the reward received plus what
// it expects from the next state; that difference, the temporal-difference error, corrects the critic and
// tells the actor whether the move was better or worse than usual. REINFORCE, which waits for the end of the
// episode and uses the whole return, is included for comparison.
#include "algoviz/topic.h"

static const char *const ARROWS[4] = {"↑", "→", "↓", "←"};  // the four moves, in the order of the preferences
static const int ROW_STEP[4] = {-1, 0, 1, 0};
static const int COL_STEP[4] = {0, 1, 0, -1};

typedef struct {
  double v[4];
} Moves;

// Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow.
static Moves softmax(const Moves *preferences) {
  double top = preferences->v[0];
  for (int move = 0; move < 4; move++) {
    if (preferences->v[move] > top) {
      top = preferences->v[move];
    }
  }
  Moves weights = {{0}};
  double total = 0.0;
  for (int move = 0; move < 4; move++) {
    weights.v[move] = av_exp(preferences->v[move] - top);
    total += weights.v[move];
  }
  for (int move = 0; move < 4; move++) {
    weights.v[move] = weights.v[move] / total;
  }
  return weights;
}

// The move whose slice of [0, 1) contains u, the slices being as wide as the probabilities.
static int sample(const Moves *probabilities, double u) {
  double edge = 0.0;
  for (int move = 0; move < 3; move++) {
    edge += probabilities->v[move];
    if (u < edge) {
      return move;
    }
  }
  return 3;
}

// The position of the largest value, the first of them if several are equal.
static int best_of(const Moves *values) {
  int best = 0;
  for (int move = 1; move < 4; move++) {
    if (values->v[move] > values->v[best]) {
      best = move;
    }
  }
  return best;
}

// A value rounded to two decimal places, for showing.
static double two_places(double value) {
  if (value < 0) {
    return -(int)(-value * 100.0 + 0.5) / 100.0;
  }
  return (int)(value * 100.0 + 0.5) / 100.0;
}

// An agent in a grid world. Every move earns the step reward (a cost, when it is negative) and
// reaching the goal ends the episode. A move into a wall or off the grid leaves the agent where it is.
//
// The actor is a table of preferences, one per move per cell, turned into probabilities by a softmax.
// The critic is a table with one number per cell: the return it expects from there on.
typedef struct {
  int start;
  int goal;
  Moves *preference;
  double *value;  // the critic; the goal's entry stays 0
  const AvGrid *world;
  double step_reward;
  double discount;
  double actor_rate;
  double critic_rate;
  AvPrng prng;
} Agent;

static Agent new_agent(const AvGrid *world, int start, int goal, double step_reward, double discount,
                       double actor_rate, double critic_rate, uint64_t seed) {
  const int size = av_grid_size(world);
  return (Agent){start,       goal,     AV_NEW(Moves, size), AV_NEW(double, size), world, step_reward, discount,
                 actor_rate, critic_rate, av_prng(seed)};
}

// The cell a move leads to: the same cell when a wall or the edge is in the way.
static int after(const Agent *agent, int cell, int move) {
  const AvGrid *world = agent->world;
  const int r = av_grid_row(world, cell) + ROW_STEP[move];
  const int c = av_grid_col(world, cell) + COL_STEP[move];
  if (r < 0 || r >= av_grid_rows(world) || c < 0 || c >= av_grid_cols(world) || av_grid_is_wall(world, r, c)) {
    return cell;
  }
  return av_grid_cell(world, r, c);
}

// Move the preferences of a cell along the gradient of log(probability of the move made),
// scaled by a signal that says how good the move turned out to be.
static void reinforce(Agent *agent, int cell, int move, double signal) {
  Moves *preferences = &agent->preference[cell];
  const Moves probabilities = softmax(preferences);
  for (int other = 0; other < 4; other++) {
    // d log p(made) / d preference(other) is 1 - p for the move made and -p for the others.
    const double gradient = (other == move ? 1.0 : 0.0) - probabilities.v[other];
    preferences->v[other] += agent->actor_rate * signal * gradient;
  }
}

// The pictures of one agent: its likeliest move in every cell and, for actor-critic, the critic's values.
typedef struct {
  AvGrid *world;
  Agent *agent;
  AvGrid *critic;  // NULL when no critic is shown
  AvTracer *t;
  int *arrow;
  int at;  // where the agent is in the episode that is shown in full
} Display;

static Display new_display(Agent *agent, AvGrid *world, AvGrid *critic, AvTracer *t) {
  const int size = av_grid_size(world);
  Display d = {world, agent, critic, t, AV_NEW(int, size), agent->start};
  for (int cell = 0; cell < size; cell++) d.arrow[cell] = -1;
  return d;
}

// One move of the episode that is shown in full: where the agent went and, for actor-critic,
// the error the critic found and the value it corrected.
static void moved(Display *d, int cell, int arrived, double error) {
  if (d->critic != NULL) {
    av_set(d->t, "TD error", av_real(two_places(error)));
    av_grid_set_real(d->critic, av_grid_row(d->world, cell), av_grid_col(d->world, cell),
                     two_places(d->agent->value[cell]));
  }
  if (arrived != cell) {
    av_grid_mark_cell(d->world, cell, "idle");
    av_grid_mark_cell(d->world, arrived, arrived == d->agent->goal ? "target" : "active");
    d->at = arrived;
  }
}

// Take the agent off the grid when the episode shown in full is over.
static void clear_walk(Display *d) {
  if (d->at != d->agent->goal) {
    av_grid_mark_cell(d->world, d->at, "idle");
  }
  if (d->critic != NULL) {
    av_set(d->t, "TD error", av_null());
  }
}

static void show(Display *d) {
  for (int cell = 0; cell < av_grid_size(d->world); cell++) {
    const int r = av_grid_row(d->world, cell);
    const int c = av_grid_col(d->world, cell);
    if (av_grid_is_wall(d->world, r, c) || cell == d->agent->goal) {
      continue;
    }
    const Moves probabilities = softmax(&d->agent->preference[cell]);
    const int likeliest = best_of(&probabilities);
    if (likeliest != d->arrow[cell]) {
      d->arrow[cell] = likeliest;
      av_grid_set_text(d->world, r, c, ARROWS[likeliest]);
    }
    if (d->critic != NULL) {
      av_grid_set_real(d->critic, r, c, two_places(d->agent->value[cell]));
    }
  }
}

// One episode in which both tables are updated after every move. Returns the episode's return.
static double actor_critic_episode(Agent *agent, int max_steps, Display *watcher) {
  int cell = agent->start;
  double total = 0.0;
  int steps = 0;
  while (cell != agent->goal && steps < max_steps) {
    const Moves probabilities = softmax(&agent->preference[cell]);
    const double u = av_prng_next_double(&agent->prng);
    const int move = sample(&probabilities, u);
    const int arrived = after(agent, cell, move);
    // The temporal-difference error: the reward plus what the critic expects next, less what it expected.
    const double error = agent->step_reward + agent->discount * agent->value[arrived] - agent->value[cell];
    agent->value[cell] += agent->critic_rate * error;
    reinforce(agent, cell, move, error);
    total += agent->step_reward;
    steps++;
    if (watcher != NULL) {
      moved(watcher, cell, arrived, error);
    }
    cell = arrived;
  }
  return total;
}

// One episode of REINFORCE: walk to the end first, then update every move made by the return
// that followed it. Returns the episode's return.
static double reinforce_episode(Agent *agent, int max_steps, Display *watcher) {
  AvInts cells = {0};
  AvInts moves = {0};
  int cell = agent->start;
  while (cell != agent->goal && moves.len < max_steps) {
    const Moves probabilities = softmax(&agent->preference[cell]);
    const double u = av_prng_next_double(&agent->prng);
    const int move = sample(&probabilities, u);
    const int arrived = after(agent, cell, move);
    av_push(&cells, cell);
    av_push(&moves, move);
    if (watcher != NULL) {
      moved(watcher, cell, arrived, 0.0);
    }
    cell = arrived;
  }
  double after_step = 0.0;
  double *returns = AV_NEW(double, moves.len);
  for (int step = moves.len - 1; step >= 0; step--) {
    after_step = agent->step_reward + agent->discount * after_step;
    returns[step] = after_step;
  }
  for (int step = 0; step < moves.len; step++) {
    reinforce(agent, cells.items[step], moves.items[step], returns[step]);
  }
  return agent->step_reward * (double)moves.len;
}

// Run the episodes and chart the average return of every `chart_every` of them. With a display, the
// first episode is shown move by move and the tables after episodes 4, 16, 64 and so on.
static void train(Agent *agent, const char *method, int episodes, int max_steps, int chart_every, AvPlot *chart,
                  Display *display, AvTracer *t) {
  double total = 0.0;
  int next_report = 1;
  if (display != NULL) {
    show(display);
    av_set(t, "episode", av_int(1));
  }
  for (int episode = 1; episode <= episodes; episode++) {
    Display *watcher = episode == 1 ? display : NULL;
    if (watcher != NULL) {
      av_grid_mark_cell(display->world, agent->start, "active");
    }
    if (strcmp(method, "actor-critic") == 0) {
      total += actor_critic_episode(agent, max_steps, watcher);
    } else {
      total += reinforce_episode(agent, max_steps, watcher);
    }
    if (episode % chart_every == 0) {
      const double average = total / chart_every;
      av_plot_add(chart, method, episode, average);
      total = 0.0;
    }
    if (display != NULL && (episode == next_report || episode == episodes)) {
      av_set(t, "episode", av_int(episode));
      show(display);
      if (episode == 1) {
        clear_walk(display);
      }
      if (episode == 1 && episodes > 1) {
        av_note(t, "Later episodes repeat exactly this. From here on the tables are brought up to date after episodes "
                   "4, 16, 64 and so on");
      }
      next_report = 4 * next_report;
    }
  }
}

// Follow the likeliest move from the start. Returns the number of steps to the goal, or -1 if
// the moves go round in a circle.
static int likeliest_path(const Agent *agent, AvGrid *world, AvTracer *t) {
  bool *on_path = AV_NEW(bool, av_grid_size(world));
  int cell = agent->start;
  int steps = 0;
  while (cell != agent->goal) {
    on_path[cell] = true;
    av_grid_mark_cell(world, cell, "path");
    const Moves probabilities = softmax(&agent->preference[cell]);
    cell = after(agent, cell, best_of(&probabilities));
    if (on_path[cell]) {
      av_note(t, "The likeliest moves from the start never reach the goal");
      return -1;
    }
    steps++;
  }
  av_notef(t, "The likeliest moves from the start reach the goal in %d steps", steps);
  return steps;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Agent");
  av_legend(t, "target", "Goal");
  av_legend(t, "path", "Likeliest moves");
  const AvJson *given = av_get(input, "methods");
  const char **methods = av_as_strs(given);
  const int method_count = av_len(given);
  AvGrid *world = av_grid(t, "policy", av_get(input, "world"));
  const AvJson *at_start = av_get(input, "start");
  const AvJson *at_goal = av_get(input, "goal");
  const int start = av_grid_cell(world, (int)av_at_int(at_start, 0), (int)av_at_int(at_start, 1));
  const int goal = av_grid_cell(world, (int)av_at_int(at_goal, 0), (int)av_at_int(at_goal, 1));
  av_grid_mark_cell(world, goal, "target");
  AvGrid *critic = NULL;
  if (strcmp(methods[method_count - 1], "actor-critic") == 0) {
    critic = av_grid(t, "critic", av_get(input, "world"));
    av_grid_mark_cell(critic, goal, "target");
  }
  AvPlot *chart = av_plot(t, "return", methods, method_count, "episode", "return per episode");
  for (int k = 0; k < method_count; k++) {
    // Every method starts from the same seed. Only the last one listed is shown in the grids.
    Agent agent = new_agent(world, start, goal, av_get_real(input, "step_reward"), av_get_real(input, "discount"),
                            av_get_real(input, "actor_rate"), av_get_real(input, "critic_rate"),
                            (uint64_t)av_get_int(input, "seed"));
    const bool last = k == method_count - 1;
    Display display = new_display(&agent, world, critic, t);
    train(&agent, methods[k], (int)av_get_int(input, "episodes"), (int)av_get_int(input, "max_steps"),
          (int)av_get_int(input, "chart_every"), chart, last ? &display : NULL, t);
    if (last) {
      likeliest_path(&agent, world, t);
    }
  }
}

ALGOVIZ_TOPIC("game-search/actor-critic", run);
