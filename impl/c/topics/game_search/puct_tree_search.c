// Tree search with a policy prior (PUCT): Monte Carlo tree search in which every move comes with a prior
// probability, and the rule that picks which move to look at next weighs that prior against what the search
// has found so far. The priors here are given in the input; in a real system a policy network supplies them.
#include "algoviz/topic.h"

// Newton's method, written out so that every language computes the same digits: start above the root and
// step down until the steps stop getting smaller.
static double square_root(double x) {
  if (x <= 0.0) {
    return 0.0;
  }
  double root = x > 1.0 ? x : 1.0;
  while (true) {
    const double closer = 0.5 * (root + x / root);
    if (closer >= root) {
      return root;
    }
    root = closer;
  }
}

// A number between 0 and 1 to two decimal places.
static const char *two_places(double value) {
  const int hundredths = (int)(value * 100.0 + 0.5);
  return av_format("%d.%d%d", hundredths / 100, hundredths / 10 % 10, hundredths % 10);
}

// A puzzle as a tree of moves. Node 0 is the start. Every other node is the position after one more move
// and carries the prior probability of that move; a node with no moves is a finished line and carries its
// score, between 0 and 1.
typedef struct {
  int count;
  int *parent;
  const char **name;
  double *prior;
  double *score;
  AvInts *moves;
} Puzzle;

static Puzzle new_puzzle(const AvJson *nodes) {
  const int count = av_len(nodes);
  Puzzle p = {count, AV_NEW(int, count), AV_NEW(const char *, count), AV_NEW(double, count), AV_NEW(double, count),
              AV_NEW(AvInts, count)};
  for (int k = 0; k < count; k++) {
    const AvJson *node = av_at(nodes, k);
    p.parent[k] = (int)av_get_int(node, "parent");
    p.name[k] = av_get_str(node, "move");
    p.prior[k] = av_get_real(node, "prior");
    p.score[k] = av_get_real(node, "score");
  }
  for (int node = 1; node < count; node++) {
    av_push(&p.moves[p.parent[node]], node);
  }
  return p;
}

// The best score reachable from a node, and in *line the moves that reach it, by trying every line.
static double best_line(const Puzzle *p, int node, AvInts *line) {
  line->len = 0;
  if (p->moves[node].len == 0) {
    return p->score[node];
  }
  double best_score = -1.0;
  for (int k = 0; k < p->moves[node].len; k++) {
    const int move = p->moves[node].items[k];
    AvInts rest = {0};
    const double reached = best_line(p, move, &rest);
    if (reached > best_score) {
      best_score = reached;
      line->len = 0;
      av_push(line, move);
      for (int i = 0; i < rest.len; i++) av_push(line, rest.items[i]);
    }
  }
  return best_score;
}

// The search tree: for every position reached so far, how often it was visited and what the simulations
// through it scored in total.
typedef struct {
  const Puzzle *puzzle;
  double exploration;
  AvPrng *prng;
  AvTracer *t;
  int *visits;
  double *total;
  bool *expanded;
  bool *changed;  // visited since its note was last written
  AvNodes *tree;
  AvNode **view;
} PuctSearch;

static PuctSearch new_search(const Puzzle *puzzle, double exploration, AvPrng *prng, AvTracer *t) {
  const int n = puzzle->count;
  PuctSearch s = {puzzle, exploration, prng, t, AV_NEW(int, n), AV_NEW(double, n), AV_NEW(bool, n), AV_NEW(bool, n),
                  NULL, AV_NEW(AvNode *, n)};
  s.tree = av_nodes(t, "tree", "tree");
  s.view[0] = av_nodes_create_label(s.tree, 0, "start");
  return s;
}

// The average score of the simulations through a node; 0 for a node not visited yet.
static double mean(const PuctSearch *s, int node) {
  return s->visits[node] > 0 ? s->total[node] / s->visits[node] : 0.0;
}

// What the search knows about a move plus what it is still owed: the mean so far, and a bonus that is
// proportional to the prior and shrinks each time the move is visited.
static double puct(const PuctSearch *s, int node) {
  const int parent = s->puzzle->parent[node];
  const double bonus = s->puzzle->prior[node] * square_root((double)s->visits[parent]) / (1 + s->visits[node]);
  return mean(s, node) + s->exploration * bonus;
}

// Walk down from the start by the highest PUCT score until a position not expanded yet, or a finished
// line. Returns the positions passed through.
static AvInts select_path(PuctSearch *s) {
  const Puzzle *puzzle = s->puzzle;
  int node = 0;
  AvInts path = {0};
  av_push(&path, 0);
  while (s->expanded[node] && puzzle->moves[node].len > 0) {
    const AvInts *moves = &puzzle->moves[node];
    int best = moves->items[0];
    double best_score = 0.0;
    for (int k = 0; k < moves->len; k++) {
      const int move = moves->items[k];
      const double score = puct(s, move);
      av_set(s->t, av_format("PUCT of %s", puzzle->name[move]), av_real((int)(score * 100.0 + 0.5) / 100.0));
      if (move == moves->items[0] || score > best_score) {
        best = move;
        best_score = score;
      }
    }
    for (int k = 0; k < moves->len; k++) {
      av_set(s->t, av_format("PUCT of %s", puzzle->name[moves->items[k]]), av_null());
    }
    node = best;
    av_node_mark(s->view[node], "active");
    av_push(&path, node);
  }
  return path;
}

// Add a child for every move from the position, each labelled with its prior.
static void expand(PuctSearch *s, int node) {
  const Puzzle *puzzle = s->puzzle;
  const AvInts *moves = &puzzle->moves[node];
  for (int k = 0; k < moves->len; k++) {
    const int move = moves->items[k];
    const char *label = av_format("%s %d%%", puzzle->name[move], (int)(puzzle->prior[move] * 100.0 + 0.5));
    s->view[move] = av_nodes_create_label(s->tree, 0, label);
    av_node_set_child(s->view[node], av_format("%d", k), s->view[move]);
  }
  s->expanded[node] = true;
}

// Finish the line from a position with random moves and return its score.
static double playout(PuctSearch *s, int node) {
  const Puzzle *puzzle = s->puzzle;
  if (puzzle->moves[node].len == 0) {
    av_notef(s->t, "%s is a finished line: it scores %s", puzzle->name[node], two_places(puzzle->score[node]));
    return puzzle->score[node];
  }
  const char *story = av_format("A random playout from %s:", puzzle->name[node]);
  while (puzzle->moves[node].len > 0) {
    const AvInts *moves = &puzzle->moves[node];
    node = moves->items[av_prng_next_int(s->prng, moves->len)];
    story = av_format("%s %s", story, puzzle->name[node]);
  }
  av_notef(s->t, "%s, which scores %s", story, two_places(puzzle->score[node]));
  return puzzle->score[node];
}

// Count the simulation, and add its score, in every position on the way down.
static void back_up(PuctSearch *s, const AvInts *path, double value) {
  for (int k = 0; k < path->len; k++) {
    const int node = path->items[k];
    s->visits[node]++;
    s->total[node] += value;
    s->changed[node] = true;
  }
}

// Write visits and mean score beside every node that has been visited since the last time.
// A finished line scores the same every time, so only its visits are written.
static void write_notes(PuctSearch *s) {
  for (int node = 0; node < s->puzzle->count; node++) {
    if (s->changed[node]) {
      s->changed[node] = false;
      if (s->puzzle->moves[node].len > 0) {
        av_node_note(s->view[node], av_format("%dx %s", s->visits[node], two_places(mean(s, node))));
      } else {
        av_node_note(s->view[node], av_format("%dx", s->visits[node]));
      }
    }
  }
}

// Run the simulations and return the first move visited most. The first `shown` are recorded in full;
// after that only new nodes are, and the counts are brought up to date every `report_every`.
static int search(PuctSearch *s, int simulations, int shown, int report_every) {
  AvTracer *t = s->t;
  for (int simulation = 1; simulation <= simulations; simulation++) {
    const bool reported = simulation <= shown || simulation % report_every == 0 || simulation == simulations;
    if (reported) {
      av_set(t, "simulation", av_int(simulation));
    }
    if (simulation > shown) {
      av_pause(t);
    }
    const AvInts path = select_path(s);
    const int leaf = av_last(&path);
    av_resume(t);  // a node must never be added unseen
    if (s->puzzle->moves[leaf].len > 0 && !s->expanded[leaf]) {
      expand(s, leaf);
    }
    if (simulation > shown) {
      av_pause(t);
    }
    const double value = playout(s, leaf);
    av_resume(t);
    back_up(s, &path, value);
    if (simulation <= shown) {
      for (int k = 0; k < path.len; k++) {
        if (path.items[k] != 0) {
          av_node_mark(s->view[path.items[k]], "idle");
        }
      }
    }
    if (reported) {
      write_notes(s);
    }
    if (simulation == shown && simulation < simulations) {
      av_notef(t, "Later simulations repeat these steps. From here on only new nodes are shown as they appear, and "
                  "the counts are brought up to date every %d simulations",
               report_every);
    }
  }
  const AvInts *moves = &s->puzzle->moves[0];
  int chosen = moves->items[0];
  for (int k = 0; k < moves->len; k++) {
    if (s->visits[moves->items[k]] > s->visits[chosen]) {
      chosen = moves->items[k];
    }
  }
  return chosen;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "The path of this simulation");
  av_legend(t, "path", "Chosen move");
  av_legend(t, "target", "Best line");
  const Puzzle puzzle = new_puzzle(av_get(input, "nodes"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  PuctSearch puct_search = new_search(&puzzle, av_get_real(input, "exploration"), &prng, t);
  const int simulations = (int)av_get_int(input, "simulations");
  const int chosen =
      search(&puct_search, simulations, (int)av_get_int(input, "shown"), (int)av_get_int(input, "report_every"));
  av_node_mark(puct_search.view[chosen], "path");
  AvInts line = {0};
  const double best_score = best_line(&puzzle, 0, &line);
  const char *names = "";
  for (int k = 0; k < line.len; k++) {
    const int node = line.items[k];
    if (puct_search.view[node] != NULL && node != chosen) {
      av_node_mark(puct_search.view[node], "target");
    }
    names = av_format("%s%s%s", names, names[0] == '\0' ? "" : " ", puzzle.name[node]);
  }
  const char *verdict =
      line.items[0] == chosen ? "The search found its first move" : "The search chose a different first move";
  av_notef(t,
           "The search chooses %s, visited %d times in %d simulations. Trying every line shows the best is %s, which "
           "scores %s. %s",
           puzzle.name[chosen], puct_search.visits[chosen], simulations, names, two_places(best_score), verdict);
}

ALGOVIZ_TOPIC("game-search/puct-tree-search", run);
