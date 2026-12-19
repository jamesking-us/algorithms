// Unrolled linked list: a linked list whose nodes each hold a small array of values. A full node
// splits in two when a value is inserted into it; a node less than half full after a deletion borrows
// from or merges with the next one.
#include "algoviz/topic.h"

typedef AV_VEC(AvInts) IntsList;

// A node's values as its note shows them.
static const char *spell(const AvInts *values) {
  const char *text = "";
  for (int k = 0; k < values->len; k++) {
    text = av_format(k > 0 ? "%s %d" : "%s%d", text, values->items[k]);
  }
  return text;
}

// The values items[lo, hi) as a new array.
static AvInts slice(const AvInts *values, int lo, int hi) {
  AvInts part = {0};
  for (int k = lo; k < hi; k++) av_push(&part, values->items[k]);
  return part;
}

// Nodes in a chain, each holding between capacity / 2 and capacity values in order.
//
// Only the last node may hold fewer. A node is drawn as its count, the number of values it holds,
// with the values themselves in its note: the count is what a search reads to skip the node.
typedef struct {
  AvTracer *t;
  int capacity;
  int half;  // the fewest values a node other than the last should hold
  AvNodes *nodes;
  IntsList values;  // values.items[node id]: the array the node holds
  AvNode *head;
  int size;
} UnrolledLinkedList;

// Where a position is: the node that holds it, the node before that, and the position inside it.
typedef struct {
  AvNode *before;
  AvNode *node;
  int i;
} Place;

// A copy of the values a node holds.
static AvInts values_of(const UnrolledLinkedList *list, AvNode *node) {
  return av_ints_copy(&list->values.items[av_node_id(node)]);
}

// A new node holding `values`, not yet linked in.
static AvNode *create(UnrolledLinkedList *list, AvInts values) {
  AvNode *node = av_nodes_create(list->nodes, values.len);
  av_push(&list->values, values);
  av_node_note(node, spell(&values));
  return node;
}

// Replace the values `node` holds, and its count.
static void store(UnrolledLinkedList *list, AvNode *node, AvInts values) {
  list->values.items[av_node_id(node)] = av_ints_copy(&values);
  av_node_set_value(node, values.len);
  av_node_note(node, spell(&values));
}

// The node that holds position `index`, the node before it, and the position inside it.
//
// Whole nodes are skipped by their counts: no value in them is read. An index equal to the
// size finds the end of the last node.
static Place find(UnrolledLinkedList *list, int index) {
  AvNode *before = NULL;
  AvNode *node = list->head;
  av_nodes_pointer(list->nodes, "cur", node);
  int count = av_node_value(node);
  while (index > count || (index == count && av_node_next(node) != NULL)) {
    index -= count;
    before = node;
    node = av_node_next(node);
    av_nodes_pointer(list->nodes, "cur", node);
    av_set(list->t, "index", av_int(index));
    count = av_node_value(node);
  }
  return (Place){before, node, index};
}

// Put `value` in at position `index`, splitting the node first if it is full.
static void insert(UnrolledLinkedList *list, int index, int value) {
  av_set(list->t, "index", av_int(index));
  if (list->head == NULL) {
    AvInts single = {0};
    av_push(&single, value);
    list->head = create(list, single);
    av_nodes_pointer(list->nodes, "head", list->head);
    list->size++;
    return;
  }
  Place place = find(list, index);
  AvNode *node = place.node;
  int i = place.i;
  if (values_of(list, node).len == list->capacity) {
    // Full: the upper half of its values moves to a new node after it.
    AvInts full = values_of(list, node);
    AvNode *added = create(list, slice(&full, list->half, full.len));
    av_node_set_next(added, av_node_next(node));
    av_node_set_next(node, added);
    store(list, node, slice(&full, 0, list->half));
    if (i > list->half) {
      node = added;
      i -= list->half;
      av_nodes_pointer(list->nodes, "cur", node);
    }
  }
  AvInts values = values_of(list, node);
  av_insert(&values, i, value);
  store(list, node, values);
  list->size++;
  av_nodes_drop(list->nodes, "cur");
}

// Take out the value at position `index`. A node left less than half full borrows a value from
// the next node, or, if that one has none to spare, takes all of its values and frees it.
static int remove_at(UnrolledLinkedList *list, int index) {
  av_set(list->t, "index", av_int(index));
  Place place = find(list, index);
  AvNode *node = place.node;
  AvInts values = values_of(list, node);
  int value = values.items[place.i];
  av_remove(&values, place.i);
  store(list, node, values);
  list->size--;
  AvNode *following = av_node_next(node);
  if (values.len < list->half && following != NULL) {
    AvInts more = values_of(list, following);
    if (more.len > list->half) {
      // Borrow: the next node's first value moves to the end of this one.
      av_push(&values, more.items[0]);
      store(list, node, values);
      store(list, following, slice(&more, 1, more.len));
    } else {
      // Merge: both fit in one node.
      for (int k = 0; k < more.len; k++) av_push(&values, more.items[k]);
      store(list, node, values);
      av_node_set_next(node, av_node_next(following));
      av_nodes_free(list->nodes, following);
    }
  } else if (values.len == 0) {
    // The last node is empty: unlink it.
    if (place.before == NULL) {
      list->head = NULL;
      av_nodes_pointer(list->nodes, "head", NULL);
    } else {
      av_node_set_next(place.before, NULL);
    }
    av_nodes_free(list->nodes, node);
  }
  av_nodes_drop(list->nodes, "cur");
  return value;
}

// The value at position `index`: skip whole nodes, then look inside one.
static int get(UnrolledLinkedList *list, int index) {
  av_set(list->t, "index", av_int(index));
  Place place = find(list, index);
  int value = list->values.items[av_node_id(place.node)].items[place.i];
  av_nodes_drop(list->nodes, "cur");
  return value;
}

static void run(const AvJson *input, AvTracer *t) {
  int capacity = (int)av_get_int(input, "capacity");
  UnrolledLinkedList items = {t, capacity, capacity / 2, av_nodes(t, "list", "list"), {0}, NULL, 0};
  av_set(t, "size", av_int(0));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "append") == 0) {
      insert(&items, items.size, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "insert") == 0) {
      int index = (int)av_at_int(operation, 1);
      insert(&items, index < items.size ? index : items.size, (int)av_at_int(operation, 2));
    } else if (strcmp(name, "remove") == 0) {
      if (av_at_int(operation, 1) < items.size) {
        remove_at(&items, (int)av_at_int(operation, 1));
      }
    } else if (av_at_int(operation, 1) < items.size) {
      int position = (int)av_at_int(operation, 1);
      int value = get(&items, position);
      av_notef(t, "Position %d holds %d", position, value);
    }
    av_set(t, "size", av_int(items.size));
  }
}

ALGOVIZ_TOPIC("linear/unrolled-linked-list", run);
