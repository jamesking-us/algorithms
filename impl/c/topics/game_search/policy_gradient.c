// Policy gradient (REINFORCE): keep a preference for every move in every cell, turn the preferences into
// probabilities with a softmax, walk whole episodes by sampling from them, and after each episode push the
// preference of every move made up or down in proportion to the return that followed it.
#include "algoviz/topic.h"

// The four moves, in the order of the table's columns.
static const char *const kArrows[4] = {"↑", "→", "↓", "←"};
static const int kRowStep[4] = {-1, 0, 1, 0};
static const int kColStep[4] = {0, 1, 0, -1};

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
    weights.v[move] /= total;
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

// The return after each step: its reward plus the discounted return of the rest of the episode.
static double *returns_of(const AvReals *rewards, double discount) {
  double *result = AV_NEW(double, rewards->len);
  double after = 0.0;
  for (int step = rewards->len - 1; step >= 0; step--) {
    after = rewards->items[step] + discount * after;
    result[step] = after;
  }
  return result;
}

// A probability as a whole number of percent, rounded to the nearest.
static int percent(double probability) { return (int)(probability * 100.0 + 0.5); }

// A value rounded to two decimal places, for showing.
static double two_places(double value) {
  if (value < 0) {
    return -(int)(-value * 100.0 + 0.5) / 100.0;
  }
  return (int)(value * 100.0 + 0.5) / 100.0;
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

typedef struct {
  int v[4];
} Percents;

// One walk through the world: the cells stood in, the moves made there and the rewards they earned.
typedef struct {
  AvInts cells;
  AvInts moves;
  AvReals rewards;
} Episode;

// An agent in a grid world whose only knowledge is a table of preferences, one per move per cell.
//
// Every move earns the step reward (a cost, when it is negative), reaching the goal earns the goal
// reward as well and ends the episode. A move into a wall or off the grid leaves the agent where it is.
typedef struct {
  AvGrid *world;
  int start;
  int goal;
  double step_reward;
  double goal_reward;
  double discount;
  double learning_rate;
  bool use_baseline;
  AvPrng *prng;
  AvTracer *t;
  Moves *preference;
  double baseline;  // the average of the returns seen in earlier episodes
  int seen;         // how many returns that average is over
  int *row_of;
  AvGrid *table;
  Percents *shown;  // the percentages the table shows
  int *shown_arrow;
} Reinforce;

static Reinforce *new_reinforce(AvGrid *world, int start, int goal, double step_reward, double goal_reward,
                                double discount, double learning_rate, bool use_baseline, AvPrng *prng, AvTracer *t) {
  const int size = av_grid_size(world);
  Reinforce *a = AV_NEW(Reinforce, 1);
  *a = (Reinforce){world, start, goal, step_reward, goal_reward, discount, learning_rate, use_baseline, prng, t,
                   AV_NEW(Moves, size), 0.0, 0, AV_NEW(int, size), NULL, AV_NEW(Percents, size), AV_NEW(int, size)};
  // The table has a row for every cell in which the agent has a choice to make.
  AvStrs labels = {0};
  for (int cell = 0; cell < size; cell++) {
    a->row_of[cell] = -1;
    if (cell != goal && !av_grid_is_wall(world, av_grid_row(world, cell), av_grid_col(world, cell))) {
      a->row_of[cell] = labels.len;
      av_push(&labels, av_format("%d,%d", av_grid_row(world, cell), av_grid_col(world, cell)));
    }
  }
  a->table = av_table(t, "policy", labels.items, labels.len, kArrows, 4);
  for (int cell = 0; cell < size; cell++) {
    for (int move = 0; move < 4; move++) a->shown[cell].v[move] = -1;
    a->shown_arrow[cell] = -1;
  }
  av_grid_mark_cell(world, goal, "target");
  return a;
}

// The cell a move leads to: the same cell when a wall or the edge is in the way.
static int after(const Reinforce *a, int cell, int move) {
  const int r = av_grid_row(a->world, cell) + kRowStep[move];
  const int c = av_grid_col(a->world, cell) + kColStep[move];
  if (r < 0 || r >= av_grid_rows(a->world) || c < 0 || c >= av_grid_cols(a->world) || av_grid_is_wall(a->world, r, c)) {
    return cell;
  }
  return av_grid_cell(a->world, r, c);
}

// Walk from the start, sampling every move from the policy, until the goal or the step limit.
static Episode run_episode(Reinforce *a, int max_steps) {
  Episode walked = {{0}, {0}, {0}};
  int cell = a->start;
  av_grid_mark_cell(a->world, cell, "active");
  while (cell != a->goal && walked.moves.len < max_steps) {
    const Moves probabilities = softmax(&a->preference[cell]);
    const int move = sample(&probabilities, av_prng_next_double(a->prng));
    const int arrived = after(a, cell, move);
    av_push(&walked.cells, cell);
    av_push(&walked.moves, move);
    av_push(&walked.rewards, a->step_reward + (arrived == a->goal ? a->goal_reward : 0.0));
    if (arrived != cell) {
      av_grid_mark_cell(a->world, cell, "idle");
      av_grid_mark_cell(a->world, arrived, "active");
    }
    cell = arrived;
  }
  av_grid_mark_cell(a->world, cell, cell == a->goal ? "target" : "idle");
  return walked;
}

// The REINFORCE update. For every step of the episode, move the preferences of its cell along the
// gradient of log(probability of the move made), scaled by the return that followed, less the baseline.
static void learn_from(Reinforce *a, const Episode *walked) {
  const double *returns = returns_of(&walked->rewards, a->discount);
  const double baseline = a->use_baseline ? a->baseline : 0.0;
  for (int step = 0; step < walked->moves.len; step++) {
    const int cell = walked->cells.items[step];
    const Moves probabilities = softmax(&a->preference[cell]);
    const double signal = returns[step] - baseline;
    for (int move = 0; move < 4; move++) {
      // d log p(made) / d preference(move) is 1 - p for the move made and -p for the others.
      const double gradient = (move == walked->moves.items[step] ? 1.0 : 0.0) - probabilities.v[move];
      a->preference[cell].v[move] += a->learning_rate * signal * gradient;
    }
  }
  for (int k = 0; k < walked->rewards.len; k++) {
    a->seen++;
    a->baseline += (returns[k] - a->baseline) / a->seen;
  }
}

// Bring the table of probabilities and the arrows on the grid up to date.
static void show(Reinforce *a) {
  for (int cell = 0; cell < av_grid_size(a->world); cell++) {
    if (a->row_of[cell] == -1) {
      continue;
    }
    const Moves probabilities = softmax(&a->preference[cell]);
    for (int move = 0; move < 4; move++) {
      if (percent(probabilities.v[move]) != a->shown[cell].v[move]) {
        a->shown[cell].v[move] = percent(probabilities.v[move]);
        av_grid_set(a->table, a->row_of[cell], move, a->shown[cell].v[move]);
      }
    }
    const int likeliest = best_of(&probabilities);
    if (likeliest != a->shown_arrow[cell]) {
      a->shown_arrow[cell] = likeliest;
      av_grid_set_text(a->world, av_grid_row(a->world, cell), av_grid_col(a->world, cell), kArrows[likeliest]);
    }
  }
}

// Run the episodes. The first is shown move by move; after that the table is brought up to date after
// episodes 4, 16, 64 and so on, and the chart gets the average return of every `chart_every` episodes.
static void train(Reinforce *a, int episodes, int max_steps, int chart_every) {
  AvTracer *t = a->t;
  const char *series[] = {"average return"};
  AvPlot *chart = av_plot(t, "return", series, 1, "episode", "return per episode");
  show(a);
  int next_report = 1;
  double total = 0.0;
  av_set(t, "episode", av_int(1));
  for (int episode = 1; episode <= episodes; episode++) {
    const Episode walked = run_episode(a, max_steps);
    for (int k = 0; k < walked.rewards.len; k++) {
      total += walked.rewards.items[k];
    }
    if (episode == 1) {
      av_notef(t, "The episode ended after %d moves. Now every move made is pushed up or down by the return that "
                  "followed it",
               walked.moves.len);
    }
    learn_from(a, &walked);
    av_resume(t);  // if it was paused: what follows is recorded
    if (episode % chart_every == 0) {
      av_plot_add(chart, "average return", episode, total / chart_every);
      total = 0.0;
    }
    if (episode == next_report || episode == episodes) {
      av_set(t, "episode", av_int(episode));
      if (a->use_baseline) {
        av_set(t, "baseline", av_real(two_places(a->baseline)));
      }
      show(a);
      if (episode == 1 && episodes > 1) {
        av_note(t, "Later episodes repeat exactly this. From here on the table is brought up to date "
                   "after episodes 4, 16, 64 and so on");
      }
      next_report = 4 * next_report;
    }
    if (episode < episodes) {
      av_pause(t);  // the next episode runs, but its moves are not recorded
    }
  }
}

// Follow the likeliest move from the start until the goal. Returns the number of cells passed through.
static int likeliest_path(Reinforce *a) {
  AvTracer *t = a->t;
  int length = 1;
  bool *on_path = AV_NEW(bool, av_grid_size(a->world));
  int cell = a->start;
  while (cell != a->goal) {
    on_path[cell] = true;
    av_grid_mark_cell(a->world, cell, "path");
    const Moves probabilities = softmax(&a->preference[cell]);
    const int move = best_of(&probabilities);
    av_grid_mark(a->table, a->row_of[cell], move, "path");
    cell = after(a, cell, move);
    if (on_path[cell]) {
      av_note(t, "The likeliest moves from the start never reach the goal");
      return length;
    }
    length++;
  }
  av_notef(t, "The likeliest moves from the start reach the goal in %d steps", length - 1);
  return length;
}

static int cell_at(const AvGrid *world, const AvJson *position) {
  return av_grid_cell(world, (int)av_at_int(position, 0), (int)av_at_int(position, 1));
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Agent");
  av_legend(t, "target", "Goal");
  av_legend(t, "path", "Likeliest moves");
  AvGrid *world = av_grid(t, "world", av_get(input, "world"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Reinforce *agent = new_reinforce(world, cell_at(world, av_get(input, "start")), cell_at(world, av_get(input, "goal")),
                                   av_get_real(input, "step_reward"), av_get_real(input, "goal_reward"),
                                   av_get_real(input, "discount"), av_get_real(input, "learning_rate"),
                                   av_get_bool(input, "baseline"), &prng, t);
  train(agent, (int)av_get_int(input, "episodes"), (int)av_get_int(input, "max_steps"),
        (int)av_get_int(input, "chart_every"));
  likeliest_path(agent);
}

ALGOVIZ_TOPIC("game-search/policy-gradient", run);
