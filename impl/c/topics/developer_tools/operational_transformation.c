// Operational transformation: two clients edit copies of one text at the same time and a server
// puts their operations in one order. An operation says where it acts: insert a character at a position,
// or delete the character at a position. A position is only right for the text the operation was made on,
// so before an operation is applied to a copy that has already taken a concurrent one, it is transformed
// against it: shifted right past an insertion before it, left past a deletion before it. Both sides
// transform, and all copies end with the same text.
#include "algoviz/topic.h"

enum { SERVER = 0 };  // the columns of the table: where an operation acts at the server,
enum { OTHER = 1 };   // and at the other client

typedef struct {
  const char *kind;  // "insert", "delete", or "nothing" once there is nothing left to do
  int position;
  const char *letter;
  int site;  // the client that made it: 0 for A, 1 for B
} Op;

static Op op_at(Op op, int place) {
  op.position = place;
  return op;
}

static bool is(const Op *op, const char *kind) { return strcmp(op->kind, kind) == 0; }

static const char *describe(const Op *op) {
  if (is(op, "insert")) return av_format("insert %s at %d", op->letter, op->position);
  return av_format("delete at %d", op->position);
}

// Both operations were made on the same text. Return `op` as it has to be applied to a copy on which
// `against` has already been applied.
static Op transform(Op op, Op against) {
  if (is(&op, "nothing") || is(&against, "nothing")) return op;
  if (is(&against, "insert")) {
    if (op.position < against.position) return op;
    if (is(&op, "insert") && op.position == against.position && op.site < against.site) {
      return op;  // two insertions at one place: the lower client goes first, on every copy
    }
    return op_at(op, op.position + 1);
  }
  if (op.position < against.position || (is(&op, "insert") && op.position == against.position)) return op;
  if (op.position > against.position) return op_at(op, op.position - 1);
  Op nothing = {"nothing", op.position, "", op.site};  // both deleted the same character
  return nothing;
}

// Carry out an operation on a copy of the text. A position past the end, which only an untransformed
// operation can have, is treated as the end.
static void apply_op(AvText *copy, Op op, const char *state) {
  if (is(&op, "insert")) {
    const int position = op.position < av_text_size(copy) ? op.position : av_text_size(copy);
    av_text_insert(copy, position, op.letter);
    av_text_mark(copy, position, state);
  } else if (is(&op, "delete") && op.position < av_text_size(copy)) {
    av_text_remove(copy, op.position, 1);
  }
}

// Write into the table where an operation acted on another copy.
static void show(AvGrid *table, int row, int column, Op made, Op applied) {
  if (is(&applied, "nothing")) {
    av_grid_set_text(table, row, column, "none");
    av_grid_mark(table, row, column, "frontier");
    return;
  }
  av_grid_set(table, row, column, applied.position);
  if (applied.position != made.position) av_grid_mark(table, row, column, "frontier");
}

// One round: A and B each make an operation on the same text without knowing of the other's. The server
// takes A's first.
static void edit_together(Op a, Op b, AvText *client_a, AvText *server, AvText *client_b, AvGrid *table,
                          bool transforming, AvTracer *t) {
  av_set(t, "phase", av_str("both clients edit"));
  const int row_a = av_grid_add_row(table, av_format("A: %s", describe(&a)));
  apply_op(client_a, a, "done");
  const int row_b = av_grid_add_row(table, av_format("B: %s", describe(&b)));
  apply_op(client_b, b, "done");

  av_set(t, "phase", av_str("the server orders them"));
  apply_op(server, a, "path");
  show(table, row_a, SERVER, a, a);
  const Op b_after_a = transforming ? transform(b, a) : b;  // B did not know of a when it made b
  apply_op(server, b_after_a, "path");
  show(table, row_b, SERVER, b, b_after_a);

  av_set(t, "phase", av_str("the clients catch up"));
  apply_op(client_a, b_after_a, "path");  // A is where the server was when it applied b
  show(table, row_b, OTHER, b, b_after_a);
  const Op a_after_b = transforming ? transform(a, b) : a;  // B has applied its own b already
  apply_op(client_b, a_after_b, "path");
  show(table, row_a, OTHER, a, a_after_b);
}

static Op read_op(const AvJson *step, int site) {
  const char *kind = av_get_str(step, "do");
  Op op = {kind, (int)av_get_int(step, "at"), strcmp(kind, "insert") == 0 ? av_get_str(step, "char") : "", site};
  return op;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Typed on this copy");
  av_legend(t, "path", "Arrived from elsewhere");
  av_legend(t, "frontier", "Changed by transformation");
  AvText *client_a = av_text(t, "client A", av_get_str(input, "text"));
  AvText *server = av_text(t, "server", av_get_str(input, "text"));
  AvText *client_b = av_text(t, "client B", av_get_str(input, "text"));
  static const char *const no_rows[] = {""};
  static const char *const columns[] = {"at the server", "at the other client"};
  AvGrid *table = av_table(t, "where each operation acts", no_rows, 0, columns, 2);
  const bool transforming = av_get_bool(input, "transform");
  const AvJson *rounds = av_get(input, "rounds");
  for (int k = 0; k < av_len(rounds); k++) {
    const AvJson *step = av_at(rounds, k);
    edit_together(read_op(av_get(step, "A"), 0), read_op(av_get(step, "B"), 1), client_a, server, client_b, table,
                  transforming, t);
    if (strcmp(av_text_str(client_a), av_text_str(client_b)) != 0) break;
  }
  const char *a = av_strdup(av_text_str(client_a));
  const char *b = av_strdup(av_text_str(client_b));
  const char *at_server = av_strdup(av_text_str(server));
  if (strcmp(a, b) != 0 || strcmp(a, at_server) != 0) {
    av_note(t, av_format("The copies have diverged: A reads %s, the server reads %s and B reads %s. A position made "
                         "on one text was used on another",
                         a, at_server, b));
  } else if (transforming) {
    av_note(t, av_format("All three copies read %s. On each copy, an operation that arrived from elsewhere was first "
                         "adjusted for what that copy had already taken",
                         a));
  } else {
    av_note(t, av_format("All three copies read %s, with nothing transformed: this time the operations happened to "
                         "give the same text in either order",
                         a));
  }
}

ALGOVIZ_TOPIC("developer-tools/operational-transformation", run);
