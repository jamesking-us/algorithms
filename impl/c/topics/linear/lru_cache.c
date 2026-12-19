// An LRU cache: a hash table finds a key at once, and a doubly linked list keeps the keys
// in order of use, so the least recently used one can be evicted when the cache is full.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// At most `capacity` keys with their values. Keys and values are integers.
//
// A table entry holds a key, its value and the key's node in the list. The traced table
// shows the first two; the nodes are kept beside it in `node_at`.
typedef struct {
  AvTracer *t;
  int capacity;
  AvBuckets *table;
  NodeList *node_at;  // node_at[bucket].items[i] goes with entry i
  AvNodes *nodes;
  AvNode *head;  // the most recently used key
  AvNode *tail;  // the least recently used key
  int size;
} LruCache;

static LruCache lru_cache(AvTracer *t, int capacity, int buckets) {
  LruCache cache = {t, capacity, av_buckets(t, "table", buckets), AV_NEW(NodeList, buckets), NULL, NULL, NULL, 0};
  cache.nodes = av_nodes(t, "list", "list");
  return cache;
}

// Hash the key and go to its bucket.
static int find_bucket(LruCache *cache, int key) {
  int count = av_buckets_count(cache->table);
  int bucket = (int)av_mod(key, count);
  av_set(cache->t, "hash", av_str(av_format("%d mod %d = %d", key, count, bucket)));
  av_buckets_probe(cache->table, bucket);
  return bucket;
}

// Where the key is in the bucket's chain, or -1.
static int position(LruCache *cache, int bucket, int key) {
  for (int i = 0; i < av_buckets_size(cache->table, bucket); i++) {
    if (av_buckets_key(cache->table, bucket, i) == key) {
      return i;
    }
  }
  return -1;
}

// Link a new node in before the head.
static void push_front(LruCache *cache, AvNode *node) {
  if (cache->head == NULL) {
    cache->tail = node;
    av_nodes_pointer(cache->nodes, "tail", cache->tail);
  } else {
    av_node_set_next(node, cache->head);
    av_node_set_prev(cache->head, node);
  }
  cache->head = node;
  av_nodes_pointer(cache->nodes, "head", cache->head);
}

// Unlink a node from where it is and link it in before the head. Nothing is searched for.
static void move_to_front(LruCache *cache, AvNode *node) {
  if (node == cache->head) {
    return;
  }
  AvNode *before = av_node_prev(node);
  AvNode *after = av_node_next(node);
  av_node_set_next(before, after);
  if (after == NULL) {
    cache->tail = before;
    av_nodes_pointer(cache->nodes, "tail", cache->tail);
  } else {
    av_node_set_prev(after, before);
  }
  av_node_set_prev(node, NULL);
  av_node_set_next(node, cache->head);
  av_node_set_prev(cache->head, node);
  cache->head = node;
  av_nodes_pointer(cache->nodes, "head", cache->head);
}

// Drop the least recently used key: the one in the tail node.
static void evict(LruCache *cache) {
  av_note(cache->t, "One key too many: evict the least recently used, at the tail");
  AvNode *node = cache->tail;
  int key = av_node_value(node);
  int bucket = find_bucket(cache, key);
  int i = position(cache, bucket, key);
  av_buckets_remove(cache->table, bucket, i);
  av_remove(&cache->node_at[bucket], i);
  cache->tail = av_node_prev(node);
  av_nodes_pointer(cache->nodes, "tail", cache->tail);
  if (cache->tail == NULL) {
    cache->head = NULL;
    av_nodes_pointer(cache->nodes, "head", cache->head);
  } else {
    av_node_set_next(cache->tail, NULL);
  }
  av_nodes_free(cache->nodes, node);
  cache->size--;
}

// The value cached for a key, stored in *out; false on a miss. A hit makes the key the most recently used.
static bool get(LruCache *cache, int key, int *out) {
  int bucket = find_bucket(cache, key);
  int i = position(cache, bucket, key);
  if (i == -1) {
    av_notef(cache->t, "Miss: %d is not in the cache", key);
    return false;
  }
  move_to_front(cache, cache->node_at[bucket].items[i]);
  *out = av_buckets_value(cache->table, bucket, i);
  return true;
}

// Cache a value for a key, making the key the most recently used.
static void put(LruCache *cache, int key, int value) {
  int bucket = find_bucket(cache, key);
  int i = position(cache, bucket, key);
  if (i != -1) {
    av_buckets_set_value(cache->table, bucket, i, value);
    move_to_front(cache, cache->node_at[bucket].items[i]);
    return;
  }
  av_buckets_put_value(cache->table, bucket, key, value);
  AvNode *node = av_nodes_create(cache->nodes, key);
  av_push(&cache->node_at[bucket], node);
  push_front(cache, node);
  cache->size++;
  if (cache->size > cache->capacity) {
    evict(cache);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  LruCache cache = lru_cache(t, (int)av_get_int(input, "capacity"), (int)av_get_int(input, "buckets"));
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

ALGOVIZ_TOPIC("linear/lru-cache", run);
