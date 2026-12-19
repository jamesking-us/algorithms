// A skip list: a sorted linked list with express lanes, built by tossing coins.
#include "algoviz/topic.h"

// The name of the link at each level. Level 0 is the ordinary list; the others are express lanes.
static const char *const links[] = {"next", "L1", "L2", "L3"};

// Sorted keys in a linked list where some nodes also link far ahead.
//
// Every node is on level 0. Each node is also on level 1 with probability one half, on
// level 2 with probability one quarter, and so on, decided by coin tosses when it is made.
typedef struct {
  AvTracer *t;
  int max_height;
  AvPrng *prng;
  AvNodes *nodes;
  AvNode *head;
  int height;  // the number of levels in use
} SkipList;

static SkipList skip_list(AvTracer *t, int max_height, AvPrng *prng) {
  SkipList list = {t, max_height, prng, av_nodes(t, "list", "list"), NULL, 1};
  // A node before every key, tall enough to start every lane.
  list.head = av_nodes_create_label(list.nodes, 0, "start");
  av_nodes_pointer(list.nodes, "head", list.head);
  return list;
}

// At each level, the last node whose key is less than `key`. Found from the top lane down.
static AvNode **predecessors(SkipList *list, int key) {
  AvNode **before = AV_NEW(AvNode *, list->max_height);
  for (int level = 0; level < list->max_height; level++) before[level] = list->head;
  AvNode *cur = list->head;
  av_nodes_pointer(list->nodes, "cur", cur);
  for (int level = list->height - 1; level >= 0; level--) {
    av_set(list->t, "level", av_int(level));
    AvNode *ahead = av_node_child(cur, links[level]);
    while (ahead != NULL && av_node_value(ahead) < key) {
      cur = ahead;
      av_nodes_pointer(list->nodes, "cur", cur);
      ahead = av_node_child(cur, links[level]);
    }
    before[level] = cur;
  }
  return before;
}

// One level, and one more for each head tossed in a row, up to the limit.
static int toss_height(SkipList *list) {
  int height = 1;
  while (height < list->max_height && av_prng_next_int(list->prng, 2) == 1) {
    height++;
  }
  return height;
}

static bool contains(SkipList *list, int key) {
  AvNode **before = predecessors(list, key);
  AvNode *ahead = av_node_next(before[0]);
  av_nodes_drop(list->nodes, "cur");
  return ahead != NULL && av_node_peek(ahead) == key;
}

// Add a key at a height chosen by coin tosses. Returns false if it was already there.
static bool insert(SkipList *list, int key) {
  AvNode **before = predecessors(list, key);
  AvNode *ahead = av_node_next(before[0]);
  if (ahead != NULL && av_node_peek(ahead) == key) {
    av_nodes_drop(list->nodes, "cur");
    return false;
  }
  int height = toss_height(list);
  av_set(list->t, "height", av_int(height));
  if (height > list->height) {
    list->height = height;  // the lanes above start at the head, which `before` already holds
  }
  AvNode *node = av_nodes_create(list->nodes, key);
  for (int level = 0; level < height; level++) {
    AvNode *previous = before[level];
    AvNode *after = av_node_child(previous, links[level]);
    if (after != NULL) {
      av_node_set_child(node, links[level], after);
    }
    av_node_set_child(previous, links[level], node);
  }
  av_nodes_drop(list->nodes, "cur");
  return true;
}

// Unlink a key from every lane it is on. Returns false if it was not there.
static bool remove_key(SkipList *list, int key) {
  AvNode **before = predecessors(list, key);
  AvNode *target = av_node_next(before[0]);
  if (target == NULL || av_node_peek(target) != key) {
    av_nodes_drop(list->nodes, "cur");
    return false;
  }
  for (int level = 0; level < list->height; level++) {
    AvNode *previous = before[level];
    if (av_node_child(previous, links[level]) != target) {
      break;
    }
    av_node_set_child(previous, links[level], av_node_child(target, links[level]));
  }
  av_nodes_free(list->nodes, target);
  while (list->height > 1 && av_node_child(list->head, links[list->height - 1]) == NULL) {
    list->height--;
  }
  av_nodes_drop(list->nodes, "cur");
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  SkipList items = skip_list(t, (int)av_get_int(input, "max_height"), &prng);
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int key = (int)av_at_int(operation, 1);
    if (strcmp(name, "insert") == 0) {
      insert(&items, key);
    } else if (strcmp(name, "contains") == 0) {
      contains(&items, key);
    } else if (strcmp(name, "remove") == 0) {
      remove_key(&items, key);
    }
  }
}

ALGOVIZ_TOPIC("linear/skip-list", run);
