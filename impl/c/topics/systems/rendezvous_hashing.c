// Rendezvous hashing (highest random weight): a key scores every server with a hash of the pair
// and belongs to the server with the highest score. When a server leaves, only its own keys move,
// each to its runner-up; when one joins, it takes only the keys on which it now scores highest.
#include "algoviz/topic.h"

// A 32-bit number computed from every letter of the text, then scrambled so that texts
// differing in one letter get unrelated numbers.
static uint32_t hash_of(const char *text) {
  uint32_t h = 0;
  for (const char *letter = text; *letter != '\0'; letter++) {
    h = h * 37u + (unsigned char)*letter;  // unsigned arithmetic keeps 32 bits
  }
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return h;
}

// The weight of a key on a server: a hash of the two names together, from 0 to 999.
static int score(const char *key, const char *server) {
  return (int)(hash_of(av_format("%s@%s", key, server)) % 1000u);
}

typedef struct {
  AvTracer *t;
  const char **servers;  // every server that may ever be up: its number is its place here
  int nservers;
  const char **keys;
  int nkeys;
  AvGrid *scores;
  AvBuckets *holders;
  bool *up;
  bool *left;  // has left at some time, so its column is struck out
  int *owner;
} Rendezvous;

static Rendezvous *new_rendezvous(AvTracer *t, const char **servers, int nservers, const char **keys, int nkeys) {
  Rendezvous *hrw = AV_NEW(Rendezvous, 1);
  hrw->t = t;
  hrw->servers = servers;
  hrw->nservers = nservers;
  hrw->keys = keys;
  hrw->nkeys = nkeys;
  hrw->scores = av_table(t, "scores", keys, nkeys, servers, nservers);
  hrw->holders = av_labelled_buckets(t, "servers", nservers, servers);
  hrw->up = AV_NEW(bool, nservers);
  hrw->left = AV_NEW(bool, nservers);
  hrw->owner = AV_NEW(int, nkeys);
  for (int k = 0; k < nkeys; k++) hrw->owner[k] = -1;
  return hrw;
}

// Move key k to server s: out of its old server's list, into the new one's.
static void assign(Rendezvous *hrw, int k, int s) {
  const int old = hrw->owner[k];
  if (old >= 0) {
    if (hrw->up[old]) {
      av_grid_mark(hrw->scores, k, old, "idle");  // a server that has gone keeps its column struck out
    }
    for (int i = 0; i < av_buckets_size(hrw->holders, old); i++) {
      if (av_buckets_peek_key(hrw->holders, old, i) == k) {
        av_buckets_remove(hrw->holders, old, i);
        break;
      }
    }
  }
  hrw->owner[k] = s;
  av_grid_mark(hrw->scores, k, s, "done");
  av_buckets_put_label(hrw->holders, s, k, hrw->keys[k]);
}

// Score key k on every server that is up and give it to the highest. Ties go to the earlier server.
static int place(Rendezvous *hrw, int k) {
  int best = -1;
  int best_score = -1;
  for (int s = 0; s < hrw->nservers; s++) {
    if (hrw->up[s]) {
      const int value = score(hrw->keys[k], hrw->servers[s]);
      av_grid_set(hrw->scores, k, s, value);
      if (value > best_score) {
        best = s;
        best_score = value;
      }
    }
  }
  assign(hrw, k, best);
  return best;
}

// Take a server away. Each of its keys goes to the best of the servers still up, read from
// the scores already known; no other key moves. Return how many keys moved.
static int leave(Rendezvous *hrw, int s) {
  hrw->up[s] = false;
  hrw->left[s] = true;
  for (int k = 0; k < hrw->nkeys; k++) {
    av_grid_mark(hrw->scores, k, s, "rejected");
  }
  int moved = 0;
  for (int k = 0; k < hrw->nkeys; k++) {
    if (hrw->owner[k] != s) {
      continue;
    }
    int best = -1;
    int best_score = -1;
    for (int other = 0; other < hrw->nservers; other++) {
      if (hrw->up[other]) {
        const int value = av_grid_get(hrw->scores, k, other);
        if (value > best_score) {
          best = other;
          best_score = value;
        }
      }
    }
    assign(hrw, k, best);
    moved++;
  }
  return moved;
}

// Bring a server up. It scores every key, and takes a key only where it beats the key's
// present owner. Return how many keys moved.
static int join(Rendezvous *hrw, int s) {
  hrw->up[s] = true;
  int moved = 0;
  for (int k = 0; k < hrw->nkeys; k++) {
    if (hrw->left[s]) {
      av_grid_mark(hrw->scores, k, s, "idle");
    }
    const int value = score(hrw->keys[k], hrw->servers[s]);
    av_grid_set(hrw->scores, k, s, value);
    const int current = av_grid_get(hrw->scores, k, hrw->owner[k]);
    if (value > current || (value == current && s < hrw->owner[k])) {
      assign(hrw, k, s);
      moved++;
    }
  }
  hrw->left[s] = false;
  return moved;
}

// Find a key's server as a client would: the highest score among the servers that are up.
static int lookup(Rendezvous *hrw, int k) {
  int best = -1;
  int best_score = -1;
  for (int s = 0; s < hrw->nservers; s++) {
    if (hrw->up[s]) {
      const int value = av_grid_get(hrw->scores, k, s);
      if (value > best_score) {
        best = s;
        best_score = value;
      }
    }
  }
  av_notef(hrw->t, "%s scores %d on %s, higher than on any other server that is up", hrw->keys[k], best_score,
           hrw->servers[best]);
  return best;
}

static int count_up(const Rendezvous *hrw) {
  int count = 0;
  for (int s = 0; s < hrw->nservers; s++) count += hrw->up[s];
  return count;
}

// How many keys would change server under `hash mod servers` when the number of servers changes.
static int moved_by_modulo(const Rendezvous *hrw, int before, int after) {
  int moved = 0;
  for (int k = 0; k < hrw->nkeys; k++) {
    const uint32_t h = hash_of(hrw->keys[k]);
    if (h % (uint32_t)before != h % (uint32_t)after) {
      moved++;
    }
  }
  return moved;
}

static int index_of(const char **names, int n, const char *name) {
  for (int k = 0; k < n; k++) {
    if (strcmp(names[k], name) == 0) return k;
  }
  av_fail("%s is not in the list", name);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Highest score: owner");
  av_legend(t, "rejected", "Server gone");
  const AvJson *server_list = av_get(input, "servers");
  const char **servers = av_as_strs(server_list);
  const int nservers = av_len(server_list);
  const AvJson *key_list = av_get(input, "keys");
  const char **keys = av_as_strs(key_list);
  const int nkeys = av_len(key_list);
  Rendezvous *hrw = new_rendezvous(t, servers, nservers, keys, nkeys);
  const AvJson *up = av_get(input, "up");
  for (int k = 0; k < av_len(up); k++) {
    hrw->up[index_of(servers, nservers, av_at_str(up, k))] = true;
  }
  for (int k = 0; k < nkeys; k++) {
    place(hrw, k);
  }
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *op = av_at_str(operation, 0);
    const char *what = av_at_str(operation, 1);
    const int before = count_up(hrw);
    if (strcmp(op, "leave") == 0 && hrw->up[index_of(servers, nservers, what)] && before > 1) {
      const int moved = leave(hrw, index_of(servers, nservers, what));
      const int modulo = moved_by_modulo(hrw, before, before - 1);
      av_notef(t, "%d of %d keys moved off %s. Under hash mod servers, going from %d to %d would move %d", moved,
               nkeys, what, before, before - 1, modulo);
    } else if (strcmp(op, "join") == 0 && !hrw->up[index_of(servers, nservers, what)]) {
      const int moved = join(hrw, index_of(servers, nservers, what));
      const int modulo = moved_by_modulo(hrw, before, before + 1);
      av_notef(t, "%d of %d keys moved to %s. Under hash mod servers, going from %d to %d would move %d", moved,
               nkeys, what, before, before + 1, modulo);
    } else if (strcmp(op, "lookup") == 0) {
      lookup(hrw, index_of(keys, nkeys, what));
    }
  }
}

ALGOVIZ_TOPIC("systems/rendezvous-hashing", run);
