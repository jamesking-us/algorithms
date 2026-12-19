// Learned index: a model of "where in the sorted array is this key?" in place of a search tree.
//
// Fit a straight line of position against key by least squares and record the largest error it makes on
// the stored keys. A lookup predicts a position and binary-searches only the window of that many slots
// either side. The two-stage version uses the first line to choose one of a few second-stage lines, each
// fitted to its own stretch of keys and each with its own, smaller, error bound.
#include "algoviz/topic.h"

enum { KEYS_COLUMN, ERROR_COLUMN };  // columns of the models table

// position = slope * key + intercept, fitted to `count` keys, and wrong by at most `error` slots on them.
typedef struct {
  double slope;
  double intercept;
  int count;
  int error;
} Line;

typedef AV_VEC(Line) Lines;

// The slot the line predicts for a key, rounded and kept inside an array of `size` slots.
static int predict(const Line *line, int key, int size) {
  const double p = line->slope * key + line->intercept;
  if (p <= 0.0) return 0;
  if (p >= size - 1) return size - 1;
  return (int)(p + 0.5);
}

// The least-squares line through the points (keys[i], i) for the `count` slots from `first` on.
static Line fit(const int *keys, int first, int count, int size) {
  if (count == 0) return (Line){0};
  double mean_key = 0.0;
  double mean_slot = 0.0;
  for (int i = first; i < first + count; i++) {
    mean_key += keys[i];
    mean_slot += i;
  }
  mean_key /= count;
  mean_slot /= count;
  double spread = 0.0;    // the sum of (key - mean)^2
  double together = 0.0;  // the sum of (key - mean) * (slot - mean)
  for (int i = first; i < first + count; i++) {
    const int key = keys[i];
    spread += (key - mean_key) * (key - mean_key);
    together += (key - mean_key) * (i - mean_slot);
  }
  const double slope = spread > 0.0 ? together / spread : 0.0;
  Line line = {slope, mean_slot - slope * mean_key, count, 0};
  for (int i = first; i < first + count; i++) {
    const int guess = predict(&line, keys[i], size);
    const int miss = i > guess ? i - guess : guess - i;
    if (miss > line.error) line.error = miss;
  }
  return line;
}

typedef struct {
  AvTracer *t;
  AvPlane *plane;
  int stages;
  int leaves;
  int size;
  AvArray *keys;
  AvGrid *models;
  AvInts points;
  Line root;
  Lines leaf_lines;
  int trained_size;
  int stale;        // inserts since the models were fitted
  int slack;        // how many of those the error bounds have been widened for
  int probes[3];    // by binary search, by the one line, by the two stages
  AvInts marked;    // slots marked as found or missed
} LearnedIndex;

// The keys stored now, in slot order.
static int *stored(const LearnedIndex *index) {
  int *keys = AV_NEW(int, index->size);
  for (int i = 0; i < index->size; i++) keys[i] = av_array_peek(index->keys, i);
  return keys;
}

// The line between two keys, moved up by `shift` slots, for drawing: x0, y0, x1, y1.
static double *segment(const Line *line, int low, int high, int shift) {
  double *ends = AV_NEW(double, 4);
  ends[0] = low;
  ends[1] = line->slope * low + line->intercept + shift;
  ends[2] = high;
  ends[3] = line->slope * high + line->intercept + shift;
  return ends;
}

static void show_root(LearnedIndex *index) {
  const int *keys = stored(index);
  const int bound = index->root.error + index->slack;
  int front = keys[0];
  int back = keys[index->size - 1];
  av_grid_set(index->models, 0, KEYS_COLUMN, index->root.count);
  av_grid_set(index->models, 0, ERROR_COLUMN, bound);
  av_plane_path(index->plane, "line", segment(&index->root, front, back, 0), 2, false, "active");
  av_plane_path(index->plane, "upper bound", segment(&index->root, front, back, bound), 2, false, "frontier");
  av_plane_path(index->plane, "lower bound", segment(&index->root, front, back, -bound), 2, false, "frontier");
}

// The second-stage line the first line sends a key to.
static int leaf_of(const LearnedIndex *index, int key) {
  return predict(&index->root, key, index->trained_size) * index->leaves / index->trained_size;
}

// Fit the line to the keys as they are now and, with two stages, a line for each leaf.
static void train(LearnedIndex *index) {
  const int *keys = stored(index);
  index->trained_size = index->size;
  index->stale = 0;
  index->slack = 0;
  index->root = fit(keys, 0, index->size, index->size);
  show_root(index);
  index->leaf_lines.len = 0;
  if (index->stages == 2) {
    // The first line is never steeper downhill than flat, so the keys of one leaf are next to each other.
    int start = 0;
    for (int leaf = 0; leaf < index->leaves; leaf++) {
      int end = start;
      while (end < index->size && leaf_of(index, keys[end]) == leaf) end++;
      const Line line = fit(keys, start, end - start, index->size);
      av_push(&index->leaf_lines, line);
      av_grid_set(index->models, 1 + leaf, KEYS_COLUMN, line.count);
      av_grid_set(index->models, 1 + leaf, ERROR_COLUMN, line.error);
      for (int i = start; i < end; i++) {
        av_plane_group(index->plane, index->points.items[i], leaf);
      }
      const char *name = av_format("leaf %d", leaf);
      if (end > start) {
        av_plane_path(index->plane, name, segment(&line, keys[start], keys[end - 1], 0), 2, false, "path");
      } else {
        av_plane_path(index->plane, name, NULL, 0, false, NULL);
      }
      start = end;
    }
  }
}

// Binary search for the key in slots lo..hi. Returns its slot, or -1, and sets *probes_out to the number of
// keys looked at.
static int search(LearnedIndex *index, const char *name, int key, int lo, int hi, int *probes_out) {
  int probes = 0;
  int found = -1;
  av_array_range(index->keys, name, lo, hi);
  while (lo <= hi && found < 0) {
    const int mid = (lo + hi) / 2;
    probes++;
    const int value = av_array_get(index->keys, mid);
    if (value == key) {
      found = mid;
    } else if (value < key) {
      lo = mid + 1;
      av_array_range(index->keys, name, lo, hi);
    } else {
      hi = mid - 1;
      av_array_range(index->keys, name, lo, hi);
    }
  }
  av_array_range(index->keys, name, 0, -1);
  *probes_out = probes;
  return found;
}

// Predict a slot for the key and search only within `bound` slots of it.
static int window(LearnedIndex *index, const char *name, int key, const Line *line, int bound, int *probes_out) {
  const int guess = predict(line, key, index->size);
  av_array_pointer(index->keys, "predicted", guess);
  const int lo = guess - bound > 0 ? guess - bound : 0;
  const int hi = guess + bound < index->size - 1 ? guess + bound : index->size - 1;
  const int result = search(index, name, key, lo, hi, probes_out);
  av_array_pointer(index->keys, "predicted", -1);
  return result;
}

static const char *const ONE_MODEL[] = {"line"};

static LearnedIndex *learned_index(const int *keys, int count, int capacity, int stages, int leaves, AvPlane *plane,
                                   AvTracer *t) {
  LearnedIndex *index = AV_NEW(LearnedIndex, 1);
  index->t = t;
  index->plane = plane;
  index->stages = stages;
  index->leaves = leaves;
  index->size = count;
  int *slots = AV_NEW(int, capacity);
  for (int i = 0; i < count; i++) slots[i] = keys[i];
  index->keys = av_array(t, "keys", slots, capacity);
  // The table of models, made after the array has been given its extent.
  if (capacity > count) {
    av_array_extent(index->keys, count, capacity);
  }
  const char *const columns[] = {"keys", "max error"};
  if (stages != 2) {
    index->models = av_table(t, "models", ONE_MODEL, 1, columns, 2);
  } else {
    const char **rows = AV_NEW(const char *, leaves + 1);
    rows[0] = "one line";
    for (int leaf = 0; leaf < leaves; leaf++) rows[1 + leaf] = av_format("leaf %d", leaf);
    index->models = av_table(t, "models", rows, leaves + 1, columns, 2);
  }
  for (int i = 0; i < count; i++) {
    av_push(&index->points, av_plane_add(plane, keys[i], i));
  }
  train(index);
  return index;
}

// Look the key up by binary search, by the one line and, with two stages, by a leaf's line.
static void lookup(LearnedIndex *index, int key) {
  AvTracer *t = index->t;
  av_set(t, "looking for", av_int(key));
  int answers[3];
  int count = 0;
  int probes;
  int found = search(index, "binary search", key, 0, index->size - 1, &probes);
  answers[count++] = found;
  index->probes[0] += probes;
  av_set(t, "probes: binary search", av_int(index->probes[0]));
  found = window(index, "one line", key, &index->root, index->root.error + index->slack, &probes);
  answers[count++] = found;
  index->probes[1] += probes;
  av_set(t, "probes: one line", av_int(index->probes[1]));
  if (index->stages == 2) {
    const Line line = index->leaf_lines.items[leaf_of(index, key)];
    if (line.count == 0) {
      found = -1;  // no stored key is sent to this leaf, so this one is not stored
      probes = 0;
    } else {
      found = window(index, "two stages", key, &line, line.error, &probes);
    }
    answers[count++] = found;
    index->probes[2] += probes;
    av_set(t, "probes: two stages", av_int(index->probes[2]));
  }
  if (answers[count - 1] >= 0) {
    av_array_mark(index->keys, answers[count - 1], "done");
    av_push(&index->marked, answers[count - 1]);
  } else if (answers[0] >= 0) {
    av_array_mark(index->keys, answers[0], "target");
    av_push(&index->marked, answers[0]);
    av_notef(t, "%d is stored in slot %d, but the model looked only where its old error bound allowed: the key is missed",
             key, answers[0]);
  }
}

// Put a new key in its sorted place. Every later key moves up one slot, and the models know nothing of it.
static void insert_key(LearnedIndex *index, int key) {
  for (int k = 0; k < index->marked.len; k++) {
    av_array_mark(index->keys, index->marked.items[k], "idle");  // the marks would stay behind while the keys move on
  }
  index->marked.len = 0;
  int at = 0;
  while (at < index->size && av_array_peek(index->keys, at) < key) at++;
  for (int i = index->size; i > at; i--) {
    av_array_set(index->keys, i, av_array_peek(index->keys, i - 1));
  }
  av_array_set(index->keys, at, key);
  index->size++;
  for (int i = at; i < index->points.len; i++) {
    const int point = index->points.items[i];
    av_plane_move(index->plane, point, av_plane_x(index->plane, point), i + 1);
  }
  const int added = av_plane_add(index->plane, key, at);
  av_insert(&index->points, at, added);
  index->stale++;
  if (index->stages == 2) {
    av_note(index->t, "A leaf's bound says nothing about a new key at its edge, so the two-stage model is fitted again");
    train(index);
  }
}

// Allow for the inserts since training: each moved a stored key by at most one slot.
static void widen(LearnedIndex *index) {
  index->slack = index->stale;
  show_root(index);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Fitted line");
  av_legend(t, "frontier", "Error bound");
  av_legend(t, "path", "Second-stage line");
  av_legend(t, "done", "Found");
  av_legend(t, "target", "Stored, but missed");
  const AvJson *operations = av_get(input, "operations");
  int inserts = 0;
  for (int k = 0; k < av_len(operations); k++) {
    if (strcmp(av_at_str(av_at(operations, k), 0), "insert") == 0) inserts++;
  }
  AvPlane *plane = av_plane(t, "positions", av_get(input, "plane"));
  const AvJson *keys = av_get(input, "keys");
  int count = av_len(keys);
  LearnedIndex *index = learned_index(av_as_ints(keys), count, count + inserts, (int)av_get_int(input, "stages"),
                                      (int)av_get_int(input, "leaves"), plane, t);
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *kind = av_at_str(operation, 0);
    if (strcmp(kind, "lookup") == 0) {
      lookup(index, (int)av_at_int(operation, 1));
    } else if (strcmp(kind, "insert") == 0) {
      const int key = (int)av_at_int(operation, 1);
      av_notef(t, "Insert %d: the keys after it each move up one slot", key);
      insert_key(index, key);
    } else if (strcmp(kind, "widen") == 0) {
      av_notef(t, "Widen the error bound by %d, the number of inserts since the line was fitted", index->stale);
      widen(index);
    } else if (strcmp(kind, "retrain") == 0) {
      av_note(t, "Fit the model again to the keys as they are now");
      train(index);
    }
  }
}

ALGOVIZ_TOPIC("searching/learned-index", run);
