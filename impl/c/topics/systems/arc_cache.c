// Adaptive replacement cache (ARC): a cache of c pages split between T1, pages seen once lately,
// and T2, pages seen at least twice. Two ghost lists, B1 and B2, remember the pages recently evicted
// from each. A miss that finds its page in a ghost list shows which side was evicted too soon, and
// moves the target size p of T1 towards that side.
#include "algoviz/topic.h"

typedef enum { HIT, GHOST, MISS } Outcome;

// One of ARC's four lists, least recently used first, drawn as a linked list.
typedef struct {
  AvNodes *nodes;
  AvNode *label;
  AvNode **items;
  int size;
} PageList;

static PageList new_page_list(AvTracer *t, const char *name, int capacity) {
  PageList list = {av_nodes(t, name, "list"), NULL, AV_NEW(AvNode *, capacity + 1), 0};
  // The first node only carries the list's name; the pages hang off it.
  list.label = av_nodes_create_label(list.nodes, 0, name);
  av_nodes_pointer(list.nodes, "head", list.label);
  return list;
}

// Where the page is in the list, or -1. A cache finds it with a hash table, so this is not traced.
static int list_find(const PageList *list, int page) {
  for (int i = 0; i < list->size; i++) {
    if (av_node_peek(list->items[i]) == page) return i;
  }
  return -1;
}

// Add a page at the most recently used end.
static void list_push(PageList *list, int page) {
  AvNode *node = av_nodes_create(list->nodes, page);
  AvNode *last = list->size == 0 ? list->label : list->items[list->size - 1];
  av_node_set_next(last, node);
  list->items[list->size++] = node;
}

// Take out the page at position i (0 is the least recently used) and return it.
static int list_remove(PageList *list, int i) {
  AvNode *node = list->items[i];
  for (int k = i; k + 1 < list->size; k++) list->items[k] = list->items[k + 1];
  list->size--;
  int page = av_node_peek(node);
  AvNode *before = i > 0 ? list->items[i - 1] : list->label;
  av_node_set_next(before, av_node_next(node));
  av_nodes_free(list->nodes, node);
  return page;
}

typedef struct {
  AvTracer *t;
  int c;
  int p;  // the target size of T1
  PageList t1;
  PageList t2;
  PageList b1;
  PageList b2;
} Arc;

// Each list holds at most `bound` pages.
static Arc new_arc(AvTracer *t, int capacity, int bound) {
  Arc arc = {t, capacity, 0, {0}, {0}, {0}, {0}};
  arc.t1 = new_page_list(t, "T1", bound);
  arc.t2 = new_page_list(t, "T2", bound);
  arc.b1 = new_page_list(t, "B1", bound);
  arc.b2 = new_page_list(t, "B2", bound);
  av_set(t, "p", av_int(arc.p));
  return arc;
}

// Evict from the cache: from T1 if it is over its target p, otherwise from T2. The page
// is remembered at the recent end of the matching ghost list.
static void replace(Arc *arc, bool in_b2) {
  int size = arc->t1.size;
  if (size > 0 && (size > arc->p || (in_b2 && size == arc->p))) {
    list_push(&arc->b1, list_remove(&arc->t1, 0));
  } else {
    list_push(&arc->b2, list_remove(&arc->t2, 0));
  }
}

// Serve one reference. Return HIT, GHOST (a miss remembered by a ghost list) or MISS.
static Outcome request(Arc *arc, int page) {
  int i = list_find(&arc->t1, page);
  if (i >= 0) {
    list_remove(&arc->t1, i);  // seen twice now: it moves to T2
    list_push(&arc->t2, page);
    return HIT;
  }
  i = list_find(&arc->t2, page);
  if (i >= 0) {
    list_remove(&arc->t2, i);
    list_push(&arc->t2, page);
    return HIT;
  }

  i = list_find(&arc->b1, page);
  if (i >= 0) {
    // Evicted from T1 too soon: T1 should be bigger.
    int delta = arc->b1.size >= arc->b2.size ? 1 : arc->b2.size / arc->b1.size;
    arc->p = arc->p + delta < arc->c ? arc->p + delta : arc->c;
    av_set(arc->t, "p", av_int(arc->p));
    replace(arc, false);
    list_remove(&arc->b1, i);
    list_push(&arc->t2, page);
    return GHOST;
  }
  i = list_find(&arc->b2, page);
  if (i >= 0) {
    // Evicted from T2 too soon: T2 should be bigger, so T1 smaller.
    int delta = arc->b2.size >= arc->b1.size ? 1 : arc->b1.size / arc->b2.size;
    arc->p = arc->p - delta > 0 ? arc->p - delta : 0;
    av_set(arc->t, "p", av_int(arc->p));
    replace(arc, true);
    list_remove(&arc->b2, i);
    list_push(&arc->t2, page);
    return GHOST;
  }

  // A page not seen lately. Make room, and keep the ghost lists within their bounds.
  if (arc->t1.size + arc->b1.size == arc->c) {
    if (arc->t1.size < arc->c) {
      list_remove(&arc->b1, 0);
      replace(arc, false);
    } else {
      list_remove(&arc->t1, 0);  // B1 is empty and T1 fills the cache: its oldest page is forgotten
    }
  } else {
    int total = arc->t1.size + arc->t2.size + arc->b1.size + arc->b2.size;
    if (total >= arc->c) {
      if (total == 2 * arc->c) list_remove(&arc->b2, 0);
      replace(arc, false);
    }
  }
  list_push(&arc->t1, page);
  return MISS;
}

// One reference to a plain LRU cache, least recently used first. Untraced. Return whether it hit.
static bool lru_step(int *recent, int *size, int page, int capacity) {
  int found = -1;
  for (int k = 0; k < *size; k++) {
    if (recent[k] == page) {
      found = k;
      break;
    }
  }
  bool hit = found >= 0;
  int from = hit ? found : (*size == capacity ? 0 : -1);
  if (from >= 0 && *size > 0) {
    for (int k = from; k + 1 < *size; k++) recent[k] = recent[k + 1];
    (*size)--;
  }
  recent[(*size)++] = page;
  return hit;
}

// Serve the references with ARC and with LRU, side by side. Return the hits of each.
static int *compare(const int *references, int count, int capacity, AvTracer *t) {
  const char **columns = AV_NEW(const char *, count > 0 ? count : 1);
  for (int now = 0; now < count; now++) columns[now] = av_format("%d", references[now]);
  static const char *const rows[] = {"ARC", "LRU"};
  AvGrid *table = av_table(t, "hits", rows, 2, columns, count);
  static const char *const series[] = {"p", "T1 size"};
  AvPlot *chart = av_plot(t, "target", series, 2, "reference", "pages");
  Arc cache = new_arc(t, capacity, count);
  int *recent = AV_NEW(int, (capacity > count ? capacity : count) + 1);
  int recent_size = 0;
  int *hits = AV_NEW(int, 2);
  for (int now = 0; now < count; now++) {
    int page = references[now];
    Outcome outcome = request(&cache, page);
    av_grid_set(table, 0, now, page);
    if (outcome == HIT) {
      hits[0]++;
      av_set(t, "ARC hits", av_int(hits[0]));
      av_grid_mark(table, 0, now, "target");
    } else {
      av_grid_mark(table, 0, now, outcome == GHOST ? "pivot" : "frontier");
    }
    av_grid_set(table, 1, now, page);
    if (lru_step(recent, &recent_size, page, capacity)) {
      hits[1]++;
      av_set(t, "LRU hits", av_int(hits[1]));
      av_grid_mark(table, 1, now, "target");
    } else {
      av_grid_mark(table, 1, now, "frontier");
    }
    av_plot_add(chart, "p", now, cache.p);
    av_plot_add(chart, "T1 size", now, cache.t1.size);
  }
  return hits;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Hit");
  av_legend(t, "frontier", "Miss");
  av_legend(t, "pivot", "Ghost hit");
  compare(av_as_ints(av_get(input, "references")), av_len(av_get(input, "references")),
          (int)av_get_int(input, "capacity"), t);
}

ALGOVIZ_TOPIC("systems/arc-cache", run);
