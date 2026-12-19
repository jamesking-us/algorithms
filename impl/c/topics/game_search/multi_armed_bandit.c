// Multi-armed bandits: share pulls between slot machines so as to win often while still finding the best one.
#include "algoviz/topic.h"

// The columns of the table.
enum { kRate = 0, kPulls = 1, kWins = 2, kEstimate = 3, kBound = 4 };

// The square root by Newton's iteration, written out so that every language computes the same digits.
// In your own code, call the library's sqrt.
static double square_root(double value) {
  if (value <= 0.0) {
    return 0.0;
  }
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int i = 0; i < 40; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

static const char *arm_name(int arm) { return av_format("%c", (char)('A' + arm)); }

// Arms that pay 1 with a fixed chance each, unknown to the player, and 0 otherwise.
typedef struct {
  const double *rates;
  int arms;
  bool ucb1;  // the strategy is "ucb1"
  double epsilon;
  AvPrng *prng;
  AvTracer *t;
  int *pulls;
  int *wins;
  double *estimate;
  double *bound;
  int total;  // pulls so far, over all arms
  AvGrid *table;
} Bandit;

static Bandit new_bandit(const double *rates, int arms, const char *strategy, double epsilon, AvPrng *prng,
                         AvTracer *t) {
  Bandit b = {rates, arms, strcmp(strategy, "ucb1") == 0, epsilon, prng, t, AV_NEW(int, arms), AV_NEW(int, arms),
              AV_NEW(double, arms), AV_NEW(double, arms), 0, NULL};
  const char **names = AV_NEW(const char *, arms);
  for (int arm = 0; arm < arms; arm++) {
    names[arm] = arm_name(arm);
  }
  const char *columns[] = {"true rate", "pulls", "wins", "estimate", "bound"};
  b.table = av_table(t, "arms", names, arms, columns, b.ucb1 ? 5 : 4);
  for (int arm = 0; arm < arms; arm++) {
    av_grid_set_real(b.table, arm, kRate, rates[arm]);
  }
  return b;
}

// The arm with the highest estimate, the first of them if several are equal.
static int best_estimate(const Bandit *b) {
  int best = 0;
  for (int arm = 1; arm < b->arms; arm++) {
    if (b->estimate[arm] > b->estimate[best]) {
      best = arm;
    }
  }
  return best;
}

// Usually the arm that has paid best so far; with chance epsilon, any arm at random.
static int choose_epsilon_greedy(Bandit *b) {
  if (av_prng_next_double(b->prng) < b->epsilon) {
    av_note(b->t, "A random arm this time, to explore");
    return av_prng_next_int(b->prng, b->arms);
  }
  return best_estimate(b);
}

// Every arm once; then the arm whose estimate plus uncertainty bonus is highest.
//
// The bonus sqrt(2 ln n / pulls) is large for an arm that has been tried rarely, and it
// shrinks as the arm is tried, so no arm is given up on for good.
static int choose_ucb1(Bandit *b) {
  for (int arm = 0; arm < b->arms; arm++) {
    if (b->pulls[arm] == 0) {
      return arm;
    }
  }
  int best = 0;
  for (int arm = 0; arm < b->arms; arm++) {
    const double bonus = square_root(2.0 * av_log((double)b->total) / b->pulls[arm]);
    b->bound[arm] = b->estimate[arm] + bonus;
    av_grid_set_real(b->table, arm, kBound, b->bound[arm]);
    if (b->bound[arm] > b->bound[best]) {
      best = arm;
    }
  }
  return best;
}

// Choose an arm, pull it and learn from what it paid. Returns the arm.
static int pull(Bandit *b) {
  const int arm = b->ucb1 ? choose_ucb1(b) : choose_epsilon_greedy(b);
  av_grid_mark(b->table, arm, kEstimate, "active");
  const bool won = av_prng_next_double(b->prng) < b->rates[arm];
  b->total++;
  b->pulls[arm]++;
  av_grid_set(b->table, arm, kPulls, b->pulls[arm]);
  if (won) {
    b->wins[arm]++;
    av_grid_set(b->table, arm, kWins, b->wins[arm]);
  }
  b->estimate[arm] = (double)b->wins[arm] / b->pulls[arm];
  av_grid_set_real(b->table, arm, kEstimate, b->estimate[arm]);
  av_grid_mark(b->table, arm, kEstimate, "idle");
  return arm;
}

// Bring the table up to date, given what it showed last.
static void show(Bandit *b, const int *shown_pulls, const int *shown_wins, const double *shown_bound) {
  for (int arm = 0; arm < b->arms; arm++) {
    if (b->pulls[arm] != shown_pulls[arm]) {
      av_grid_set(b->table, arm, kPulls, b->pulls[arm]);
      av_grid_set_real(b->table, arm, kEstimate, b->estimate[arm]);
    }
    if (b->wins[arm] != shown_wins[arm]) {
      av_grid_set(b->table, arm, kWins, b->wins[arm]);
    }
    if (b->ucb1 && b->bound[arm] != shown_bound[arm]) {
      av_grid_set_real(b->table, arm, kBound, b->bound[arm]);
    }
  }
}

// The regret to one decimal place.
static const char *regret_text(double regret) {
  const int tenths = (int)(regret * 10.0 + 0.5);
  return av_format("%d.%d", tenths / 10, tenths % 10);
}

// What the table showed last.
typedef struct {
  int *pulls;
  int *wins;
  double *bound;
} Shown;

static void remember(const Bandit *b, Shown *shown) {
  memcpy(shown->pulls, b->pulls, sizeof(int) * (size_t)b->arms);
  memcpy(shown->wins, b->wins, sizeof(int) * (size_t)b->arms);
  memcpy(shown->bound, b->bound, sizeof(double) * (size_t)b->arms);
}

// Pull `pulls` times. The first `shown` pulls are shown one by one, then the table is brought up to
// date after 25, 50, 100 pulls and so on, and the regret is plotted every ten pulls.
//
// Regret is what was lost against always pulling the best arm: the best rate minus the rate of
// the arm pulled, added up. Returns how often each arm was pulled.
static int *play(const double *rates, int arms, const char *strategy, double epsilon, int pulls, int shown,
                 uint64_t seed, AvTracer *t) {
  AvPrng prng = av_prng(seed);
  Bandit bandit = new_bandit(rates, arms, strategy, epsilon, &prng, t);
  const char *series[] = {"regret"};
  AvPlot *chart = av_plot(t, "regret", series, 1, "pulls", "regret");
  int best = 0;
  for (int arm = 1; arm < arms; arm++) {
    if (rates[arm] > rates[best]) {
      best = arm;
    }
  }
  double regret = 0.0;
  int next_report = 25;
  Shown last = {AV_NEW(int, arms), AV_NEW(int, arms), AV_NEW(double, arms)};
  remember(&bandit, &last);
  if (shown == 0) {
    av_pause(t);
  }
  for (int n = 1; n <= pulls; n++) {
    const int arm = pull(&bandit);
    regret += rates[best] - rates[arm];
    if (n <= shown) {
      av_set(t, "pulls", av_int(n));
    }
    av_resume(t);  // if it was paused: what follows is recorded
    if (n % 10 == 0) {
      av_plot_add(chart, "regret", n, regret);
    }
    if (n > shown && (n >= next_report || n == pulls)) {
      av_set(t, "pulls", av_int(n));
      show(&bandit, last.pulls, last.wins, last.bound);
      remember(&bandit, &last);
      while (next_report <= n) {
        next_report = 2 * next_report;
      }
    }
    if (n == shown) {
      av_note(t, "From here on the table is brought up to date after 25, 50, 100 pulls and so on");
      remember(&bandit, &last);
    }
    if (n >= shown) {
      av_pause(t);  // the next pull runs, but is not recorded step by step
    }
  }
  av_resume(t);
  av_notef(t, "After %d pulls the best arm, %s, had %d of them. Expected winnings lost to the other arms: %s", pulls,
           arm_name(best), bandit.pulls[best], regret_text(regret));
  return bandit.pulls;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *arms = av_get(input, "arms");
  play(av_as_reals(arms), av_len(arms), av_get_str(input, "strategy"), av_get_real(input, "epsilon"),
       (int)av_get_int(input, "pulls"), (int)av_get_int(input, "shown_pulls"), (uint64_t)av_get_int(input, "seed"),
       t);
}

ALGOVIZ_TOPIC("game-search/multi-armed-bandit", run);
