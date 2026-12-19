// Consistent hashing: servers and keys are hashed onto the same ring, and a key belongs to
// the first server at or after it. When a server joins or leaves, only the keys next to it move.
#include "algoviz/topic.h"

enum { RING = 64 };              // positions on the ring, numbered clockwise from the top
static const double radius = 0.8;  // of the ring as it is drawn

// A 32-bit number computed from every letter of the name, then scrambled.
//
// Without the scrambling, names that differ in one letter would land side by side.
static uint32_t hash_of(const char *name) {
  uint32_t h = 0;
  for (const char *letter = name; *letter != '\0'; letter++) {
    h = h * 37 + (unsigned char)*letter;  // unsigned arithmetic keeps 32 bits
  }
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return h;
}

// Where a name falls on the ring.
static int position_of(const char *name) { return (int)(hash_of(name) % RING); }

// Whether a ring position lies after `before` and at or before `upto`, going clockwise.
static bool in_arc(int position, int before, int upto) {
  if (before < upto) {
    return before < position && position <= upto;
  }
  return position > before || position <= upto;  // the arc passes the top of the ring
}

// The place on the circle of a ring position: 0 at the top, going clockwise.
static void at(int position, double *x, double *y) {
  double angle = 2.0 * AV_PI * position / RING;
  *x = radius * av_sin(angle);
  *y = radius * av_cos(angle);
}

// Servers on a ring, each at `replicas` points, and the keys each one holds.
//
// `points` holds the ring positions of the server points in increasing order, and
// `owner.items[i]` is the number of the server whose point is at `points[i]`.
typedef struct {
  AvTracer *t;
  const char *const *names;  // every server that may ever join: its number is its place in this list
  int server_count;
  int replicas;
  AvPlane *circle;
  AvArray *points;
  AvGrid *load;
  int size;  // server points on the ring
  AvInts owner;
  AvInts dot;  // dot.items[i] is the mark on the circle for points[i]
  bool taken[RING];  // ring positions that hold a server point
  bool *joined;
  int servers;
  AvStrs keys;  // every key stored, in order of arrival
  AvInts key_position;
  AvInts key_dot;
  AvInts *held;  // held[s]: the keys server s holds, as numbers into `keys`
} HashRing;

static HashRing *hash_ring(AvTracer *t, const char *const *names, int count, int replicas) {
  HashRing *ring = AV_NEW(HashRing, 1);
  ring->t = t;
  ring->names = names;
  ring->server_count = count;
  ring->replicas = replicas;
  ring->circle = av_plane(t, "circle", av_json_parse("{\"x_min\": -1, \"x_max\": 1, \"y_min\": -1, \"y_max\": 1}"));
  ring->points = av_array(t, "points", AV_NEW(int, replicas * count), replicas * count);
  ring->load = av_table(t, "load", ((const char *const[]){"keys"}), 1, names, count);
  ring->joined = AV_NEW(bool, count);
  ring->held = AV_NEW(AvInts, count);
  double *xy = AV_NEW(double, 2 * RING);
  for (int position = 0; position < RING; position++) {
    at(position, &xy[2 * position], &xy[2 * position + 1]);
  }
  av_plane_path(ring->circle, "ring", xy, RING, true, NULL);
  av_array_extent(ring->points, 0, av_array_size(ring->points));
  return ring;
}

// Binary search for the first server point at or after a position, wrapping round to the first of all.
static int successor(HashRing *ring, int position) {
  int lo = 0;
  int hi = ring->size;
  while (lo < hi) {
    int mid = (lo + hi) / 2;
    if (av_array_get(ring->points, mid) < position) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  if (lo == ring->size) {
    lo = 0;  // past the last point: carry on round to the first
  }
  av_array_pointer(ring->points, "found", lo);
  return lo;
}

// The number of the server a key belongs to. There must be a server on the ring.
static int locate(HashRing *ring, const char *key) {
  int position = position_of(key);
  av_set(ring->t, "hash", av_str(av_format("%s -> %d", key, position)));
  return ring->owner.items[successor(ring, position)];
}

// Store a key on the server it belongs to, and return that server's number.
static int put(HashRing *ring, const char *key) {
  if (av_strs_contains(&ring->keys, key)) {
    return locate(ring, key);  // stored already: it is where a lookup finds it
  }
  int position = position_of(key);
  av_set(ring->t, "hash", av_str(av_format("%s -> %d", key, position)));
  double x;
  double y;
  at(position, &x, &y);
  int dot = av_plane_add_labelled(ring->circle, x, y, key, "dot");
  int i = successor(ring, position);
  int server = ring->owner.items[i];
  av_plane_pair(ring->circle, dot, ring->dot.items[i]);
  av_plane_group(ring->circle, dot, server);
  av_push(&ring->keys, av_strdup(key));
  av_push(&ring->key_position, position);
  av_push(&ring->key_dot, dot);
  av_push(&ring->held[server], ring->keys.len - 1);
  av_grid_set(ring->load, 0, server, ring->held[server].len);
  return server;
}

// Find the server a key belongs to, as a client would.
static int lookup(HashRing *ring, const char *key) {
  int server = locate(ring, key);
  av_notef(ring->t, "%s is at %d: the first server point at or after it belongs to %s", key, position_of(key),
           ring->names[server]);
  return server;
}

// Add a server point, keeping the points in order. Returns where it went.
static int insert(HashRing *ring, int position, int server) {
  int i = ring->size;
  while (i > 0 && av_array_peek(ring->points, i - 1) > position) {
    av_array_set(ring->points, i, av_array_peek(ring->points, i - 1));  // shift the later points up to make room
    i--;
  }
  av_array_set(ring->points, i, position);
  ring->size++;
  double x;
  double y;
  at(position, &x, &y);
  int dot = av_plane_add_labelled(ring->circle, x, y, ring->names[server], "diamond");
  av_plane_group(ring->circle, dot, server);
  av_insert(&ring->owner, i, server);
  av_insert(&ring->dot, i, dot);
  return i;
}

// The stretch of the ring from one position clockwise to another, as x, y pairs; *n is set to the count.
static double *arc(int before, int position, int *n) {
  double *xy = AV_NEW(double, 2 * (RING + 1));
  int count = 0;
  at(before, &xy[0], &xy[1]);
  count++;
  while (before != position) {
    before = (before + 1) % RING;
    at(before, &xy[2 * count], &xy[2 * count + 1]);
    count++;
  }
  *n = count;
  return xy;
}

// Move to the new point at `points[i]` the keys between the point before it and itself.
static int take_over(HashRing *ring, int i) {
  if (ring->size == 1) {
    return 0;
  }
  int server = ring->owner.items[i];
  int after = ring->owner.items[(i + 1) % ring->size];  // until now these keys went on to the next point
  if (after == server) {
    return 0;
  }
  int before = av_array_peek(ring->points, (i + ring->size - 1) % ring->size);
  int position = av_array_peek(ring->points, i);
  AvInts moving = {0};
  AvInts staying = {0};
  for (int j = 0; j < ring->held[after].len; j++) {
    int k = ring->held[after].items[j];
    if (in_arc(ring->key_position.items[k], before, position)) {
      av_push(&moving, k);
    } else {
      av_push(&staying, k);
    }
  }
  if (moving.len == 0) {
    return 0;
  }
  int n;
  double *stretch = arc(before, position, &n);
  av_plane_path(ring->circle, "arc", stretch, n, false, "active");
  const char *listed = "";
  for (int j = 0; j < moving.len; j++) {
    listed = av_format("%s%s%s", listed, listed[0] == '\0' ? "" : ", ", ring->keys.items[moving.items[j]]);
  }
  av_notef(ring->t, "%s takes the keys after %d up to %d from %s: %s", ring->names[server], before, position,
           ring->names[after], listed);
  for (int j = 0; j < moving.len; j++) {
    int k = moving.items[j];
    av_plane_group(ring->circle, ring->key_dot.items[k], server);
    av_push(&ring->held[server], k);
  }
  ring->held[after] = staying;
  av_grid_set(ring->load, 0, after, ring->held[after].len);
  av_grid_set(ring->load, 0, server, ring->held[server].len);
  av_plane_path(ring->circle, "arc", NULL, 0, false, NULL);
  return moving.len;
}

// Take the server point at `points[i]` off the ring and close the gap.
static void remove_point(HashRing *ring, int i) {
  ring->taken[av_array_peek(ring->points, i)] = false;
  av_plane_remove(ring->circle, ring->dot.items[i]);
  for (int j = i; j < ring->size - 1; j++) {
    av_array_set(ring->points, j, av_array_peek(ring->points, j + 1));
  }
  ring->size--;
  av_array_extent(ring->points, ring->size, av_array_size(ring->points));
  av_remove(&ring->owner, i);
  av_remove(&ring->dot, i);
}

// Put a server on the ring. Returns how many keys moved to it.
static int join(HashRing *ring, int server) {
  if (ring->joined[server]) {
    return 0;
  }
  ring->joined[server] = true;
  ring->servers++;
  av_grid_set(ring->load, 0, server, 0);
  int moved = 0;
  for (int replica = 1; replica <= ring->replicas; replica++) {
    const char *point = av_format("%s_%d", ring->names[server], replica);
    int position = position_of(point);
    while (ring->taken[position]) {
      position = (position + 1) % RING;  // that position has a server point already: take the next
    }
    ring->taken[position] = true;
    av_set(ring->t, "hash", av_str(av_format("%s -> %d", point, position)));
    int i = insert(ring, position, server);
    moved += take_over(ring, i);
  }
  return moved;
}

// Take a server off the ring. Its keys go to whichever server now follows them. Returns how many.
static int leave(HashRing *ring, int server) {
  if (!ring->joined[server] || ring->servers == 1) {
    return 0;
  }
  ring->joined[server] = false;
  ring->servers--;
  int i = 0;
  while (i < ring->size) {
    if (ring->owner.items[i] == server) {
      remove_point(ring, i);
    } else {
      i++;
    }
  }
  AvInts orphans = ring->held[server];
  ring->held[server] = (AvInts){0};
  av_grid_set(ring->load, 0, server, 0);
  if (orphans.len > 0) {
    av_notef(ring->t, "%s has left: each of its keys goes on round the ring to the next server point",
             ring->names[server]);
  }
  for (int j = 0; j < orphans.len; j++) {
    int k = orphans.items[j];
    i = successor(ring, ring->key_position.items[k]);
    int heir = ring->owner.items[i];
    av_plane_pair(ring->circle, ring->key_dot.items[k], ring->dot.items[i]);
    av_plane_group(ring->circle, ring->key_dot.items[k], heir);
    av_push(&ring->held[heir], k);
    av_grid_set(ring->load, 0, heir, ring->held[heir].len);
  }
  return orphans.len;
}

// How many of the keys would change server under `hash mod servers` when the number of servers changes.
static int moved_by_modulo(const HashRing *ring, int before, int after) {
  int moved = 0;
  for (int k = 0; k < ring->keys.len; k++) {
    uint32_t h = hash_of(ring->keys.items[k]);
    if (h % (uint32_t)before != h % (uint32_t)after) {
      moved++;
    }
  }
  return moved;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *servers = av_get(input, "servers");
  AvStrs names = {0};
  for (int k = 0; k < av_len(servers); k++) {
    av_push(&names, av_at_str(servers, k));
  }
  HashRing *ring = hash_ring(t, names.items, names.len, (int)av_get_int(input, "replicas"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    const char *what = av_at_str(operation, 1);
    if (strcmp(name, "join") == 0) {
      int before = ring->servers;
      int moved = join(ring, av_strs_index(&names, what));
      if (before > 0 && ring->servers > before && ring->keys.len > 0) {
        int modulo = moved_by_modulo(ring, before, before + 1);
        av_notef(t, "%d of %d keys moved to %s. Under hash mod servers, going from %d to %d would move %d of them",
                 moved, ring->keys.len, what, before, before + 1, modulo);
      }
    } else if (strcmp(name, "leave") == 0) {
      int before = ring->servers;
      int moved = leave(ring, av_strs_index(&names, what));
      if (ring->servers < before && ring->keys.len > 0) {
        int modulo = moved_by_modulo(ring, before, before - 1);
        av_notef(t, "%d of %d keys moved off %s. Under hash mod servers, going from %d to %d would move %d of them",
                 moved, ring->keys.len, what, before, before - 1, modulo);
      }
    } else if (strcmp(name, "put") == 0 && ring->servers > 0) {
      put(ring, what);
    } else if (strcmp(name, "lookup") == 0 && ring->servers > 0) {
      lookup(ring, what);
    }
  }
}

ALGOVIZ_TOPIC("hashing/consistent-hashing", run);
