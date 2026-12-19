// HNSW: an index for approximate nearest-neighbour search. Every point is linked to a few near
// neighbours in layer 0, and a random few points are also linked in sparser layers above. A search
// hops greedily through the upper layers, then explores layer 0 with a small beam.
#include "algoviz/topic.h"

static const char NAMES[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

static const char *name_of(int p) { return av_format("%c", NAMES[p]); }

// A link's name, the same whichever end it is seen from.
static const char *link_name(int a, int b) {
  return av_format("%c-%c", NAMES[a < b ? a : b], NAMES[a < b ? b : a]);
}

typedef AV_VEC(AvInts) Links;  // links[p]: p's neighbours in one layer

// A hierarchical navigable small world graph over points in the plane.
//
// A point has at most `m` links in each upper layer and 2 x m in layer 0. Links go both ways.
typedef struct {
  AvTracer *t;
  int m;
  int ef_construction;
  AvPrng *prng;
  int layers;
  AvPlane **planes;
  AvReals xs;
  AvReals ys;
  Links *links;  // links[layer].items[p]: p's neighbours there
  AvInts *dot;   // dot[layer].items[p]: p's number on that layer's plane
  int entry;     // where every search starts: a point of the top layer in use
  int top;       // the top layer in use
  double *far;   // squared distance from the query of the search in progress, or -1
  int *marker;   // the query's dot on each plane
  int measured;
} Hnsw;

static Hnsw *hnsw_new(AvTracer *t, int extent, int layers, int m, int ef_construction, AvPrng *prng) {
  Hnsw *h = AV_NEW(Hnsw, 1);
  h->t = t;
  h->m = m;
  h->ef_construction = ef_construction;
  h->prng = prng;
  h->layers = layers;
  h->planes = AV_NEW(AvPlane *, layers);
  h->links = AV_NEW(Links, layers);
  h->dot = AV_NEW(AvInts, layers);
  h->marker = AV_NEW(int, layers);
  for (int layer = 0; layer < layers; layer++) h->marker[layer] = -1;
  h->entry = -1;
  h->top = -1;
  // One plane for each layer, the top layer first. Each is the square from 0 to `extent`.
  for (int layer = layers - 1; layer >= 0; layer--) {
    const char *name = av_format("layer %d", layer);
    AvJson *spec = av_json_object();
    av_json_put(spec, "x_min", av_int(0));
    av_json_put(spec, "x_max", av_int(extent));
    av_json_put(spec, "y_min", av_int(0));
    av_json_put(spec, "y_max", av_int(extent));
    av_json_put(spec, "x_label", av_str(name));
    h->planes[layer] = av_plane(t, name, spec);
  }
  return h;
}

static int hnsw_size(const Hnsw *h) { return h->xs.len; }

// The squared distance between two points of the index.
static double between(const Hnsw *h, int a, int b) {
  const double dx = h->xs.items[a] - h->xs.items[b];
  const double dy = h->ys.items[a] - h->ys.items[b];
  return dx * dx + dy * dy;
}

// Work out how far point p is from the query, unless this search has done so already.
static void measure(Hnsw *h, int p, double qx, double qy, int layer) {
  if (h->far[p] >= 0.0) return;
  const double dx = h->xs.items[p] - qx;
  const double dy = h->ys.items[p] - qy;
  h->far[p] = dx * dx + dy * dy;
  h->measured++;
  av_plane_pair(h->planes[layer], h->marker[layer], h->dot[layer].items[p]);
  av_set(h->t, "distances measured", av_int(h->measured));
}

// Is a nearer the query than b? Of two equally near, the one added first counts as nearer.
static bool nearer(const Hnsw *h, int a, int b) {
  return h->far[a] < h->far[b] || (h->far[a] == h->far[b] && a < b);
}

// Insert p into a list kept nearest first.
static void put_in_order(const Hnsw *h, AvInts *items, int p) {
  int place = items->len;
  while (place > 0 && nearer(h, p, items->items[place - 1])) place--;
  av_insert(items, place, p);
}

// The up to `ef` nearest points to the query that a walk from `entries` finds in one layer, nearest first.
//
// `beam` holds the best found so far and `candidates` the points whose links are still to
// be followed. With ef = 1 this is a greedy walk: move to a nearer neighbour until there is none.
static AvInts search_layer(Hnsw *h, double qx, double qy, const AvInts *entries, int ef, int layer) {
  AvPlane *plane = h->planes[layer];
  bool *seen = AV_NEW(bool, h->xs.len);
  AvInts beam = {0};
  AvInts candidates = {0};
  for (int k = 0; k < entries->len; k++) {
    const int p = entries->items[k];
    measure(h, p, qx, qy, layer);
    seen[p] = true;
    put_in_order(h, &beam, p);
    put_in_order(h, &candidates, p);
    av_plane_mark(plane, h->dot[layer].items[p], "frontier");
  }
  while (candidates.len > 0) {
    const int c = candidates.items[0];
    av_remove(&candidates, 0);
    if (beam.len >= ef && nearer(h, av_last(&beam), c)) {
      break;  // every point still waiting is farther than the worst of the beam
    }
    av_plane_mark(plane, h->dot[layer].items[c], "active");
    const AvInts *around = &h->links[layer].items[c];
    for (int k = 0; k < around->len; k++) {
      const int e = around->items[k];
      if (seen[e]) continue;
      seen[e] = true;
      measure(h, e, qx, qy, layer);
      if (beam.len < ef || nearer(h, e, av_last(&beam))) {
        put_in_order(h, &beam, e);
        put_in_order(h, &candidates, e);
        av_plane_mark(plane, h->dot[layer].items[e], "frontier");
        if (beam.len > ef) {
          const int dropped = av_pop(&beam);
          if (dropped != c) av_plane_mark(plane, h->dot[layer].items[dropped], "visited");
        }
      } else {
        av_plane_mark(plane, h->dot[layer].items[e], "visited");
      }
    }
    const bool kept = av_ints_contains(&beam, c);
    av_plane_mark(plane, h->dot[layer].items[c], kept ? "frontier" : "visited");
  }
  return beam;
}

// The top layer of a new point: one layer higher with probability 1/m, again and again.
static int toss_level(Hnsw *h) {
  int level = 0;
  while (level < h->layers - 1 && av_prng_next_int(h->prng, h->m) == 0) level++;
  return level;
}

static int capacity(const Hnsw *h, int layer) { return layer == 0 ? 2 * h->m : h->m; }

static void link_points(Hnsw *h, int a, int b, int layer) {
  av_push(&h->links[layer].items[a], b);
  av_push(&h->links[layer].items[b], a);
  const double xy[4] = {h->xs.items[a], h->ys.items[a], h->xs.items[b], h->ys.items[b]};
  av_plane_path(h->planes[layer], link_name(a, b), xy, 2, false, NULL);
}

static void unlink_points(Hnsw *h, int a, int b, int layer) {
  AvInts *from_a = &h->links[layer].items[a];
  AvInts *from_b = &h->links[layer].items[b];
  av_remove(from_a, av_ints_index(from_a, b));
  av_remove(from_b, av_ints_index(from_b, a));
  av_plane_path(h->planes[layer], link_name(a, b), NULL, 0, false, NULL);
}

// Link the new point p to e. If e then has too many links, it gives up its longest one.
static void connect(Hnsw *h, int p, int e, int layer) {
  link_points(h, p, e, layer);
  const AvInts *around = &h->links[layer].items[e];
  if (around->len > capacity(h, layer)) {
    int longest = around->items[0];
    for (int k = 0; k < around->len; k++) {
      const int other = around->items[k];
      if (between(h, e, other) >= between(h, e, longest)) longest = other;
    }
    unlink_points(h, e, longest, layer);
  }
}

static void reset_far(Hnsw *h) {
  h->far = AV_NEW(double, h->xs.len);
  for (int k = 0; k < h->xs.len; k++) h->far[k] = -1.0;
}

// Add a point: toss for its top layer, find its nearest neighbours in each of its layers, link to them.
static int hnsw_insert(Hnsw *h, double x, double y) {
  const int p = hnsw_size(h);
  av_push(&h->xs, x);
  av_push(&h->ys, y);
  const int level = toss_level(h);
  for (int layer = 0; layer < h->layers; layer++) {
    av_push(&h->links[layer], (AvInts){0});
    av_push(&h->dot[layer], -1);
  }
  for (int layer = level; layer >= 0; layer--) {
    h->dot[layer].items[p] = av_plane_add_labelled(h->planes[layer], x, y, name_of(p), "dot");
  }
  if (h->entry < 0) {
    h->entry = p;
    h->top = level;
    return p;
  }

  reset_far(h);
  AvInts nearest = {0};
  av_push(&nearest, h->entry);
  av_pause(h->t);  // the searches of an insertion are not shown; the query at the end is shown in full
  for (int layer = h->top; layer > level; layer--) nearest = search_layer(h, x, y, &nearest, 1, layer);
  av_resume(h->t);
  for (int layer = level < h->top ? level : h->top; layer >= 0; layer--) {
    av_pause(h->t);
    nearest = search_layer(h, x, y, &nearest, h->ef_construction, layer);
    av_resume(h->t);
    for (int i = 0; i < h->m && i < nearest.len; i++) connect(h, p, nearest.items[i], layer);
  }
  if (level > h->top) {
    h->entry = p;
    h->top = level;
  }
  return p;
}

// The up to `ef` nearest points the index finds for the query, nearest first.
static AvInts hnsw_search(Hnsw *h, double qx, double qy, int ef) {
  reset_far(h);
  h->measured = 0;
  for (int layer = h->top; layer >= 0; layer--) {
    h->marker[layer] = av_plane_add_labelled(h->planes[layer], qx, qy, "q", "diamond");
    av_plane_mark(h->planes[layer], h->marker[layer], "target");
  }
  AvInts nearest = {0};
  av_push(&nearest, h->entry);
  for (int layer = h->top; layer > 0; layer--) nearest = search_layer(h, qx, qy, &nearest, 1, layer);
  return search_layer(h, qx, qy, &nearest, ef, 0);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "In the beam");
  av_legend(t, "active", "Following its links");
  av_legend(t, "visited", "Measured and passed over");
  av_legend(t, "path", "Answer");
  av_legend(t, "done", "True nearest, missed");
  av_legend(t, "target", "Query");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Hnsw *index = hnsw_new(t, (int)av_get_int(input, "extent"), (int)av_get_int(input, "layers"),
                         (int)av_get_int(input, "m"), (int)av_get_int(input, "ef_construction"), &prng);
  const AvJson *points = av_get(input, "points");
  for (int k = 0; k < av_len(points); k++) {
    hnsw_insert(index, av_at_real(av_at(points, k), 0), av_at_real(av_at(points, k), 1));
  }
  av_set(t, "points", av_int(hnsw_size(index)));
  if (index->entry < 0) return;

  const double qx = av_at_real(av_get(input, "query"), 0);
  const double qy = av_at_real(av_get(input, "query"), 1);
  const int ef = (int)av_get_int(input, "ef");
  av_set(t, "ef", av_int(ef));
  const AvInts found = hnsw_search(index, qx, qy, ef);
  const int answer = found.items[0];
  av_plane_mark(index->planes[0], index->dot[0].items[answer], "path");

  // Brute force for comparison: measure every point. Only a strictly nearer one counts as a miss.
  const double *xs = index->xs.items;
  const double *ys = index->ys.items;
  int truth = answer;
  for (int p = 0; p < hnsw_size(index); p++) {
    const double dp = (xs[p] - qx) * (xs[p] - qx) + (ys[p] - qy) * (ys[p] - qy);
    const double dt = (xs[truth] - qx) * (xs[truth] - qx) + (ys[truth] - qy) * (ys[truth] - qy);
    if (dp < dt) truth = p;
  }
  av_set(t, "brute force measures", av_int(hnsw_size(index)));
  if (truth == answer) {
    av_notef(t, "%s is the true nearest neighbour, found after measuring %d of %d points", name_of(answer),
             index->measured, hnsw_size(index));
  } else {
    av_plane_mark(index->planes[0], index->dot[0].items[truth], "done");
    av_notef(t, "The search settled on %s, but %s is nearer: no link led from the beam to it", name_of(answer),
             name_of(truth));
  }
}

ALGOVIZ_TOPIC("language-models/hnsw", run);
