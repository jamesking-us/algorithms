// The skyline problem by divide and conquer: outline each half of the buildings, then merge the two outlines.
//
// A skyline is a list of key points (x, height): from x on, until the next key point, the outline
// is at that height. It always ends at height 0.
#include "algoviz/topic.h"

typedef struct {
  int x;
  int height;
} KeyPoint;

typedef AV_VEC(KeyPoint) KeyPoints;

// Draw a skyline as a staircase: up or down at each key point, then flat to the next one.
static void draw(AvPlane *plane, const char *name, const KeyPoints *key_points, const char *state) {
  double *steps = AV_NEW(double, 4 * key_points->len + 1);
  int height = 0;
  for (int k = 0; k < key_points->len; k++) {
    const int x = key_points->items[k].x, h = key_points->items[k].height;
    steps[4 * k] = x;
    steps[4 * k + 1] = height;
    steps[4 * k + 2] = x;
    steps[4 * k + 3] = h;
    height = h;
  }
  av_plane_path(plane, name, steps, 2 * key_points->len, false, state);
}

// Computes the outline of a row of rectangular buildings and draws each merge on the plane.
typedef struct {
  AvPlane *plane;
  AvTracer *t;
  const int *const *buildings;  // left, right, height
} Skyline;

// Sweep both skylines from left to right. At each key point the outline is the taller of the two.
static KeyPoints merge(Skyline *s, const KeyPoints *first, const KeyPoints *second) {
  AvPlane *plane = s->plane;
  draw(plane, "left skyline", first, "frontier");
  draw(plane, "right skyline", second, "pivot");
  av_plane_path(plane, "merged", NULL, 0, false, NULL);
  KeyPoints merged = {0};
  int first_height = 0;  // the height of each skyline just right of the sweep line
  int second_height = 0;
  int i = 0;
  int j = 0;
  while (i < first->len || j < second->len) {
    // The next key point of either skyline; at a shared x, both move on together.
    int x;
    if (j == second->len || (i < first->len && first->items[i].x < second->items[j].x)) {
      x = first->items[i].x;
      first_height = first->items[i].height;
      i++;
    } else if (i == first->len || second->items[j].x < first->items[i].x) {
      x = second->items[j].x;
      second_height = second->items[j].height;
      j++;
    } else {
      x = first->items[i].x;
      first_height = first->items[i].height;
      second_height = second->items[j].height;
      i++;
      j++;
    }
    const double sweep[] = {x, av_plane_y_min(plane), x, av_plane_y_max(plane)};
    av_plane_path(plane, "sweep", sweep, 2, false, "active");
    const int height = first_height > second_height ? first_height : second_height;
    av_set(s->t, "left height", av_int(first_height));
    av_set(s->t, "right height", av_int(second_height));
    if (merged.len == 0 || av_last(&merged).height != height) {
      // The outline changes height here: a new key point.
      const int before = merged.len == 0 ? 0 : av_last(&merged).height;
      av_push(&merged, (KeyPoint){x, height});
      av_plane_extend(plane, "merged", x, before);
      av_plane_extend(plane, "merged", x, height);
    }
  }
  av_plane_path(plane, "sweep", NULL, 0, false, NULL);
  return merged;
}

// The skyline of buildings lo..hi.
static KeyPoints outline(Skyline *s, int lo, int hi) {
  av_enter_with(s->t, "skyline", {"lo", av_int(lo)}, {"hi", av_int(hi)});
  KeyPoints result = {0};
  if (lo == hi) {
    const int *b = s->buildings[lo];
    av_push(&result, (KeyPoint){b[0], b[2]});  // one building: up at its left wall, down at its right
    av_push(&result, (KeyPoint){b[1], 0});
  } else {
    const int mid = (lo + hi) / 2;
    const KeyPoints first = outline(s, lo, mid);
    const KeyPoints second = outline(s, mid + 1, hi);
    result = merge(s, &first, &second);
  }
  av_exit(s->t);
  return result;
}

// Return the key points of the outline of the buildings, each given as {left, right, height}.
static KeyPoints skyline(AvPlane *plane, AvTracer *t, const int *const *buildings, int count) {
  for (int k = 0; k < count; k++) {
    const int left = buildings[k][0];
    const int right = buildings[k][1];
    const int height = buildings[k][2];
    const double xy[] = {left, 0, right, 0, right, height, left, height};
    av_plane_path(plane, av_format("building %d", k), xy, 4, true, "rejected");
  }
  if (count == 0) return (KeyPoints){0};
  Skyline sky = {plane, t, buildings};
  const KeyPoints result = outline(&sky, 0, count - 1);
  av_plane_path(plane, "left skyline", NULL, 0, false, NULL);
  av_plane_path(plane, "right skyline", NULL, 0, false, NULL);
  av_plane_path(plane, "merged", NULL, 0, false, NULL);
  draw(plane, "skyline", &result, "path");
  av_set(t, "key points", av_int(result.len));
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "city", av_get(input, "plane"));
  const AvJson *list = av_get(input, "buildings");
  const int count = av_len(list);
  const int **buildings = AV_NEW(const int *, count);
  for (int k = 0; k < count; k++) buildings[k] = av_as_ints(av_at(list, k));
  skyline(plane, t, buildings, count);
}

ALGOVIZ_TOPIC("recursion/skyline-problem", run);
