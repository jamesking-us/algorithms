// Expectimax: the value of a game tree in which some moves are made by chance, not by an opponent.
#include <string.h>

#include "algoviz/topic.h"

static const double INFINITY_SCORE = 1000000.0;  // beyond any score in a tree

// The positions of a game tree, numbered in the order they are drawn: each parent before its children.
//
// `levels` says who moves at each depth: "max", "min" or "chance". Below the last level are the
// leaves, which hold the scores the game can end with.
typedef struct {
  AvStrs kind;    // who moves at each position; "leaf" where the game ends
  AvInts score;   // the score at each leaf (0 elsewhere)
  AV_VEC(AvInts) moves;  // the positions one move away, in input order
  const char *const *levels;
  int level_count;
  AvReals x;  // where each position is drawn
  AvReals y;
  int leaves;
} GameTree;

static int add(GameTree *game, const AvJson *tree, int depth) {
  const int position = game->kind.len;
  const int last = game->level_count;
  av_push(&game->kind, depth == last ? "leaf" : game->levels[depth]);
  av_push(&game->score, depth == last ? (int)av_as_int(tree) : 0);
  av_push(&game->moves, (AvInts){0});
  av_push(&game->x, 0.0);
  av_push(&game->y, 0.08 + 0.84 * depth / last);
  if (depth == last) {
    game->x.items[position] = game->leaves;  // leaves side by side; rescaled once all are counted
    game->leaves++;
    return position;
  }
  for (int k = 0; k < av_len(tree); k++) {
    const int move = add(game, av_at(tree, k), depth + 1);
    av_push(&game->moves.items[position], move);
  }
  // A parent sits midway over its first and last child.
  const AvInts *children = &game->moves.items[position];
  game->x.items[position] = (game->x.items[children->items[0]] + game->x.items[av_last(children)]) / 2.0;
  return position;
}

static GameTree game_tree(const AvJson *tree, const char *const *levels, int level_count) {
  GameTree game = {{0}, {0}, {0}, levels, level_count, {0}, {0}, 0};
  add(&game, tree, 0);
  return game;
}

// The tree in the standard graph shape. Leaves are labelled with their scores, the others with who moves.
static AvJson *drawing(const GameTree *game) {
  AvJson *nodes = av_json_array();
  AvJson *edges = av_json_array();
  for (int position = 0; position < game->kind.len; position++) {
    const double x = 0.05 + 0.9 * (game->x.items[position] + 0.5) / game->leaves;
    const char *label = strcmp(game->kind.items[position], "leaf") == 0 ? av_format("%d", game->score.items[position])
                                                                        : game->kind.items[position];
    AvJson *node = av_json_push(nodes, av_json(av_json_object()));
    av_json_put(node, "label", av_str(label));
    av_json_put(node, "x", av_real(x));
    av_json_put(node, "y", av_real(game->y.items[position]));
    const AvInts *moves = &game->moves.items[position];
    for (int k = 0; k < moves->len; k++) {
      AvJson *edge = av_json_push(edges, av_json(av_json_array()));
      av_json_push(edge, av_int(position));
      av_json_push(edge, av_int(moves->items[k]));
    }
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  av_json_put(spec, "nodes", av_json(nodes));
  av_json_put(spec, "edges", av_json(edges));
  return spec;
}

// A value rounded to two decimals, without trailing zeros: 5.5, 4.33, 6.
static const char *shown(double value) {
  const int hundredths = value < 0 ? (int)(-value * 100.0 + 0.5) : (int)(value * 100.0 + 0.5);
  const char *sign = value < 0 && hundredths > 0 ? "-" : "";
  const int whole = hundredths / 100;
  const int rest = hundredths % 100;
  if (rest == 0) {
    return av_format("%s%d", sign, whole);
  }
  if (rest % 10 == 0) {
    return av_format("%s%d.%d", sign, whole, rest / 10);
  }
  return av_format("%s%d.%d%d", sign, whole, rest / 10, rest % 10);
}

typedef struct {
  int *best;  // the move chosen at each max or min position
  const GameTree *game;
  AvGraph *graph;
  AvGrid *table;  // the value of each move at the root, filled in as it is found
} Expectimax;

// The score expected from here when Max and Min choose their best moves and chance moves are fair dice.
static double expectimax_value(Expectimax *e, int position) {
  av_graph_mark_node(e->graph, position, "active");
  const char *kind = e->game->kind.items[position];
  double value;
  if (strcmp(kind, "leaf") == 0) {
    value = e->game->score.items[position];
  } else if (strcmp(kind, "chance") == 0) {
    double total = 0.0;
    for (int k = 0; k < av_graph_degree(e->graph, position); k++) {
      const int outcome = av_graph_neighbor(e->graph, position, k);
      total += expectimax_value(e, outcome);
    }
    // Every outcome is equally likely, so the expected score is the average.
    value = total / (double)e->game->moves.items[position].len;
  } else {
    const bool max = strcmp(kind, "max") == 0;
    value = max ? -INFINITY_SCORE : INFINITY_SCORE;
    for (int k = 0; k < av_graph_degree(e->graph, position); k++) {
      const int move = av_graph_neighbor(e->graph, position, k);
      const double reply = expectimax_value(e, move);
      if (position == 0) {
        av_grid_set_real(e->table, k, 0, reply);
      }
      if (max ? reply > value : reply < value) {
        value = reply;
        e->best[position] = k;
      }
    }
  }
  if (strcmp(kind, "leaf") != 0) {
    av_graph_set_value(e->graph, position, value);
  }
  av_graph_mark_node(e->graph, position, "visited");
  return value;
}

// Minimax on the same tree: every chance move is assumed to go as badly for Max as it can.
static double worst_case(const GameTree *game, int position) {
  const char *kind = game->kind.items[position];
  if (strcmp(kind, "leaf") == 0) {
    return game->score.items[position];
  }
  const bool max = strcmp(kind, "max") == 0;
  double value = !max ? INFINITY_SCORE : -INFINITY_SCORE;
  const AvInts *moves = &game->moves.items[position];
  for (int k = 0; k < moves->len; k++) {
    const double reply = worst_case(game, moves->items[k]);
    if (max ? reply > value : reply < value) {
      value = reply;
    }
  }
  return value;
}

static const char *chance_label(int outcomes) { return av_format("1/%d", outcomes); }

// Evaluate the tree with Max to move at the root, by expectimax and, for comparison, by minimax.
static void solve(const AvJson *tree, const char *const *levels, int level_count, AvTracer *t) {
  const GameTree game = game_tree(tree, levels, level_count);
  AvGraph *graph = av_graph(t, "tree", drawing(&game), NULL);
  for (int position = 0; position < game.kind.len; position++) {
    if (strcmp(game.kind.items[position], "chance") == 0) {
      const AvInts *outcomes = &game.moves.items[position];
      for (int k = 0; k < outcomes->len; k++) {
        av_graph_label_edge(graph, position, outcomes->items[k], chance_label(outcomes->len));
      }
    }
  }
  const AvInts *root_moves = &game.moves.items[0];
  const char **labels = AV_NEW(const char *, root_moves->len);
  for (int k = 0; k < root_moves->len; k++) {
    labels[k] = av_format("move %d", k + 1);
  }
  static const char *const columns[] = {"expectimax", "minimax"};
  AvGrid *table = av_table(t, "root moves", labels, root_moves->len, columns, 2);

  Expectimax search = {AV_NEW(int, game.kind.len), &game, graph, table};
  for (int position = 0; position < game.kind.len; position++) {
    search.best[position] = -1;
  }
  const double expected = expectimax_value(&search, 0);
  const int choice = search.best[0];

  // The same tree under minimax: the chance outcomes are treated as an opponent's choices.
  int cautious = 0;
  double sure = -INFINITY_SCORE;
  for (int k = 0; k < root_moves->len; k++) {
    const double guaranteed = worst_case(&game, root_moves->items[k]);
    av_grid_set_real(table, k, 1, guaranteed);
    if (guaranteed > sure) {
      sure = guaranteed;
      cautious = k;
    }
  }

  av_grid_mark(table, choice, 0, "path");
  av_grid_mark(table, cautious, 1, "path");
  av_graph_mark_node(graph, 0, "path");
  av_graph_mark_edge(graph, 0, root_moves->items[choice], "path");
  av_graph_mark_node(graph, root_moves->items[choice], "path");
  if (choice == cautious) {
    av_note(t, av_format("Both agree on move %d: it has the best average, %s, and the best guaranteed score, %s",
                         choice + 1, shown(expected), shown(sure)));
  } else {
    av_note(t, av_format("Expectimax plays move %d for an average of %s. Minimax, which expects the worst from every "
                         "roll, would play move %d for a sure %s",
                         choice + 1, shown(expected), cautious + 1, shown(sure)));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *levels_json = av_get(input, "levels");
  const char **levels = AV_NEW(const char *, av_len(levels_json));
  for (int k = 0; k < av_len(levels_json); k++) {
    levels[k] = av_at_str(levels_json, k);
  }
  solve(av_get(input, "tree"), levels, av_len(levels_json), t);
}

ALGOVIZ_TOPIC("game-search/expectimax", run);
