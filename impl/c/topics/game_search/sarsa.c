// SARSA: learn how good every move is by following your own exploring policy, on a grid with a cliff.
#include "algoviz/topic.h"

// The four moves, in the order of the table's columns.
static const char *const kArrows[4] = {"↑", "→", "↓", "←"};
static const int kRowStep[4] = {-1, 0, 1, 0};
static const int kColStep[4] = {0, 1, 0, -1};
static const double kStepReward = -1.0;    // every move costs one
static const double kCliffReward = -100.0;  // and stepping off the cliff a hundred, and back to the start

typedef struct {
  double v[4];
} Estimates;

// The move with the highest estimate, the first of them if several are equal.
static int best_of(const Estimates *estimates) {
  int best = 0;
  for (int move = 1; move < 4; move++) {
    if (estimates->v[move] > estimates->v[best]) {
      best = move;
    }
  }
  return best;
}

// An agent on a grid world with a cliff, and its estimate of every move in every cell.
//
// Every move costs 1. A move off the grid leaves the agent where it is; a move onto the cliff
// costs 100 and puts it back at the start. An episode ends at the goal.
typedef struct {
  AvGrid *world;
  int start;
  int goal;
  const bool *cliff;
  double discount;
  double learning_rate;
  double epsilon;
  AvPrng *prng;
  AvTracer *t;
  Estimates *q;
  int *row_of;
  AvGrid *table;
} Sarsa;

// The table has a row for every cell in which the agent has a choice to make.
static AvStrs choices(Sarsa *s) {
  AvStrs labels = {0};
  for (int cell = 0; cell < av_grid_size(s->world); cell++) {
    if (cell != s->goal && !s->cliff[cell]) {
      s->row_of[cell] = labels.len;
      av_push(&labels, av_format("%d,%d", av_grid_row(s->world, cell), av_grid_col(s->world, cell)));
    }
  }
  return labels;
}

static Sarsa new_sarsa(AvGrid *world, int start, int goal, const bool *cliff, double discount, double learning_rate,
                       double epsilon, AvPrng *prng, AvTracer *t) {
  const int size = av_grid_size(world);
  Sarsa s = {world, start, goal, cliff, discount, learning_rate, epsilon, prng, t, AV_NEW(Estimates, size),
             AV_NEW(int, size), NULL};
  for (int cell = 0; cell < size; cell++) s.row_of[cell] = -1;
  const AvStrs labels = choices(&s);
  s.table = av_table(t, "q", labels.items, labels.len, kArrows, 4);
  for (int cell = 0; cell < size; cell++) {
    if (s.cliff[cell]) {
      av_grid_set_cell(s.world, cell, -100);
      av_grid_mark_cell(s.world, cell, "rejected");
    }
  }
  av_grid_mark_cell(s.world, s.goal, "target");
  return s;
}

// The cell a move leads to: the same cell when the edge is in the way.
static int after(const Sarsa *s, int cell, int move) {
  const int r = av_grid_row(s->world, cell) + kRowStep[move];
  const int c = av_grid_col(s->world, cell) + kColStep[move];
  if (r < 0 || r >= av_grid_rows(s->world) || c < 0 || c >= av_grid_cols(s->world)) {
    return cell;
  }
  return av_grid_cell(s->world, r, c);
}

// Epsilon-greedy: mostly the best move known so far, but now and then a random one.
static int choose(Sarsa *s, int cell) {
  if (av_prng_next_double(s->prng) < s->epsilon) {
    av_note(s->t, "A random move this time, to explore");
    return av_prng_next_int(s->prng, 4);
  }
  return best_of(&s->q[cell]);
}

// Walk from the start to the goal or the step limit, learning from every move. Returns the rewards collected.
//
// Only the first `shown_steps` moves are recorded.
static double run_episode(Sarsa *s, int max_steps, int shown_steps) {
  AvTracer *t = s->t;
  int cell = s->start;
  av_grid_mark_cell(s->world, cell, "active");
  int move = choose(s, cell);
  double total = 0.0;
  int steps = 0;
  while (cell != s->goal && steps < max_steps) {
    if (steps == shown_steps) {
      av_grid_mark_cell(s->world, cell, "idle");
      av_note(t, "The rest of this episode runs without being shown");
      av_pause(t);
    }
    av_grid_mark(s->table, s->row_of[cell], move, "active");
    int arrived = after(s, cell, move);
    double reward = kStepReward;
    if (s->cliff[arrived]) {
      reward = kCliffReward;
      av_note(t, "Over the edge of the cliff: -100, and back to the start");
      arrived = s->start;
    }
    total += reward;
    steps++;
    if (arrived != cell) {
      av_grid_mark_cell(s->world, cell, "idle");
      if (arrived != s->goal) {
        av_grid_mark_cell(s->world, arrived, "active");
      }
    }

    // The next move is chosen now, by the same exploring rule, and the update looks at it:
    // state, action, reward, state, action.
    int following = 0;
    double ahead = 0.0;
    if (arrived != s->goal) {
      following = choose(s, arrived);
      ahead = s->q[arrived].v[following];
    }
    const double target = reward + s->discount * ahead;
    Estimates *q = &s->q[cell];
    const double before = q->v[best_of(q)];
    q->v[move] += s->learning_rate * (target - q->v[move]);
    av_grid_set_real(s->table, s->row_of[cell], move, q->v[move]);
    if (q->v[best_of(q)] != before) {
      av_grid_set_real(s->world, av_grid_row(s->world, cell), av_grid_col(s->world, cell), q->v[best_of(q)]);
    }
    av_grid_mark(s->table, s->row_of[cell], move, "idle");
    cell = arrived;
    move = following;
  }
  if (cell != s->goal) {
    av_grid_mark_cell(s->world, cell, "idle");
  }
  return total;
}

// Bring both tables up to date, given the estimates they showed last.
static void show_changes(Sarsa *s, const Estimates *shown) {
  for (int cell = 0; cell < av_grid_size(s->world); cell++) {
    if (s->row_of[cell] == -1) {
      continue;
    }
    for (int move = 0; move < 4; move++) {
      if (s->q[cell].v[move] != shown[cell].v[move]) {
        av_grid_set_real(s->table, s->row_of[cell], move, s->q[cell].v[move]);
      }
    }
    const double worth = s->q[cell].v[best_of(&s->q[cell])];
    if (worth != shown[cell].v[best_of(&shown[cell])]) {
      av_grid_set_real(s->world, av_grid_row(s->world, cell), av_grid_col(s->world, cell), worth);
    }
  }
}

// Run the episodes. The first `shown_steps` moves are shown one by one, the rest only by what they changed.
//
// The tables are brought up to date after episodes 1, 8 and 64, and after the last one. The
// chart shows the average reward of every ten episodes.
static void learn(Sarsa *s, int episodes, int max_steps, int shown_steps) {
  AvTracer *t = s->t;
  const int size = av_grid_size(s->world);
  const char *series[] = {"reward"};
  AvPlot *chart = av_plot(t, "reward", series, 1, "episode", "reward per episode");
  Estimates *shown = AV_NEW(Estimates, size);
  memcpy(shown, s->q, sizeof(Estimates) * (size_t)size);
  int next_report = 1;
  double total = 0.0;
  av_set(t, "episode", av_int(1));
  for (int episode = 1; episode <= episodes; episode++) {
    total += run_episode(s, max_steps, shown_steps);
    av_resume(t);
    if (episode % 10 == 0) {
      av_plot_add(chart, "reward", episode, total / 10);
      total = 0.0;
    }
    if (episode == next_report || episode == episodes) {
      av_set(t, "episode", av_int(episode));
      show_changes(s, shown);
      memcpy(shown, s->q, sizeof(Estimates) * (size_t)size);
      if (episode == 1) {
        av_note(t, "From here on the tables are brought up to date after episodes 8 and 64 and at the end");
      }
      next_report = 8 * next_report;
    }
    av_pause(t);  // the next episode runs, but its steps are not recorded
  }
  av_resume(t);
}

// Follow the best known move from the start until the goal. Returns the number of cells passed through.
static int greedy_path(Sarsa *s) {
  AvTracer *t = s->t;
  int length = 1;
  bool *on_path = AV_NEW(bool, av_grid_size(s->world));
  int cell = s->start;
  while (cell != s->goal) {
    on_path[cell] = true;
    av_grid_mark_cell(s->world, cell, "path");
    const int move = best_of(&s->q[cell]);
    av_grid_mark(s->table, s->row_of[cell], move, "path");
    cell = after(s, cell, move);
    if (s->cliff[cell]) {
      av_note(t, "The best known moves from the start lead over the cliff: not enough has been learned yet");
      return length;
    }
    if (on_path[cell]) {
      av_note(t, "The best known moves from the start go round in a circle: not enough has been learned yet");
      return length;
    }
    length++;
  }
  av_notef(t, "The best known moves from the start reach the goal in %d steps", length - 1);
  return length;
}

static int cell_at(const AvGrid *world, const AvJson *position) {
  return av_grid_cell(world, (int)av_at_int(position, 0), (int)av_at_int(position, 1));
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *world = av_grid(t, "world", av_get(input, "world"));
  bool *cliff = AV_NEW(bool, av_grid_size(world));
  const AvJson *places = av_get(input, "cliff");
  for (int k = 0; k < av_len(places); k++) {
    cliff[cell_at(world, av_at(places, k))] = true;
  }
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Sarsa agent = new_sarsa(world, cell_at(world, av_get(input, "start")), cell_at(world, av_get(input, "goal")), cliff,
                          av_get_real(input, "discount"), av_get_real(input, "learning_rate"),
                          av_get_real(input, "epsilon"), &prng, t);
  learn(&agent, (int)av_get_int(input, "episodes"), (int)av_get_int(input, "max_steps"),
        (int)av_get_int(input, "shown_steps"));
  greedy_path(&agent);
}

ALGOVIZ_TOPIC("game-search/sarsa", run);
