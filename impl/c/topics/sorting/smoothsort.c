// Smoothsort: heapsort over a row of Leonardo heaps; an input already in order takes only O(n).
#include "algoviz/topic.h"

enum { MAX_ORDERS = 64 };

// Leonardo numbers: L(0) = L(1) = 1, L(k) = L(k-1) + L(k-2) + 1. A heap of order k holds L(k) values.
static int LEONARDO[MAX_ORDERS];
static int LEONARDO_COUNT = 0;

static void leonardo_numbers(void) {
  if (LEONARDO_COUNT > 0) {
    return;
  }
  LEONARDO[0] = 1;
  LEONARDO[1] = 1;
  LEONARDO_COUNT = 2;
  while (LEONARDO[LEONARDO_COUNT - 1] < (1 << 30)) {
    LEONARDO[LEONARDO_COUNT] = LEONARDO[LEONARDO_COUNT - 1] + LEONARDO[LEONARDO_COUNT - 2] + 1;
    LEONARDO_COUNT++;
  }
}

// Let a[root] sink into its heap of order k until neither child is larger.
static void sift_down(AvArray *a, int root, int k) {
  while (k >= 2) {
    int right = root - 1;
    int left = right - LEONARDO[k - 2];
    int child = left;
    int child_order = k - 1;
    if (av_array_less(a, left, right)) {
      child = right;
      child_order = k - 2;
    }
    if (!av_array_less(a, root, child)) {
      break;
    }
    av_array_swap(a, root, child);
    root = child;
    k = child_order;
  }
}

// Heap h (root at `root`) has a new root. Move it left along the roots until the roots
// increase from left to right, then let it sink into the heap where it stops.
static void rectify(AvArray *a, const AvInts *orders, int h, int root) {
  while (h > 0) {
    int previous = root - LEONARDO[orders->items[h]];  // the root of the heap to the left
    int k = orders->items[h];
    int largest = root;  // the largest of this root and its two children
    if (k >= 2) {
      int right = root - 1;
      int left = right - LEONARDO[k - 2];
      if (av_array_less(a, largest, left)) {
        largest = left;
      }
      if (av_array_less(a, largest, right)) {
        largest = right;
      }
    }
    if (!av_array_less(a, largest, previous)) {
      break;
    }
    av_array_swap(a, previous, root);
    root = previous;
    h--;
  }
  sift_down(a, root, orders->items[h]);
}

// The brackets under the array, one per heap, named by the heap's order: L3 holds 5 values.
typedef struct {
  int lo[MAX_ORDERS];
  int hi[MAX_ORDERS];
} Ranges;

static void ranges_init(Ranges *r) {
  for (int k = 0; k < MAX_ORDERS; k++) {
    r->lo[k] = -1;
    r->hi[k] = -1;
  }
}

// Show the heaps `orders` laid out so that the last one ends at `end`. Only changes are recorded.
static void ranges_update(Ranges *r, AvArray *a, const AvInts *orders, int end) {
  Ranges next;
  ranges_init(&next);
  int start = end + 1;
  for (int i = orders->len - 1; i >= 0; i--) {
    int k = orders->items[i];
    next.hi[k] = start - 1;
    start -= LEONARDO[k];
    next.lo[k] = start;
  }
  for (int k = 0; k < LEONARDO_COUNT; k++) {  // first remove the brackets of heaps that are gone
    if (r->hi[k] >= 0 && next.hi[k] < 0) {
      av_array_range(a, av_format("L%d", k), 0, -1);
    }
  }
  for (int i = 0; i < orders->len; i++) {  // then draw new or moved ones, left to right
    int k = orders->items[i];
    if (next.lo[k] != r->lo[k] || next.hi[k] != r->hi[k]) {
      av_array_range(a, av_format("L%d", k), next.lo[k], next.hi[k]);
    }
  }
  *r = next;
}

static void smoothsort(AvArray *a, AvTracer *t) {
  leonardo_numbers();
  int n = av_array_size(a);
  // The array is a row of heaps, left to right, of strictly decreasing orders (except that the
  // last two may be orders 1 and 0). A heap of order k >= 2 is its root, at its right end, over a
  // heap of order k-1 (on the left) and a heap of order k-2 (just before the root).
  AvInts orders = {0};
  Ranges shown;
  ranges_init(&shown);
  av_note(t, "Grow: add each value as a new heap, or as the root over the last two heaps");
  for (int end = 0; end < n; end++) {
    int m = orders.len;
    if (m >= 2 && orders.items[m - 2] == orders.items[m - 1] + 1) {
      int k = av_last(&orders);
      orders.len--;
      av_last(&orders) = k + 2;  // the two last heaps and the new value make one heap
    } else if (m >= 1 && av_last(&orders) == 1) {
      av_push(&orders, 0);
    } else {
      av_push(&orders, 1);
    }
    ranges_update(&shown, a, &orders, end);
    rectify(a, &orders, orders.len - 1, end);
  }
  av_note(t, "Shrink: the largest root is at the end; take it off and expose its two subheaps");
  for (int end = n - 1; end >= 0; end--) {
    int k = av_last(&orders);
    orders.len--;
    av_array_mark(a, end, "done");
    if (k >= 2) {
      av_push(&orders, k - 1);
      av_push(&orders, k - 2);
      ranges_update(&shown, a, &orders, end - 1);
      int h = orders.len;
      rectify(a, &orders, h - 2, end - 1 - LEONARDO[k - 2]);
      rectify(a, &orders, h - 1, end - 1);
    } else {
      ranges_update(&shown, a, &orders, end - 1);
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  smoothsort(a, t);
}

ALGOVIZ_TOPIC("sorting/smoothsort", run);
