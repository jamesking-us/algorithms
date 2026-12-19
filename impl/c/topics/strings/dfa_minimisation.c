// DFA minimisation by Moore's partition refinement: split the states into blocks until no letter can tell two states of a block apart.
#include "algoviz/topic.h"

// An arrow from u to v with its letters.
typedef struct {
  int u;
  int v;
  const char *letters;
} Arrow;

// The letters of each arrow, in the order the arrows first appear.
typedef AV_VEC(Arrow) Arrows;

static void add_letter(Arrows *arrows, int u, int v, char letter) {
  for (int k = 0; k < arrows->len; k++) {
    if (arrows->items[k].u == u && arrows->items[k].v == v) {
      arrows->items[k].letters = av_format("%s%c", arrows->items[k].letters, letter);
      return;
    }
  }
  av_push(arrows, (Arrow){u, v, av_format("%c", letter)});
}

// Where a state is drawn: the x and y of the input, as given.
typedef struct {
  const AvJson *x;
  const AvJson *y;
} Place;

// A directed graph in the standard shape. Arrows from a state to itself go in its label instead,
// since the drawing cannot show them.
static AvJson *drawing(const char *const *labels, int n, const Place *places, const Arrows *arrows) {
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  for (int s = 0; s < n; s++) {
    const char *loop = "";
    for (int k = 0; k < arrows->len; k++) {
      if (arrows->items[k].u == s && arrows->items[k].v == s) loop = arrows->items[k].letters;
    }
    const char *label = loop[0] == '\0' ? labels[s] : av_format("%s ↺%s", labels[s], loop);
    AvJson *node = av_json_object();
    av_json_put(node, "label", av_str(label));
    av_json_put(node, "x", av_json(places[s].x));
    av_json_put(node, "y", av_json(places[s].y));
    av_json_push(nodes, av_json(node));
  }
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int k = 0; k < arrows->len; k++) {
    if (arrows->items[k].u != arrows->items[k].v) {
      av_json_push(edges, av_int_list(((int[]){arrows->items[k].u, arrows->items[k].v}), 2));
    }
  }
  return spec;
}

static void label_arrows(AvGraph *graph, const Arrows *arrows) {
  for (int k = 0; k < arrows->len; k++) {
    if (arrows->items[k].u != arrows->items[k].v) {
      const char *shown = "";
      for (const char *p = arrows->items[k].letters; *p != '\0'; p++) {
        shown = av_format("%s%s%c", shown, shown[0] != '\0' ? "," : "", *p);
      }
      av_graph_label_edge(graph, arrows->items[k].u, arrows->items[k].v, shown);
    }
  }
}

typedef AV_VEC(AvInts) Signatures;

// The number of a block by its signature, made if the signature has not been seen before.
static int number_of(Signatures *number, const AvInts *signature) {
  for (int k = 0; k < number->len; k++) {
    const AvInts *other = &number->items[k];
    if (other->len == signature->len &&
        memcmp(other->items, signature->items, sizeof(int) * (size_t)signature->len) == 0) {
      return k;
    }
  }
  av_push(number, av_ints_copy(signature));
  return number->len - 1;
}

// A complete DFA: from every state, one transition on every letter. State 0 is the start.
typedef struct {
  AvTracer *t;
  int n;
  Place *places;
  bool *accepting;
  char alphabet[257];
  int **delta;
  AvGraph *graph;
  AvGrid *table;
  AvInts reachable;
} Minimiser;

static int letters(const Minimiser *m) { return (int)strlen(m->alphabet); }

static int index_of(const Minimiser *m, char letter) { return (int)(strchr(m->alphabet, letter) - m->alphabet); }

static void init_minimiser(Minimiser *m, const AvJson *input, AvTracer *t) {
  *m = (Minimiser){.t = t};
  const AvJson *node_list = av_get(input, "nodes");
  int n = av_len(node_list);
  m->n = n;
  m->places = AV_NEW(Place, n);
  for (int s = 0; s < n; s++) m->places[s] = (Place){av_at(av_at(node_list, s), 0), av_at(av_at(node_list, s), 1)};
  m->accepting = AV_NEW(bool, n);
  const AvJson *accept = av_get(input, "accept");
  for (int k = 0; k < av_len(accept); k++) m->accepting[av_at_int(accept, k)] = true;
  bool letters_seen[256] = {false};
  const AvJson *edge_list = av_get(input, "edges");
  for (int k = 0; k < av_len(edge_list); k++) {
    for (const char *p = av_at_str(av_at(edge_list, k), 2); *p != '\0'; p++) letters_seen[(unsigned char)*p] = true;
  }
  int count = 0;
  for (int c = 1; c < 256; c++) {
    if (letters_seen[c]) m->alphabet[count++] = (char)c;
  }
  m->alphabet[count] = '\0';
  m->delta = AV_NEW(int *, n);  // delta[s][c]: where letter c leads from s
  for (int s = 0; s < n; s++) m->delta[s] = AV_NEW(int, count);
  Arrows arrows = {0};
  for (int k = 0; k < av_len(edge_list); k++) {
    const AvJson *edge = av_at(edge_list, k);
    int u = (int)av_at_int(edge, 0);
    int v = (int)av_at_int(edge, 1);
    for (const char *p = av_at_str(edge, 2); *p != '\0'; p++) {
      add_letter(&arrows, u, v, *p);
      m->delta[u][index_of(m, *p)] = v;
    }
  }
  const char **labels = AV_NEW(const char *, n);
  for (int s = 0; s < n; s++) labels[s] = av_format("%d", s);
  m->graph = av_graph(t, "dfa", drawing(labels, n, m->places, &arrows), NULL);
  label_arrows(m->graph, &arrows);
  for (int s = 0; s < n; s++) {
    if (m->accepting[s]) av_graph_mark_node(m->graph, s, "target");
  }
  const char **columns = AV_NEW(const char *, count + 1);
  columns[0] = "block";
  for (int c = 0; c < count; c++) columns[1 + c] = av_format("%c", m->alphabet[c]);
  m->table = av_table(t, "blocks", labels, n, columns, count + 1);
}

static int compare_ints(const void *a, const void *b) {
  int x = *(const int *)a;
  int y = *(const int *)b;
  return x < y ? -1 : x > y;
}

// Only states that some input can reach matter: walk the transitions from the start.
static void find_reachable(Minimiser *m) {
  int n = m->n;
  bool *seen = AV_NEW(bool, n);
  seen[0] = true;
  m->reachable = (AvInts){0};
  av_push(&m->reachable, 0);
  for (int head = 0; head < m->reachable.len; head++) {
    int s = m->reachable.items[head];
    for (int c = 0; c < letters(m); c++) {
      int v = m->delta[s][c];
      av_graph_inspect(m->graph, s, v);
      if (!seen[v]) {
        seen[v] = true;
        av_push(&m->reachable, v);
      }
    }
  }
  av_sort(m->reachable.items, m->reachable.len, sizeof(int), compare_ints);
  for (int s = 0; s < n; s++) {
    if (!seen[s]) av_graph_mark_node(m->graph, s, "rejected");
  }
}

// Moore's algorithm. Returns the number of blocks in the final partition.
static int refine(Minimiser *m) {
  // Round 0: accepting states and the rest. Blocks are numbered in order of their first state.
  Signatures number = {0};
  AvInts signature = {0};
  for (int k = 0; k < m->reachable.len; k++) {
    int s = m->reachable.items[k];
    signature.len = 0;
    av_push(&signature, m->accepting[s] ? 1 : 0);
    int block = number_of(&number, &signature);
    av_grid_set(m->table, s, 0, block);
    av_graph_set_value(m->graph, s, block);
  }
  int count = number.len;
  av_set(m->t, "blocks", av_int(count));
  int rounds = 0;
  while (true) {
    rounds++;
    av_set(m->t, "round", av_int(rounds));
    // Where does each letter lead, block by block?
    for (int k = 0; k < m->reachable.len; k++) {
      int s = m->reachable.items[k];
      for (int c = 0; c < letters(m); c++) {
        int v = m->delta[s][c];
        av_graph_inspect(m->graph, s, v);
        int block = av_grid_get(m->table, v, 0);
        av_grid_set(m->table, s, 1 + c, block);
      }
    }
    // States stay together only if they agree on their own block and on every letter's.
    number.len = 0;
    for (int k = 0; k < m->reachable.len; k++) {
      int s = m->reachable.items[k];
      signature.len = 0;
      for (int col = 0; col < 1 + letters(m); col++) {
        int value = av_grid_get(m->table, s, col);
        av_push(&signature, value);
      }
      int block = number_of(&number, &signature);
      av_grid_set(m->table, s, 0, block);
      av_graph_set_value(m->graph, s, block);
    }
    int now = number.len;
    if (now == count) {
      av_notef(m->t, "Round %d split no block: the %d blocks are final", rounds, count);
      return count;
    }
    av_notef(m->t, "Round %d split %d blocks into %d", rounds, count, now);
    count = now;
    av_set(m->t, "blocks", av_int(count));
  }
}

// One state per block, placed where its first state is, with the transitions of that state.
static void build_minimal(Minimiser *m, int count) {
  int *first = AV_NEW(int, count);
  const char **members = AV_NEW(const char *, count);
  for (int block = 0; block < count; block++) {
    first[block] = -1;
    members[block] = "";
  }
  for (int k = 0; k < m->reachable.len; k++) {
    int s = m->reachable.items[k];
    int block = av_grid_value(m->table, s, 0);
    members[block] = av_format("%s%s%d", members[block], members[block][0] == '\0' ? "" : ",", s);
    if (first[block] < 0) first[block] = s;
  }
  Arrows arrows = {0};
  for (int block = 0; block < count; block++) {
    for (int c = 0; c < letters(m); c++) {
      int target = av_grid_value(m->table, m->delta[first[block]][c], 0);
      add_letter(&arrows, block, target, m->alphabet[c]);
    }
  }
  Place *places = AV_NEW(Place, count);
  for (int block = 0; block < count; block++) places[block] = m->places[first[block]];
  AvGraph *minimal = av_graph(m->t, "minimal", drawing(members, count, places, &arrows), NULL);
  label_arrows(minimal, &arrows);
  for (int block = 0; block < count; block++) {
    if (m->accepting[first[block]]) av_graph_mark_node(minimal, block, "target");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Accepting");
  av_legend(t, "rejected", "Unreachable");
  Minimiser minimiser;
  init_minimiser(&minimiser, input, t);
  find_reachable(&minimiser);
  int count = refine(&minimiser);
  build_minimal(&minimiser, count);
}

ALGOVIZ_TOPIC("strings/dfa-minimisation", run);
