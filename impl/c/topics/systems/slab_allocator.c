// Slab allocator: memory for small objects of a few fixed sizes. Each size has a cache, and a
// cache takes whole pages, called slabs, each cut into equal slots for its objects. A cache keeps its
// slabs on three lists: full, partial and empty. An allocation uses a partial slab first, then an
// empty one, and only then takes a new page; a free can move a slab from full to partial or from
// partial to empty. Empty slabs stay with their cache, ready for reuse, until a reclaim gives their
// pages back.
#include "algoviz/topic.h"

typedef enum { FULL, PARTIAL, EMPTY } Kind;  // the lists of each cache
enum { SIZE = 0 };                           // column 0 of the pages table shows which cache owns the page

typedef struct {
  int page;
  const char **objects;  // the object in each slot, "" if it is free
  int slots;
} Slab;

static Slab *make_slab(int page, int slots) {
  Slab *slab = AV_NEW(Slab, 1);
  slab->page = page;
  slab->slots = slots;
  slab->objects = AV_NEW(const char *, slots > 0 ? slots : 1);
  for (int s = 0; s < slots; s++) slab->objects[s] = "";
  return slab;
}

static int free_slot(const Slab *slab) {
  for (int s = 0; s < slab->slots; s++) {
    if (slab->objects[s][0] == '\0') return s;
  }
  return slab->slots;
}

static int in_use(const Slab *slab) {
  int count = 0;
  for (int s = 0; s < slab->slots; s++) count += slab->objects[s][0] != '\0';
  return count;
}

static bool slab_full(const Slab *slab) { return free_slot(slab) == slab->slots; }

typedef AV_VEC(Slab *) SlabList;

typedef struct {
  const char *name;
  Slab *slab;
  int slot;
  int cache;
} Place;

typedef struct {
  const int *sizes;
  int ncaches;
  int page_size;
  AvTracer *t;
  AvBuckets *views[3];  // full, partial and empty slabs
  AvGrid *pages;
  SlabList (*lists)[3];  // cache -> list -> slabs, as on screen
  int *owner;            // the cache that owns each page, -1 if it is free
  int npages;
  AV_VEC(Place) where;   // object -> its slab, slot and cache
} SlabAllocator;

static SlabAllocator *new_allocator(const int *sizes, int ncaches, int page_size, int pages, AvTracer *t) {
  SlabAllocator *a = AV_NEW(SlabAllocator, 1);
  a->sizes = sizes;
  a->ncaches = ncaches;
  a->page_size = page_size;
  a->t = t;
  // One row of buckets per kind of list, with a bucket for each cache.
  const char **sizes_shown = AV_NEW(const char *, ncaches);
  for (int c = 0; c < ncaches; c++) sizes_shown[c] = av_format("%d", sizes[c]);
  const char *kinds[] = {"full", "partial", "empty"};
  for (int k = 0; k < 3; k++) {
    a->views[k] = av_labelled_buckets(t, av_format("%s slabs", kinds[k]), ncaches, sizes_shown);
  }
  const char **page_labels = AV_NEW(const char *, pages > 0 ? pages : 1);
  for (int p = 0; p < pages; p++) page_labels[p] = av_format("page %d", p);
  const int most = page_size / sizes[0];
  const char **slot_labels = AV_NEW(const char *, most + 1);
  slot_labels[0] = "size";
  for (int s = 0; s < most; s++) slot_labels[s + 1] = av_format("%d", s);
  a->pages = av_table(t, "pages", page_labels, pages, slot_labels, most + 1);
  a->lists = av_alloc(sizeof(SlabList[3]) * (size_t)ncaches);
  a->npages = pages;
  a->owner = AV_NEW(int, pages > 0 ? pages : 1);
  for (int p = 0; p < pages; p++) a->owner[p] = -1;
  return a;
}

static SlabList *list(SlabAllocator *a, int cache, Kind kind) { return &a->lists[cache][kind]; }

static int index_of(SlabAllocator *a, const Slab *slab, int cache, Kind kind) {
  const SlabList *slabs = list(a, cache, kind);
  for (int k = 0; k < slabs->len; k++) {
    if (slabs->items[k] == slab) return k;
  }
  return slabs->len;
}

// Move a slab from one of its cache's lists to the end of another.
static void move_slab(SlabAllocator *a, Slab *slab, int cache, Kind source, Kind target) {
  const int index = index_of(a, slab, cache, source);
  av_remove(list(a, cache, source), index);
  av_buckets_remove(a->views[source], cache, index);
  av_push(list(a, cache, target), slab);
  av_buckets_put_value_label(a->views[target], cache, slab->page, in_use(slab), av_format("p%d", slab->page));
}

// Update the count of objects in use shown beside a slab on its list.
static void show_count(SlabAllocator *a, const Slab *slab, int cache, Kind kind) {
  av_buckets_set_value(a->views[kind], cache, index_of(a, slab, cache, kind), in_use(slab));
}

// Take the lowest free page and cut it into slots for the cache's objects.
static Slab *new_slab(SlabAllocator *a, int cache) {
  int page = -1;
  for (int p = 0; p < a->npages; p++) {
    if (a->owner[p] < 0) {
      page = p;
      break;
    }
  }
  if (page < 0) return NULL;
  a->owner[page] = cache;
  Slab *slab = make_slab(page, a->page_size / a->sizes[cache]);
  av_grid_set(a->pages, page, SIZE, a->sizes[cache]);
  for (int slot = 0; slot < slab->slots; slot++) {
    av_grid_mark(a->pages, page, slot + 1, "frontier");  // a free slot
  }
  av_push(list(a, cache, EMPTY), slab);
  av_buckets_put_value_label(a->views[EMPTY], cache, page, 0, av_format("p%d", page));
  return slab;
}

// Place an object of `size` bytes in the smallest cache that fits it.
static bool alloc(SlabAllocator *a, const char *name, int size) {
  int cache = 0;
  while (cache < a->ncaches && a->sizes[cache] < size) cache++;
  if (cache == a->ncaches) {
    av_notef(a->t, "No cache holds objects of %d bytes: %s fails", size, name);
    return false;
  }
  av_set(a->t, "cache", av_int(a->sizes[cache]));
  av_buckets_probe(a->views[PARTIAL], cache);
  Slab *slab = NULL;
  if (list(a, cache, PARTIAL)->len > 0) {
    slab = list(a, cache, PARTIAL)->items[0];
  } else {
    av_buckets_probe(a->views[EMPTY], cache);
    if (list(a, cache, EMPTY)->len == 0 && new_slab(a, cache) == NULL) {
      av_notef(a->t, "Every page belongs to a slab and the %d-byte cache has no free slot: %s fails", a->sizes[cache],
               name);
      return false;
    }
    slab = list(a, cache, EMPTY)->items[0];
    move_slab(a, slab, cache, EMPTY, PARTIAL);
  }
  const int slot = free_slot(slab);
  slab->objects[slot] = name;
  av_grid_set_text(a->pages, slab->page, slot + 1, name);
  av_grid_mark(a->pages, slab->page, slot + 1, "done");
  bool replaced = false;
  for (int k = 0; k < a->where.len; k++) {
    if (strcmp(a->where.items[k].name, name) == 0) {
      a->where.items[k] = (Place){name, slab, slot, cache};
      replaced = true;
    }
  }
  if (!replaced) av_push(&a->where, (Place){name, slab, slot, cache});
  if (slab_full(slab)) {
    move_slab(a, slab, cache, PARTIAL, FULL);
  } else {
    show_count(a, slab, cache, PARTIAL);
  }
  return true;
}

// Give an object's slot back to its slab. A name that holds no object is ignored.
static void free_object(SlabAllocator *a, const char *name) {
  int found = -1;
  for (int k = 0; k < a->where.len; k++) {
    if (strcmp(a->where.items[k].name, name) == 0) found = k;
  }
  if (found < 0) return;
  const Place place = a->where.items[found];
  Slab *slab = place.slab;
  const int slot = place.slot;
  const int cache = place.cache;
  av_remove(&a->where, found);
  const bool was_full = slab_full(slab);
  slab->objects[slot] = "";
  av_grid_clear(a->pages, slab->page, slot + 1);
  av_grid_mark(a->pages, slab->page, slot + 1, "frontier");
  if (was_full) move_slab(a, slab, cache, FULL, PARTIAL);
  if (in_use(slab) == 0) {
    move_slab(a, slab, cache, PARTIAL, EMPTY);
  } else if (!was_full) {
    show_count(a, slab, cache, PARTIAL);
  }
}

// Give the pages of every empty slab back. Return how many were freed.
static int reclaim(SlabAllocator *a) {
  int freed = 0;
  for (int cache = 0; cache < a->ncaches; cache++) {
    av_buckets_probe(a->views[EMPTY], cache);
    while (list(a, cache, EMPTY)->len > 0) {
      Slab *slab = list(a, cache, EMPTY)->items[0];
      av_remove(list(a, cache, EMPTY), 0);
      av_buckets_remove(a->views[EMPTY], cache, 0);
      av_grid_clear(a->pages, slab->page, SIZE);
      for (int slot = 0; slot < slab->slots; slot++) av_grid_mark(a->pages, slab->page, slot + 1, "idle");
      a->owner[slab->page] = -1;
      freed++;
    }
  }
  av_notef(a->t, "Reclaim: %d empty slabs give their pages back", freed);
  return freed;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Free slot");
  av_legend(t, "done", "In use");
  const AvJson *sizes = av_get(input, "sizes");
  SlabAllocator *allocator = new_allocator(av_as_ints(sizes), av_len(sizes), (int)av_get_int(input, "page_size"),
                                           (int)av_get_int(input, "pages"), t);
  const AvJson *ops = av_get(input, "ops");
  for (int k = 0; k < av_len(ops); k++) {
    const AvJson *op = av_at(ops, k);
    const char *kind = av_at_str(op, 0);
    if (strcmp(kind, "alloc") == 0) {
      alloc(allocator, av_at_str(op, 1), (int)av_at_int(op, 2));
    } else if (strcmp(kind, "free") == 0) {
      free_object(allocator, av_at_str(op, 1));
    } else {
      reclaim(allocator);
    }
  }
}

ALGOVIZ_TOPIC("systems/slab-allocator", run);
