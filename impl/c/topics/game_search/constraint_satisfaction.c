// Constraint satisfaction: colour a map by backtracking, pruning with forward checking or AC-3.
#include "algoviz/topic.h"

// A (region, colour) pair one choice rules out, or an arc (x, y) waiting to be checked.
typedef struct {
  int first;
  int second;
} Pair;

// The (region, colour) pairs one choice rules out.
typedef AV_VEC(Pair) Removed;

static const char **region_names(const AvGraph *borders) {
  const char **names = AV_NEW(const char *, av_graph_size(borders));
  for (int region = 0; region < av_graph_size(borders); region++) {
    names[region] = av_graph_label(borders, region);
  }
  return names;
}

static const char **colour_numbers(int colours) {
  const char **numbers = AV_NEW(const char *, colours);
  for (int c = 0; c < colours; c++) {
    numbers[c] = av_format("%d", c + 1);
  }
  return numbers;
}

// Give every region one of the colours so that no two regions that share a border match.
typedef struct {
  AvTracer *t;
  AvGraph *borders;
  int colours;  // how many colours there are; on screen they are numbered from 1
  bool mrv;     // choose the region with the fewest colours left, not the first uncoloured one
  bool ac3;     // after each choice run AC-3, not just forward checking
  AvInts *neighbours;
  int *colour;  // the colour given to each region, or -1
  int regions;  // how many regions there are
  // allowed[region][c]: can the region still take colour c, given the regions coloured so far?
  bool **allowed;
  AvGrid *domains;
  int backtracks;  // how many choices have been undone
} MapColouring;

static MapColouring map_colouring_new(AvGraph *borders, int colours, bool mrv, bool ac3, AvTracer *t) {
  const int n = av_graph_size(borders);
  MapColouring m = {t, borders, colours, mrv, ac3, AV_NEW(AvInts, n), AV_NEW(int, n), n, AV_NEW(bool *, n), NULL, 0};
  for (int region = 0; region < n; region++) {
    m.colour[region] = -1;
    m.allowed[region] = AV_NEW(bool, colours);
    for (int c = 0; c < colours; c++) {
      m.allowed[region][c] = true;
    }
  }
  m.domains = av_table(t, "domains", region_names(borders), n, colour_numbers(colours), colours);
  for (int k = 0; k < av_graph_edge_count(borders); k++) {
    const AvEdge edge = av_graph_edge(borders, k);
    av_push(&m.neighbours[edge.u], edge.v);
    av_push(&m.neighbours[edge.v], edge.u);
  }
  av_set(t, "backtracks", av_int(0));
  return m;
}

// How many colours the region can still take.
static int count(const MapColouring *m, int region) {
  int total = 0;
  for (int c = 0; c < m->colours; c++) {
    if (m->allowed[region][c]) {
      total++;
    }
  }
  return total;
}

// The next region to colour, or -1 if none is left.
static int choose(const MapColouring *m) {
  int best = -1;
  for (int region = 0; region < m->regions; region++) {
    if (m->colour[region] != -1) {
      continue;
    }
    if (best == -1 || (m->mrv && count(m, region) < count(m, best))) {
      best = region;
    }
  }
  return best;
}

// Rule colour c out for a region. Return false if that leaves it with no colour at all.
static bool remove_colour(MapColouring *m, int region, int c, Removed *removed) {
  m->allowed[region][c] = false;
  av_grid_mark(m->domains, region, c, "rejected");
  av_push(removed, (Pair){region, c});
  if (count(m, region) > 0) {
    return true;
  }
  av_note(m->t, av_format("%s has no colour left: this choice cannot be completed", av_graph_label(m->borders, region)));
  return false;
}

// Take the region's colour away from its uncoloured neighbours.
static bool forward_check(MapColouring *m, int region, Removed *removed) {
  const int c = m->colour[region];
  for (int k = 0; k < m->neighbours[region].len; k++) {
    const int other = m->neighbours[region].items[k];
    if (m->colour[other] != -1 || !m->allowed[other][c]) {
      continue;
    }
    av_graph_inspect(m->borders, region, other);
    if (!remove_colour(m, other, c, removed)) {
      return false;
    }
  }
  return true;
}

// The one colour the region can have, or -1 if it still has a choice.
static int only_colour(const MapColouring *m, int region) {
  if (m->colour[region] != -1) {
    return m->colour[region];
  }
  if (count(m, region) != 1) {
    return -1;
  }
  int c = 0;
  while (!m->allowed[region][c]) {
    c++;
  }
  return c;
}

// AC-3: keep taking away colours that a neighbour's only remaining colour rules out.
static bool arc_consistency(MapColouring *m, int region, Removed *removed) {
  // An arc (x, y) waits to be checked: does every colour of x leave y something to take?
  AV_VEC(Pair) queue = {0};
  int head = 0;
  for (int k = 0; k < m->neighbours[region].len; k++) {
    const int other = m->neighbours[region].items[k];
    if (m->colour[other] == -1) {
      av_push(&queue, (Pair){other, region});
    }
  }
  while (head < queue.len) {
    const int x = queue.items[head].first;
    const int y = queue.items[head].second;
    head++;
    const int c = only_colour(m, y);
    if (c == -1 || !m->allowed[x][c]) {
      continue;  // y has a choice, or x cannot be c anyway: the arc is consistent
    }
    av_graph_inspect(m->borders, y, x);
    if (!remove_colour(m, x, c, removed)) {
      return false;
    }
    if (count(m, x) == 1) {
      const int last = only_colour(m, x) + 1;
      av_note(m->t, av_format("%s can only take colour %d now: its other neighbours must check again",
                              av_graph_label(m->borders, x), last));
    }
    for (int k = 0; k < m->neighbours[x].len; k++) {
      const int z = m->neighbours[x].items[k];
      if (z != y && m->colour[z] == -1) {
        av_push(&queue, (Pair){z, x});  // x has fewer colours now: its other neighbours must look again
      }
    }
  }
  return true;
}

// Rule out what the region's new colour makes impossible. False if some region is left with no colour.
static bool propagate(MapColouring *m, int region, Removed *removed) {
  if (m->ac3) {
    return arc_consistency(m, region, removed);
  }
  return forward_check(m, region, removed);
}

// Colour one more region and then all the others. Return false if that cannot be done.
static bool assign(MapColouring *m) {
  const int region = choose(m);
  if (region == -1) {
    return true;  // every region has its colour
  }
  av_enter_with(m->t, "assign", {"region", av_str(av_graph_label(m->borders, region))});
  av_graph_mark_node(m->borders, region, "active");
  for (int c = 0; c < m->colours; c++) {
    if (!m->allowed[region][c]) {
      continue;
    }
    m->colour[region] = c;
    av_grid_mark(m->domains, region, c, "done");
    av_graph_set_value(m->borders, region, c + 1);
    av_graph_mark_node(m->borders, region, "done");
    Removed removed = {0};  // the (region, colour) pairs this choice rules out
    if (propagate(m, region, &removed) && assign(m)) {
      av_exit(m->t);
      return true;
    }
    // Backtrack: give back what the choice ruled out, and rule the choice itself out.
    for (int k = removed.len - 1; k >= 0; k--) {
      m->allowed[removed.items[k].first][removed.items[k].second] = true;
      av_grid_mark(m->domains, removed.items[k].first, removed.items[k].second, "idle");
    }
    m->colour[region] = -1;
    av_grid_mark(m->domains, region, c, "rejected");
    av_graph_clear_value(m->borders, region);
    av_graph_mark_node(m->borders, region, "active");
    m->backtracks++;
    av_set(m->t, "backtracks", av_int(m->backtracks));
  }
  for (int c = 0; c < m->colours; c++) {
    if (m->allowed[region][c]) {
      av_grid_mark(m->domains, region, c, "idle");  // the row is exhausted: wipe it before going back up
    }
  }
  av_graph_mark_node(m->borders, region, "idle");
  av_exit(m->t);
  return false;
}

// Return the colour of every region, or NULL if the map cannot be coloured.
static int *solve(MapColouring *m) {
  if (assign(m)) {
    av_note(m->t, "Every region has a colour, and no border has the same colour on both sides");
    return m->colour;
  }
  av_note(m->t, av_format("Every choice has been tried: %d colours are not enough for this map", m->colours));
  return NULL;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *borders = av_graph(t, "map", av_get(input, "map"), NULL);
  MapColouring problem = map_colouring_new(borders, (int)av_get_int(input, "colours"), av_get_bool(input, "mrv"),
                                           av_get_bool(input, "ac3"), t);
  solve(&problem);
}

ALGOVIZ_TOPIC("game-search/constraint-satisfaction", run);
