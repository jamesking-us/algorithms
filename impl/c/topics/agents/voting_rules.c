// Voting rules for aggregating judges: several judges each rank the same candidate answers, and a
// rule turns the rankings into one winner. Plurality counts first choices. The Borda count gives a
// candidate m - 1 points for each first place, m - 2 for each second, and so on. Instant runoff removes
// the candidate with the fewest first choices until one has a majority. The Condorcet winner beats every
// other candidate head to head; there may be none, when the majorities run in a cycle. Ties go to the
// candidate listed first.
//
// No language model runs here: the judges' rankings are given in the input.
#include "algoviz/topic.h"

enum { PLURALITY = 0, BORDA = 1, RUNOFF = 2, PAIRWISE = 3 };  // columns of the scores table
static const char *const kOrdinals[] = {"1st", "2nd", "3rd", "4th", "5th", "6th"};

static int position(const AvInts *ranking, int c) {
  int k = 0;
  while (k < ranking->len && ranking->items[k] != c) {
    k++;
  }
  return k;
}

// The candidate with the highest score among those given; ties go to the one listed first.
static int best(const int *scores, const AvInts *candidates) {
  int winner = candidates->items[0];
  for (int k = 0; k < candidates->len; k++) {
    const int c = candidates->items[k];
    if (scores[c] > scores[winner]) {
      winner = c;
    }
  }
  return winner;
}

typedef struct {
  int b;
  int place;
} Cell;
typedef AV_VEC(Cell) Cells;

typedef struct {
  AvTracer *t;
  const char *const *names;
  int m;
  const int *counts;       // how many judges cast each kind of ballot
  const AvInts *rankings;  // each ballot's candidates, best first
  int nballots;
  int judges;
  AvGrid *ballots;
  AvGrid *scores;
  Cells marked;  // ballot cells that carry a mark
  bool *beaten;  // has some candidate beaten this one head to head?
} Election;

// The ballots table, filled in with every ballot's ranking.
static AvGrid *ballot_table(const char *const *names, int m, const int *counts, const AvInts *rankings, int nballots,
                            AvTracer *t) {
  const char **labels = AV_NEW(const char *, nballots + 1);
  for (int b = 0; b < nballots; b++) {
    labels[b] = av_format("%d%s", counts[b], counts[b] > 1 ? " judges" : " judge");
  }
  AvGrid *ballots = av_table(t, "ballots", labels, nballots, kOrdinals, m);
  for (int b = 0; b < nballots; b++) {
    for (int place = 0; place < rankings[b].len; place++) {
      av_grid_set_text(ballots, b, place, names[rankings[b].items[place]]);
    }
  }
  return ballots;
}

static void new_election(Election *e, const char *const *names, int m, const int *counts, const AvInts *rankings,
                         int nballots, const char *extra, AvTracer *t) {
  *e = (Election){0};
  e->t = t;
  e->names = names;
  e->m = m;
  e->counts = counts;
  e->rankings = rankings;
  e->nballots = nballots;
  e->ballots = ballot_table(names, m, counts, rankings, nballots, t);
  const char *columns[] = {"plurality", "Borda", "runoff", "pairwise wins", extra};
  e->scores = av_table(t, "scores", names, m, columns, extra != NULL ? 5 : 4);
  for (int b = 0; b < nballots; b++) {
    e->judges += counts[b];
  }
}

static void mark_ballot(Election *e, int b, int place, const char *state) {
  av_grid_mark(e->ballots, b, place, state);
  for (int k = 0; k < e->marked.len; k++) {
    if (e->marked.items[k].b == b && e->marked.items[k].place == place) {
      return;
    }
  }
  av_push(&e->marked, (Cell){b, place});
}

// Count each ballot for its highest-ranked candidate still in the running.
static int *first_choices(Election *e, const AvInts *remaining, int column) {
  int *tally = AV_NEW(int, e->m);
  for (int k = 0; k < remaining->len; k++) {
    av_grid_set(e->scores, remaining->items[k], column, 0);
  }
  for (int b = 0; b < e->nballots; b++) {
    int place = 0;
    while (!av_ints_contains(remaining, e->rankings[b].items[place])) {
      place++;
    }
    int top = e->rankings[b].items[place];
    mark_ballot(e, b, place, "frontier");
    tally[top] += e->counts[b];
    av_grid_set(e->scores, top, column, tally[top]);
  }
  return tally;
}

static int plurality_winner(Election *e, const AvInts *remaining, int column) {
  int *tally = first_choices(e, remaining, column);
  int winner = best(tally, remaining);
  av_grid_mark(e->scores, winner, column, "done");
  return winner;
}

static int borda(Election *e) {
  int m = e->m;
  int *points = AV_NEW(int, m);
  for (int c = 0; c < m; c++) {
    av_grid_set(e->scores, c, BORDA, 0);
  }
  for (int b = 0; b < e->nballots; b++) {
    for (int place = 0; place < m - 1; place++) {  // the last place earns nothing
      int c = e->rankings[b].items[place];
      points[c] += e->counts[b] * (m - 1 - place);
      av_grid_set(e->scores, c, BORDA, points[c]);
    }
  }
  AvInts everyone = {0};
  for (int c = 0; c < m; c++) {
    av_push(&everyone, c);
  }
  int winner = best(points, &everyone);
  av_grid_mark(e->scores, winner, BORDA, "done");
  return winner;
}

static int instant_runoff(Election *e) {
  AvInts remaining = {0};
  for (int c = 0; c < e->m; c++) {
    av_push(&remaining, c);
  }
  int round_number = 1;
  for (;;) {
    av_set(e->t, "runoff round", av_int(round_number));
    int *tally = first_choices(e, &remaining, RUNOFF);
    int leader = best(tally, &remaining);
    int votes = tally[leader];
    if (2 * votes > e->judges || remaining.len == 1) {
      av_grid_mark(e->scores, leader, RUNOFF, "done");
      av_notef(e->t, "Runoff round %d: %s has %d of %d first choices, a majority", round_number, e->names[leader],
               votes, e->judges);
      return leader;
    }
    int loser = remaining.items[0];
    for (int k = 0; k < remaining.len; k++) {
      const int c = remaining.items[k];
      // the fewest first choices; a tie removes the one listed last
      if (tally[c] <= tally[loser]) {
        loser = c;
      }
    }
    av_remove(&remaining, av_ints_index(&remaining, loser));
    av_grid_set_text(e->scores, loser, RUNOFF, av_format("out %d", round_number));
    av_grid_mark(e->scores, loser, RUNOFF, "rejected");
    for (int b = 0; b < e->nballots; b++) {
      mark_ballot(e, b, position(&e->rankings[b], loser), "rejected");
    }
    av_notef(e->t,
             "Runoff round %d: no majority, so %s, with the fewest first choices (%d), is removed and its ballots go "
             "to their next choice",
             round_number, e->names[loser], tally[loser]);
    round_number++;
  }
}

// Fill in the head-to-head table and return the candidate who beats every other, or -1.
static int condorcet(Election *e, AvGrid *pairwise) {
  int m = e->m;
  int *wins = AV_NEW(int, m);
  e->beaten = AV_NEW(bool, m);
  for (int a = 0; a < m; a++) {
    for (int b = 0; b < m; b++) {
      if (a == b) {
        av_grid_set_text(pairwise, a, b, "-");
        continue;
      }
      int prefer = 0;
      for (int k = 0; k < e->nballots; k++) {
        if (position(&e->rankings[k], a) < position(&e->rankings[k], b)) {
          prefer += e->counts[k];
        }
      }
      av_grid_set(pairwise, a, b, prefer);
      if (2 * prefer > e->judges) {
        av_grid_mark(pairwise, a, b, "done");
        wins[a]++;
        e->beaten[b] = true;
      }
    }
    av_grid_set(e->scores, a, PAIRWISE, wins[a]);
  }
  for (int a = 0; a < m; a++) {
    if (wins[a] == m - 1) {
      av_grid_mark(e->scores, a, PAIRWISE, "done");
      return a;
    }
  }
  return -1;
}

static void clear_ballot_marks(Election *e) {
  for (int k = 0; k < e->marked.len; k++) {
    av_grid_mark(e->ballots, e->marked.items[k].b, e->marked.items[k].place, "idle");
  }
  e->marked.len = 0;
}

// Find the plurality, Borda, instant-runoff and Condorcet winners (-1 for none). With a spoiler, first
// find the plurality winner as if that candidate had not stood.
static void elect(const char *const *names, int m, const int *counts, const AvInts *rankings, int nballots, int spoiler,
                  AvTracer *t) {
  const char *extra = NULL;
  if (spoiler >= 0) {
    extra = av_format("plurality without %s", names[spoiler]);
  }
  Election election;
  new_election(&election, names, m, counts, rankings, nballots, extra, t);
  AvInts everyone = {0};
  for (int c = 0; c < m; c++) {
    av_push(&everyone, c);
  }
  int before = -1;
  if (spoiler >= 0) {
    AvInts without = {0};
    for (int k = 0; k < everyone.len; k++) {
      if (everyone.items[k] != spoiler) {
        av_push(&without, everyone.items[k]);
      }
    }
    before = plurality_winner(&election, &without, PAIRWISE + 1);
    av_set(t, "plurality winner", av_str(names[before]));
    av_notef(t, "Without %s, plurality elects %s", names[spoiler], names[before]);
    clear_ballot_marks(&election);
  }
  int plurality = plurality_winner(&election, &everyone, PLURALITY);
  av_set(t, "plurality winner", av_str(names[plurality]));
  if (spoiler >= 0 && plurality != before) {
    av_notef(t,
             "With %s standing, plurality elects %s: a candidate who cannot win has changed the winner by splitting "
             "first choices",
             names[spoiler], names[plurality]);
  }
  clear_ballot_marks(&election);
  int borda_winner = borda(&election);
  av_set(t, "Borda winner", av_str(names[borda_winner]));
  int runoff = instant_runoff(&election);
  av_set(t, "runoff winner", av_str(names[runoff]));
  clear_ballot_marks(&election);
  AvGrid *pairwise = av_table(t, "head to head", names, m, names, m);
  int winner = condorcet(&election, pairwise);
  const char *summary = av_format("Plurality elects %s, the Borda count %s, instant runoff %s", names[plurality],
                                  names[borda_winner], names[runoff]);
  bool all_beaten = true;
  for (int c = 0; c < m; c++) {
    all_beaten = all_beaten && election.beaten[c];
  }
  if (winner >= 0) {
    av_set(t, "Condorcet winner", av_str(names[winner]));
    av_notef(t, "%s; %s beats every other candidate head to head", summary, names[winner]);
  } else if (all_beaten) {
    av_set(t, "Condorcet winner", av_str("none"));
    av_notef(t,
             "%s. Every candidate loses to some other head to head: the majorities form a cycle and there is no "
             "Condorcet winner",
             summary);
  } else {
    av_set(t, "Condorcet winner", av_str("none"));
    av_notef(t,
             "%s. No candidate beats every other head to head, since some pairs tie, so there is no Condorcet winner",
             summary);
  }
}

static int index_of(const char *const *names, int m, const char *name) {
  int k = 0;
  while (k < m && strcmp(names[k], name) != 0) {
    k++;
  }
  return k;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Counted");
  av_legend(t, "done", "Wins");
  av_legend(t, "rejected", "Eliminated");
  const AvJson *candidates = av_get(input, "candidates");
  const int m = av_len(candidates);
  const char **names = av_as_strs(candidates);
  const AvJson *ballots = av_get(input, "ballots");
  const int nballots = av_len(ballots);
  int *counts = AV_NEW(int, nballots + 1);
  AvInts *rankings = AV_NEW(AvInts, nballots + 1);
  for (int b = 0; b < nballots; b++) {
    const AvJson *ballot = av_at(ballots, b);
    counts[b] = (int)av_get_int(ballot, "count");
    for (const char *ch = av_get_str(ballot, "ranking"); *ch != '\0'; ch++) {
      av_push(&rankings[b], index_of(names, m, av_format("%c", *ch)));
    }
  }
  int spoiler = av_has(input, "spoiler") ? index_of(names, m, av_get_str(input, "spoiler")) : -1;
  elect(names, m, counts, rankings, nballots, spoiler, t);
}

ALGOVIZ_TOPIC("agents/voting-rules", run);
