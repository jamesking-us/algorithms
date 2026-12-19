// An LFU cache: when it is full, it evicts the key that has been used least often, and among
// those the one that has gone longest without being used. Every operation takes constant time.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// At most `capacity` keys with their values, for a capacity of at least 1. Keys and values are integers.
//
// A table entry holds a key, its value, how often the key has been used, and the key's node.
// The traced table shows the first two; the others are kept beside it in `uses_at` and `node_at`.
//
// For every number of uses there is a doubly linked list of the keys used that often, from
// the least to the most recently used. Each list starts with a header node that holds no
// key, so that linking and unlinking never meet an empty list: `newer` links lead from the
// header down the list and `parent` links lead back.
typedef struct {
  AvTracer *t;
  int capacity;
  AvBuckets *table;
  // uses_at[bucket].items[i] and node_at[bucket].items[i] go with entry i of the bucket.
  AvInts *uses_at;
  NodeList *node_at;
  AvNodes *nodes;
  NodeList headers;  // headers.items[u - 1] starts the list of the keys used u times
  NodeList last;     // last.items[u - 1] ends that list: its header, while the list is empty
  int least;         // the smallest number of uses of any key in the cache
  int size;
} LfuCache;

// Start the list for one more use than the longest-used key has had so far.
static void add_list(LfuCache *cache) {
  int uses = cache->headers.len + 1;
  AvNode *header = av_nodes_create_label(cache->nodes, uses, av_format("×%d", uses));
  av_push(&cache->headers, header);
  av_push(&cache->last, header);
}

static LfuCache lfu_cache(AvTracer *t, int capacity, int buckets) {
  LfuCache cache = {0};
  cache.t = t;
  cache.capacity = capacity;
  cache.table = av_buckets(t, "table", buckets);
  cache.uses_at = AV_NEW(AvInts, buckets);
  cache.node_at = AV_NEW(NodeList, buckets);
  cache.nodes = av_nodes(t, "lists", "tree");
  add_list(&cache);
  return cache;
}

// Hash the key and go to its bucket.
static int find_bucket(LfuCache *cache, int key) {
  int count = av_buckets_count(cache->table);
  int bucket = (int)av_mod(key, count);
  av_set(cache->t, "hash", av_str(av_format("%d mod %d = %d", key, count, bucket)));
  av_buckets_probe(cache->table, bucket);
  return bucket;
}

// Where the key is in the bucket's chain, or -1.
static int position(LfuCache *cache, int bucket, int key) {
  for (int i = 0; i < av_buckets_size(cache->table, bucket); i++) {
    if (av_buckets_key(cache->table, bucket, i) == key) {
      return i;
    }
  }
  return -1;
}

// Remember the smallest number of uses of any key.
static void set_least(LfuCache *cache, int uses) {
  if (uses != cache->least) {
    cache->least = uses;
    av_set(cache->t, "least uses", av_int(uses));
  }
}

// Link a node in at the end of the list for `uses`: it is the most recently used key there.
static void append(LfuCache *cache, AvNode *node, int uses) {
  AvNode *last = cache->last.items[uses - 1];
  av_node_set_child(last, "newer", node);
  av_node_set_parent(node, last);
  cache->last.items[uses - 1] = node;
}

// Join the two neighbours of a node that leaves the list for `uses`. Nothing is searched for.
static void close_gap(LfuCache *cache, AvNode *before, AvNode *after, int uses) {
  av_node_set_child(before, "newer", after);
  if (after == NULL) {
    cache->last.items[uses - 1] = before;
  } else {
    av_node_set_parent(after, before);
  }
}

// Count one more use of an entry: move its node to the end of the next list.
static void use(LfuCache *cache, int bucket, int i) {
  AvNode *node = cache->node_at[bucket].items[i];
  int uses = cache->uses_at[bucket].items[i];
  AvNode *before = av_node_parent(node);
  AvNode *after = av_node_child(node, "newer");
  if (uses == cache->headers.len) {
    add_list(cache);
  }
  append(cache, node, uses + 1);  // join the next list first, then close the gap in the old one
  close_gap(cache, before, after, uses);
  if (after != NULL) {
    av_node_set_child(node, "newer", NULL);
  }
  cache->uses_at[bucket].items[i] = uses + 1;
  if (uses == cache->least && cache->last.items[uses - 1] == cache->headers.items[uses - 1]) {
    set_least(cache, uses + 1);  // that was the last of the least used keys
  }
}

// Drop the first key of the list for the smallest number of uses.
static void evict(LfuCache *cache) {
  av_note(cache->t, "The cache is full: of the keys used least often, evict the least recently used");
  AvNode *node = av_node_child(cache->headers.items[cache->least - 1], "newer");
  av_node_mark(node, "rejected");
  int key = av_node_value(node);
  int bucket = find_bucket(cache, key);
  int i = position(cache, bucket, key);
  av_buckets_remove(cache->table, bucket, i);
  av_remove(&cache->uses_at[bucket], i);
  av_remove(&cache->node_at[bucket], i);
  close_gap(cache, cache->headers.items[cache->least - 1], av_node_child(node, "newer"), cache->least);
  av_nodes_free(cache->nodes, node);
  cache->size--;
}

// The value cached for a key, stored in *out; false on a miss. A hit counts as one more use of the key.
static bool get(LfuCache *cache, int key, int *out) {
  int bucket = find_bucket(cache, key);
  int i = position(cache, bucket, key);
  if (i == -1) {
    av_notef(cache->t, "Miss: %d is not in the cache", key);
    return false;
  }
  use(cache, bucket, i);
  *out = av_buckets_value(cache->table, bucket, i);
  return true;
}

// Cache a value for a key. Changing the value of a cached key counts as a use of it.
static void put(LfuCache *cache, int key, int value) {
  int bucket = find_bucket(cache, key);
  int i = position(cache, bucket, key);
  if (i != -1) {
    av_buckets_set_value(cache->table, bucket, i, value);
    use(cache, bucket, i);
    return;
  }
  if (cache->size == cache->capacity) {
    evict(cache);  // before the new key goes in: with its single use, it would be the victim itself
  }
  av_buckets_put_value(cache->table, bucket, key, value);
  AvNode *node = av_nodes_create(cache->nodes, key);
  av_push(&cache->uses_at[bucket], 1);
  av_push(&cache->node_at[bucket], node);
  append(cache, node, 1);
  set_least(cache, 1);
  cache->size++;
}

static void run(const AvJson *input, AvTracer *t) {
  LfuCache cache = lfu_cache(t, (int)av_get_int(input, "capacity"), (int)av_get_int(input, "buckets"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int key = (int)av_at_int(operation, 1);
    int value;
    if (strcmp(name, "get") == 0) {
      get(&cache, key, &value);
    } else if (strcmp(name, "put") == 0) {
      put(&cache, key, (int)av_at_int(operation, 2));
    }
  }
}

ALGOVIZ_TOPIC("linear/lfu-cache", run);
