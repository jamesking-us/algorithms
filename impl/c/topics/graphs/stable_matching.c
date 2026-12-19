// Stable matching (Gale-Shapley): free proposers propose in order of preference, and each receiver keeps the best offer so far.
#include "algoviz/topic.h"

// Proposers are nodes 0 to n - 1 of the graph and receivers nodes n to 2n - 1.
//
// proposer_ranks[p][r] is how proposer p ranks receiver r (1 is the favourite), and
// receiver_ranks[r][p] how receiver r ranks proposer p. Both are tables on screen.
typedef struct {
  AvGraph *g;
  AvTracer *t;
  int n;
  AvGrid *proposer_ranks;
  AvGrid *receiver_ranks;
  int **choices;
  int *next_choice;  // how far down their list each proposer has gone
  int *partner;      // the node each node is engaged to, or -1
} Matchmaking;

static Matchmaking new_matchmaking(AvGraph *g, AvTracer *t, AvGrid *proposer_ranks, AvGrid *receiver_ranks) {
  Matchmaking m = {g, t, av_graph_size(g) / 2, proposer_ranks, receiver_ranks, NULL, NULL, NULL};
  m.choices = AV_NEW(int *, m.n);
  for (int p = 0; p < m.n; p++) m.choices[p] = AV_NEW(int, m.n);
  m.next_choice = AV_NEW(int, m.n);
  m.partner = AV_NEW(int, av_graph_size(g));
  for (int k = 0; k < av_graph_size(g); k++) m.partner[k] = -1;
  // Each proposer's receivers, favourite first, read off their row of the table.
  for (int p = 0; p < m.n; p++) {
    for (int r = 0; r < m.n; r++) {
      m.choices[p][av_grid_value(proposer_ranks, p, r) - 1] = r;
    }
  }
  return m;
}

// Proposer p and receiver r are engaged, for now. Each node shows how it ranks its partner.
static void engage(Matchmaking *m, int p, int r, int rank, int offer) {
  int receiver = m->n + r;
  m->partner[p] = receiver;
  m->partner[receiver] = p;
  av_graph_mark_edge(m->g, p, receiver, "frontier");
  av_graph_mark_node(m->g, p, "visited");
  av_graph_mark_node(m->g, receiver, "visited");
  av_graph_set_value(m->g, p, rank);
  av_graph_set_value(m->g, receiver, offer);
}

// Make the engagements final, and add up how each side ranks its partners.
static int *finish(Matchmaking *m) {
  int proposer_total = 0;
  int receiver_total = 0;
  int *matched = AV_NEW(int, m->n);
  for (int p = 0; p < m->n; p++) {
    int r = m->partner[p] - m->n;
    matched[p] = r;
    av_graph_mark_edge(m->g, p, m->n + r, "path");
    av_grid_mark(m->proposer_ranks, p, r, "done");
    av_grid_mark(m->receiver_ranks, r, p, "done");
    av_graph_mark_node(m->g, p, "done");
    av_graph_mark_node(m->g, m->n + r, "done");
    proposer_total += av_grid_value(m->proposer_ranks, p, r);
    receiver_total += av_grid_value(m->receiver_ranks, r, p);
  }
  av_set(m->t, "proposers' ranks added up", av_int(proposer_total));
  av_set(m->t, "receivers' ranks added up", av_int(receiver_total));
  return matched;
}

// Propose until everyone is engaged. Returns each proposer's receiver (0 to n - 1) and sets the number of proposals.
static int *propose(Matchmaking *m, int *proposals_out) {
  AvQueue *free_queue = av_queue(m->t, "free", "g");
  for (int p = 0; p < m->n; p++) {
    av_queue_push(free_queue, p);
  }
  int proposals = 0;
  while (!av_queue_empty(free_queue)) {
    int p = av_queue_pop(free_queue);
    int r = m->choices[p][m->next_choice[p]];  // the best receiver p has not yet proposed to
    ++m->next_choice[p];
    int receiver = m->n + r;
    int rank = av_grid_get(m->proposer_ranks, p, r);
    av_graph_inspect(m->g, p, receiver);
    ++proposals;
    av_set(m->t, "proposals", av_int(proposals));
    int offer = av_grid_get(m->receiver_ranks, r, p);
    int current = m->partner[receiver];
    if (current == -1) {
      engage(m, p, r, rank, offer);
      continue;
    }
    int held = av_grid_get(m->receiver_ranks, r, current);
    if (offer < held) {
      // The receiver trades up; the proposer left behind is free again and will try their next choice.
      m->partner[current] = -1;
      av_graph_mark_edge(m->g, current, receiver, "rejected");
      av_grid_mark(m->proposer_ranks, current, r, "rejected");
      av_graph_mark_node(m->g, current, "idle");
      av_graph_clear_value(m->g, current);
      av_queue_push(free_queue, current);
      engage(m, p, r, rank, offer);
    } else {
      av_graph_mark_edge(m->g, p, receiver, "rejected");
      av_grid_mark(m->proposer_ranks, p, r, "rejected");
      av_queue_push(free_queue, p);
    }
  }
  int *matched = finish(m);
  *proposals_out = proposals;
  return matched;
}

// Return each proposer's partner (0 to n - 1) in the proposer-optimal stable matching, and the number of proposals.
static int *stable_matching(AvGraph *g, AvTracer *t, AvGrid *proposer_ranks, AvGrid *receiver_ranks,
                            int *proposals) {
  Matchmaking m = new_matchmaking(g, t, proposer_ranks, receiver_ranks);
  return propose(&m, proposals);
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  AvGrid *proposer_ranks = av_grid(t, "proposer ranks", av_get(input, "proposer_ranks"));
  AvGrid *receiver_ranks = av_grid(t, "receiver ranks", av_get(input, "receiver_ranks"));
  int proposals;
  stable_matching(g, t, proposer_ranks, receiver_ranks, &proposals);
}

ALGOVIZ_TOPIC("graphs/stable-matching", run);
