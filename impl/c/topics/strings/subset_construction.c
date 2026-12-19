// Subset construction: turn an NFA into a DFA whose states are the sets of states the NFA can be in.
#include "algoviz/topic.h"

static const char *set_name(const AvInts *states) {
  const char *name = "{";
  for (int k = 0; k < states->len; k++) {
    name = av_format("%s%s%d", name, k > 0 ? "," : "", states->items[k]);
  }
  return av_format("%s}", name);
}

// A, B, C, ... for the DFA's states, in the order they are found.
static const char *state_name(int k) { return k < 26 ? av_format("%c", (char)('A' + k)) : av_format("S%d", k); }

// An arrow of the NFA: where it leads, and its letters; no letters means ε.
typedef struct {
  int to;
  const char *letters;
} Arrow;

typedef AV_VEC(Arrow) Arrows;
typedef AV_VEC(AvInts) Sets;
typedef AV_VEC(AvNode *) NodeVec;

// The NFA is a graph whose edges carry letters, or nothing (ε). The DFA is built as linked nodes.
//
// Every DFA state stands for a set of NFA states, closed under ε-transitions. Its transition
// on a letter leads to the set the NFA can reach by reading that letter from any of them.
typedef struct {
  AvTracer *t;
  int start;
  int n;
  bool *accepting;
  Arrows *arrows;
  char alphabet[257];
  AvGraph *nfa;
  AvNodes *dfa;
  Sets sets;       // the NFA states of each DFA state
  AvStrs names;    // the name of each DFA state's set, to find a set seen before
  NodeVec states;
  AvStrs loops;    // the letters on which each DFA state stays where it is
} SubsetConstruction;

static void init_construction(SubsetConstruction *sc, const AvJson *input, AvTracer *t) {
  *sc = (SubsetConstruction){.t = t};
  const AvJson *positions = av_get(input, "nodes");
  int n = av_len(positions);
  sc->n = n;
  sc->start = (int)av_get_int(input, "start");
  sc->accepting = AV_NEW(bool, n);
  const AvJson *accept = av_get(input, "accept");
  for (int k = 0; k < av_len(accept); k++) sc->accepting[av_at_int(accept, k)] = true;
  // The arrows out of each state, in input order.
  sc->arrows = AV_NEW(Arrows, n);
  const char **loops = AV_NEW(const char *, n);
  for (int s = 0; s < n; s++) loops[s] = "";
  bool letters_seen[256] = {false};
  const AvJson *edge_list = av_get(input, "edges");
  for (int k = 0; k < av_len(edge_list); k++) {
    const AvJson *edge = av_at(edge_list, k);
    int u = (int)av_at_int(edge, 0);
    int v = (int)av_at_int(edge, 1);
    const char *letters = av_at_str(edge, 2);
    av_push(&sc->arrows[u], (Arrow){v, letters});
    if (u == v) loops[u] = av_format("%s%s", loops[u], letters[0] == '\0' ? "ε" : letters);
    for (const char *p = letters; *p != '\0'; p++) letters_seen[(unsigned char)*p] = true;
  }
  int count = 0;
  for (int c = 1; c < 256; c++) {
    if (letters_seen[c]) sc->alphabet[count++] = (char)c;
  }
  sc->alphabet[count] = '\0';

  // The drawing cannot show an arrow from a state to itself, so a loop's letters go in the label.
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  for (int s = 0; s < n; s++) {
    const char *label = loops[s][0] == '\0' ? av_format("%d", s) : av_format("%d ↺%s", s, loops[s]);
    AvJson *node = av_json_object();
    av_json_put(node, "label", av_str(label));
    av_json_put(node, "x", av_json(av_at(av_at(positions, s), 0)));
    av_json_put(node, "y", av_json(av_at(av_at(positions, s), 1)));
    av_json_push(nodes, av_json(node));
  }
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int k = 0; k < av_len(edge_list); k++) {
    const AvJson *edge = av_at(edge_list, k);
    if (av_at_int(edge, 0) != av_at_int(edge, 1)) {
      AvJson *pair = av_json_array();
      av_json_push(pair, av_json(av_at(edge, 0)));
      av_json_push(pair, av_json(av_at(edge, 1)));
      av_json_push(edges, av_json(pair));
    }
  }
  sc->nfa = av_graph(t, "nfa", spec, NULL);
  for (int k = 0; k < av_len(edge_list); k++) {
    const AvJson *edge = av_at(edge_list, k);
    int u = (int)av_at_int(edge, 0);
    int v = (int)av_at_int(edge, 1);
    if (u != v) {
      const char *letters = av_at_str(edge, 2);
      const char *shown = "";
      for (const char *p = letters; *p != '\0'; p++) {
        shown = av_format("%s%s%c", shown, shown[0] != '\0' ? "," : "", *p);
      }
      av_graph_label_edge(sc->nfa, u, v, letters[0] == '\0' ? "ε" : shown);
    }
  }
  for (int s = 0; s < n; s++) {
    if (sc->accepting[s]) av_graph_mark_node(sc->nfa, s, "target");
  }
  sc->dfa = av_nodes(t, "dfa", "tree");
}

// How an NFA state is drawn when it is not in play: accepting states stay marked.
static const char *rest(const SubsetConstruction *sc, int s) { return sc->accepting[s] ? "target" : "idle"; }

// The NFA states one arrow labelled `letter` away from any of `states`.
static AvInts move_on(SubsetConstruction *sc, const AvInts *states, char letter) {
  AvInts reached = {0};
  for (int k = 0; k < states->len; k++) {
    int s = states->items[k];
    for (int a = 0; a < sc->arrows[s].len; a++) {
      Arrow arrow = sc->arrows[s].items[a];
      if (strchr(arrow.letters, letter) != NULL) {
        av_graph_inspect(sc->nfa, s, arrow.to);
        if (!av_ints_contains(&reached, arrow.to)) {
          av_push(&reached, arrow.to);
          av_graph_mark_node(sc->nfa, arrow.to, "frontier");
        }
      }
    }
  }
  return reached;
}

// `states` and every NFA state reachable from them along ε-arrows alone, in increasing order.
static AvInts closure(SubsetConstruction *sc, const AvInts *states) {
  bool *inside = AV_NEW(bool, sc->n);
  for (int k = 0; k < states->len; k++) inside[states->items[k]] = true;
  AvInts stack = av_ints_copy(states);
  while (stack.len > 0) {
    int s = av_pop(&stack);
    for (int a = 0; a < sc->arrows[s].len; a++) {
      Arrow arrow = sc->arrows[s].items[a];
      if (arrow.letters[0] == '\0') {
        av_graph_inspect(sc->nfa, s, arrow.to);
        if (!inside[arrow.to]) {
          inside[arrow.to] = true;
          av_graph_mark_node(sc->nfa, arrow.to, "frontier");
          av_push(&stack, arrow.to);
        }
      }
    }
  }
  AvInts result = {0};
  for (int s = 0; s < sc->n; s++) {
    if (inside[s]) av_push(&result, s);
  }
  return result;
}

// The DFA state for a set of NFA states, made if the set has not been seen before.
static int state_for(SubsetConstruction *sc, const AvInts *states) {
  const char *name = set_name(states);
  int found = av_strs_index(&sc->names, name);
  if (found >= 0) return found;
  int k = sc->sets.len;
  av_push(&sc->sets, *states);
  av_push(&sc->names, name);
  av_push(&sc->states, av_nodes_create_label(sc->dfa, k, state_name(k)));
  av_push(&sc->loops, "");
  av_set(sc->t, state_name(k), av_str(name));
  av_node_mark(sc->states.items[k], "frontier");
  return k;
}

static void build(SubsetConstruction *sc) {
  av_graph_mark_node(sc->nfa, sc->start, "frontier");
  AvInts first = {0};
  av_push(&first, sc->start);
  AvInts start_set = closure(sc, &first);
  state_for(sc, &start_set);
  for (int k = 0; k < sc->sets.items[0].len; k++) {
    int s = sc->sets.items[0].items[k];
    av_graph_mark_node(sc->nfa, s, rest(sc, s));
  }
  // The states not yet processed are those from k on, in the order found.
  for (int k = 0; k < sc->sets.len; k++) {
    AvInts current = sc->sets.items[k];
    av_node_mark(sc->states.items[k], "active");
    for (int j = 0; j < current.len; j++) av_graph_mark_node(sc->nfa, current.items[j], "active");
    for (const char *p = sc->alphabet; *p != '\0'; p++) {
      char letter = *p;
      av_set(sc->t, "letter", av_str(av_format("%c", letter)));
      AvInts moved = move_on(sc, &current, letter);
      AvInts reached = closure(sc, &moved);
      if (reached.len > 0) {  // no arrow at all is left out, rather than leading to an empty set
        int target = state_for(sc, &reached);
        if (target == k) {
          sc->loops.items[k] = av_format("%s%c", sc->loops.items[k], letter);
          av_node_note(sc->states.items[k], av_format("↺%s", sc->loops.items[k]));
        } else {
          av_node_set_child(sc->states.items[k], av_format("%c", letter), sc->states.items[target]);
        }
      }
      for (int j = 0; j < reached.len; j++) {
        int s = reached.items[j];
        bool in_current = av_ints_contains(&current, s);
        av_graph_mark_node(sc->nfa, s, in_current ? "active" : rest(sc, s));
      }
    }
    for (int j = 0; j < current.len; j++) av_graph_mark_node(sc->nfa, current.items[j], rest(sc, current.items[j]));
    av_node_mark(sc->states.items[k], "done");
  }
  av_set(sc->t, "letter", av_null());
  for (int k = 0; k < sc->sets.len; k++) {
    bool accepts = false;
    for (int j = 0; j < sc->sets.items[k].len; j++) {
      if (sc->accepting[sc->sets.items[k].items[j]]) accepts = true;
    }
    if (accepts) {
      av_node_mark(sc->states.items[k], "target");
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Accepting");
  av_legend(t, "done", "Processed");
  SubsetConstruction sc;
  init_construction(&sc, input, t);
  build(&sc);
}

ALGOVIZ_TOPIC("strings/subset-construction", run);
