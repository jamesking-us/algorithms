// Piece table: a document kept as a list of pieces, each a span of one of two buffers. The original
// text is never changed and typed text is only ever appended to the add buffer, so an edit changes
// the list of pieces and never moves the text.
#include "algoviz/topic.h"

enum { ORIGINAL = 0, ADD = 1 };

// The document is the pieces read in order. A piece says which buffer, where in it, and how long.
//
// Each piece is a node in a linked list; its value is its length, and it shows the text it stands for.
typedef struct {
  AvText *original;  // never changed
  AvText *added;     // only ever appended to
  AvNodes *list;
  AvInts buffer_of;  // buffer_of.items[node id]: which buffer the piece is a span of
  AvInts start_of;   // start_of.items[node id]: where in that buffer it starts
  AvNode *head;
  int shown;  // the buffer in which a piece's span is highlighted, or -1
} PieceTable;

// The pieces either side of a boundary.
typedef struct {
  AvNode *before;
  AvNode *after;
} Boundary;

static AvText *buffer(const PieceTable *table, int which) { return which == ORIGINAL ? table->original : table->added; }

// A new piece: `length` characters of a buffer from `start`.
static AvNode *piece(PieceTable *table, int which, int start, int length) {
  AvNode *node = av_nodes_create(table->list, length);  // drawn as its length: a span of text does not fit a node
  av_push(&table->buffer_of, which);
  av_push(&table->start_of, start);
  av_node_note(node, av_format("%s%d", which == ORIGINAL ? "orig " : "add ", start));
  return node;
}

static PieceTable piece_table(AvTracer *t, const char *text) {
  PieceTable table = {0};
  table.original = av_text(t, "original", text);
  table.added = av_text(t, "add buffer", "");
  table.list = av_nodes(t, "pieces", "list");
  table.shown = -1;
  if (text[0] != '\0') {
    table.head = piece(&table, ORIGINAL, 0, (int)strlen(text));
  }
  av_nodes_pointer(table.list, "head", table.head);
  return table;
}

// Highlight in its buffer the span a piece stands for, or no span if `node` is NULL.
static void show_span(PieceTable *table, AvNode *node) {
  int which = node == NULL ? -1 : table->buffer_of.items[av_node_id(node)];
  if (table->shown != -1 && table->shown != which) {
    av_text_range(buffer(table, table->shown), "piece", 0, -1);
  }
  if (node != NULL) {
    int start = table->start_of.items[av_node_id(node)];
    av_text_range(buffer(table, which), "piece", start, start + av_node_peek(node) - 1);
  }
  table->shown = which;
}

// Make `node` follow `before`, or be the first piece if `before` is NULL.
static void link_after(PieceTable *table, AvNode *before, AvNode *node) {
  if (before == NULL) {
    table->head = node;
    av_nodes_pointer(table->list, "head", node);
  } else {
    av_node_set_next(before, node);
  }
}

// Make a piece boundary at `position` and return the pieces either side of it.
//
// Walk the list, skipping whole pieces. If the position falls inside a piece, replace that
// piece by two: the characters before the position and those from it on.
static Boundary split_at(PieceTable *table, int position) {
  AvNode *before = NULL;
  AvNode *node = table->head;
  while (node != NULL) {
    av_nodes_pointer(table->list, "cur", node);
    show_span(table, node);
    int length = av_node_value(node);
    if (position < length) {
      break;
    }
    position -= length;  // the whole piece comes before the position
    before = node;
    node = av_node_next(node);
  }
  av_nodes_drop(table->list, "cur");
  show_span(table, NULL);
  if (node == NULL || position == 0) {
    return (Boundary){before, node};
  }
  // The position is inside this piece: split it in two.
  int which = table->buffer_of.items[av_node_id(node)];
  int start = table->start_of.items[av_node_id(node)];
  AvNode *left = piece(table, which, start, position);
  AvNode *right = piece(table, which, start + position, av_node_peek(node) - position);
  av_node_set_next(left, right);
  av_node_set_next(right, av_node_next(node));
  link_after(table, before, left);
  av_nodes_free(table->list, node);
  return (Boundary){left, right};
}

// Insert text before character `position`: append it to the add buffer and link in one new piece.
static void insert(PieceTable *table, int position, const char *text) {
  Boundary boundary = split_at(table, position);
  int start = av_text_size(table->added);
  av_text_append(table->added, text);
  AvNode *node = piece(table, ADD, start, (int)strlen(text));
  av_node_set_next(node, boundary.after);
  link_after(table, boundary.before, node);
}

// Delete `count` characters from `position`: cut at both ends and unlink the pieces between.
static void remove_range(PieceTable *table, int position, int count) {
  AvNode *last = split_at(table, position + count).after;
  Boundary boundary = split_at(table, position);
  AvNode *node = boundary.after;
  link_after(table, boundary.before, last);
  while (node != last) {
    AvNode *following = av_node_next(node);
    av_nodes_free(table->list, node);
    node = following;
  }
}

// The document, untraced: the pieces' text in order.
static const char *to_string(const PieceTable *table) {
  const char *text = "";
  for (AvNode *node = table->head; node != NULL; node = av_node_next(node)) {
    int id = av_node_id(node);
    const char *from = av_text_str(buffer(table, table->buffer_of.items[id]));
    text = av_format("%s%.*s", text, av_node_peek(node), from + table->start_of.items[id]);
  }
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  PieceTable table = piece_table(t, av_get_str(input, "text"));
  av_set(t, "document", av_str(to_string(&table)));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    int position = (int)av_at_int(operation, 1);
    if (strcmp(av_at_str(operation, 0), "insert") == 0) {
      const char *text = av_at_str(operation, 2);
      av_notef(t, "Insert \"%s\" before character %d", text, position);
      insert(&table, position, text);
    } else {
      int count = (int)av_at_int(operation, 2);
      av_notef(t, "Delete %d characters from character %d", count, position);
      remove_range(&table, position, count);
    }
    av_set(t, "document", av_str(to_string(&table)));
  }
}

ALGOVIZ_TOPIC("linear/piece-table", run);
