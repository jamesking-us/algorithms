// Text CRDT (a replicated growable array): several replicas of one text are edited at the same time,
// with no lock and no server deciding the order. Every character has an identity that never changes, made
// of a counter and the replica that typed it. An insertion names the character it goes after, and a
// deletion names the character it removes, which stays in the list as a tombstone so that later operations
// can still refer to it. Replicas apply each other's operations in whatever order they arrive and end with
// the same text.
#include "algoviz/topic.h"

enum { SITES = 4 };  // an identity is counter * SITES + site, so identities compare by counter, then by site
static const char SITE_NAMES[] = "sAB";  // site 0 wrote the starting text, sites 1 and 2 are the replicas A and B
enum { START = 0 };  // the identity of the marker before the first character

// An identity as it is shown: the site and the counter, such as A5.
static const char *id_name(int identity) { return av_format("%c%d", SITE_NAMES[identity % SITES], identity / SITES); }

typedef struct {
  bool insert;    // an insertion or a deletion
  int identity;   // of the new character (0 for a deletion)
  int reference;  // the character to insert after, or the character to delete
  char letter;
  int number;  // its row in the table of operations, once it has one
} Operation;
typedef AV_VEC(Operation) Operations;

static const char *describe(const Operation *operation) {
  if (operation->insert) {
    return av_format("%s: put %c after %s", id_name(operation->identity), operation->letter,
                     id_name(operation->reference));
  }
  return av_format("delete %s", id_name(operation->reference));
}

typedef AV_VEC(char) Chars;
typedef AV_VEC(bool) Bools;
typedef AV_VEC(AvNode *) NodeList;

typedef struct {
  int site;
  int clock;     // the largest counter this replica has seen
  AvInts ids;    // the identity of every element, in text order; element 0 is the start marker
  Chars chars;
  Bools deleted;
  Operations waiting;  // operations that arrived before the character they refer to
  AvNodes *nodes;
  NodeList picture;
} Replica;

// Put a new element at index `at` of the list.
static void place(Replica *r, int at, int identity, char letter) {
  AvNode *node = av_nodes_create_label(r->nodes, identity / SITES, av_format("%c", letter));
  av_node_note(node, id_name(identity));
  if (at < r->picture.len) {
    av_node_set_next(node, r->picture.items[at]);
  }
  av_node_set_next(r->picture.items[at - 1], node);
  av_insert(&r->ids, at, identity);
  av_insert(&r->chars, at, letter);
  av_insert(&r->deleted, at, false);
  av_insert(&r->picture, at, node);
}

static void new_replica(Replica *r, int site, const char *start, AvTracer *t) {
  *r = (Replica){0};
  r->site = site;
  r->clock = (int)strlen(start);
  av_push(&r->ids, START);
  av_push(&r->chars, '^');
  av_push(&r->deleted, false);
  r->nodes = av_nodes(t, av_format("replica %c", SITE_NAMES[site]), "list");
  AvNode *marker = av_nodes_create_label(r->nodes, 0, "^");
  av_push(&r->picture, marker);
  for (int k = 0; k < (int)strlen(start); k++) {
    place(r, k + 1, (k + 1) * SITES, start[k]);
  }
}

// What a reader of this replica sees: the characters that are not deleted.
static const char *replica_text(const Replica *r) {
  char *out = AV_NEW(char, r->ids.len + 1);
  int n = 0;
  for (int k = 1; k < r->ids.len; k++) {
    if (!r->deleted.items[k]) {
      out[n++] = r->chars.items[k];
    }
  }
  out[n] = '\0';
  return out;
}

// Where the element with this identity is, or -1 if it has not arrived here.
static int find_element(const Replica *r, int identity) { return av_ints_index(&r->ids, identity); }

// The element that is visible character number `position`, counting from 1; 0 is the start marker.
static int visible(const Replica *r, int position) {
  int k = 0;
  int seen = 0;
  while (seen < position) {
    k++;
    if (!r->deleted.items[k]) {
      seen++;
    }
  }
  return k;
}

// Apply an operation, local or from another replica. Return false, changing nothing, if the
// character it refers to has not arrived here yet.
static bool apply(Replica *r, const Operation *operation) {
  int at = find_element(r, operation->reference);
  if (at < 0) {
    return false;
  }
  if (!operation->insert) {
    r->deleted.items[at] = true;
    av_node_mark(r->picture.items[at], "rejected");  // a tombstone: hidden from readers, kept as an anchor
    return true;
  }
  if (r->clock < operation->identity / SITES) {
    r->clock = operation->identity / SITES;
  }
  at++;
  // Others may have inserted after the same character. The larger identity goes first, on every
  // replica, so skip the elements here that outrank the new one.
  while (at < r->ids.len && r->ids.items[at] > operation->identity) {
    at++;
  }
  place(r, at, operation->identity, operation->letter);
  av_node_mark(r->picture.items[at], "done");
  return true;
}

// The user of this replica types a character after visible character `position` (0: at the start).
static Operation type_char(Replica *r, int position, char letter) {
  r->clock++;
  const Operation operation = {true, r->clock * SITES + r->site, r->ids.items[visible(r, position)], letter, -1};
  apply(r, &operation);
  return operation;
}

// The user of this replica deletes visible character number `position`, counting from 1.
static Operation erase_char(Replica *r, int position) {
  const Operation operation = {false, 0, r->ids.items[visible(r, position)], ' ', -1};
  apply(r, &operation);
  return operation;
}

// Take an operation from the network. Return the operations that could now be applied: this one and
// any that were waiting for it, or none if it has to wait itself.
static Operations receive(Replica *r, const Operation *operation) {
  Operations applied = {0};
  if (!apply(r, operation)) {
    av_push(&r->waiting, *operation);
    return applied;
  }
  av_push(&applied, *operation);
  bool progress = true;
  while (progress) {
    progress = false;
    for (int k = 0; k < r->waiting.len; k++) {
      const Operation waiting = r->waiting.items[k];
      if (apply(r, &waiting)) {
        av_push(&applied, waiting);
        av_remove(&r->waiting, k);
        progress = true;
        break;
      }
    }
  }
  return applied;
}

// Two replicas, the operations they have made, and a table of where each operation has got to.
typedef struct {
  AvTracer *t;
  Replica replicas[2];
  Operations operations;
  Bools delivered;  // for each operation, whether each replica has been sent it: [2 * number + replica]
  AvGrid *table;
} Session;

static void show_text(Session *s) {
  for (int k = 0; k < 2; k++) {
    const Replica *replica = &s->replicas[k];
    av_set(s->t, av_format("%c reads", SITE_NAMES[replica->site]), av_str(replica_text(replica)));
  }
}

static void new_session(Session *s, const char *start, AvTracer *t) {
  *s = (Session){0};
  s->t = t;
  new_replica(&s->replicas[0], 1, start, t);
  new_replica(&s->replicas[1], 2, start, t);
  static const char *const no_rows[] = {""};
  const char *columns[] = {"at A", "at B"};
  s->table = av_table(t, "operations", no_rows, 0, columns, 2);
  show_text(s);
}

// Record an operation that replica `by` has just made and applied to itself.
static void made(Session *s, Operation operation, int by) {
  const int row = av_grid_add_row(s->table, describe(&operation));
  operation.number = row;
  av_push(&s->operations, operation);
  av_push(&s->delivered, by == 0);
  av_push(&s->delivered, by == 1);
  av_grid_set_text(s->table, row, by, "made");
  av_grid_mark(s->table, row, by, "done");
  av_grid_set_text(s->table, row, 1 - by, "...");
  av_grid_mark(s->table, row, 1 - by, "frontier");
  show_text(s);
}

// The network hands operation `number` to replica `to`.
static void deliver(Session *s, int number, int to) {
  if (s->delivered.items[2 * number + to]) {
    return;
  }
  s->delivered.items[2 * number + to] = true;
  const Operation operation = s->operations.items[number];
  const Operations applied = receive(&s->replicas[to], &operation);
  if (applied.len == 0) {
    av_grid_set_text(s->table, number, to, "wait");
    av_grid_mark(s->table, number, to, "visited");
    av_notef(s->t,
             "Replica %c has not yet seen %s, which this operation refers to: it is set aside until that character "
             "arrives",
             SITE_NAMES[to + 1], id_name(operation.reference));
  }
  for (int k = 0; k < applied.len; k++) {
    av_grid_set_text(s->table, applied.items[k].number, to, "ok");
    av_grid_mark(s->table, applied.items[k].number, to, "done");
  }
  show_text(s);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Deleted: a tombstone");
  av_legend(t, "done", "Applied");
  av_legend(t, "frontier", "On its way");
  av_legend(t, "visited", "Waiting for its anchor");
  Session *session = AV_NEW(Session, 1);
  new_session(session, av_get_str(input, "start"), t);
  const AvJson *steps = av_get(input, "steps");
  for (int k = 0; k < av_len(steps); k++) {
    const AvJson *step = av_at(steps, k);
    const char *action = av_get_str(step, "do");
    if (strcmp(action, "deliver") == 0) {
      deliver(session, (int)av_get_int(step, "operation") - 1, strcmp(av_get_str(step, "to"), "A") == 0 ? 0 : 1);
      continue;
    }
    const int by = strcmp(av_get_str(step, "at"), "A") == 0 ? 0 : 1;
    const int position = (int)av_get_int(step, "position");
    if (strcmp(action, "insert") == 0) {
      const Operation operation = type_char(&session->replicas[by], position, av_get_str(step, "char")[0]);
      made(session, operation, by);
    } else {
      const Operation operation = erase_char(&session->replicas[by], position);
      made(session, operation, by);
    }
  }
  for (int number = 0; number < session->operations.len; number++) {  // whatever is still on its way arrives in the end
    for (int to = 0; to < 2; to++) {
      deliver(session, number, to);
    }
  }
  const char *a = replica_text(&session->replicas[0]);
  const char *b = replica_text(&session->replicas[1]);
  if (strcmp(a, b) != 0) {
    av_notef(t, "The replicas disagree: A reads %s and B reads %s", a, b);
  } else if (av_has(input, "meant") && strcmp(a, av_get_str(input, "meant")) != 0) {
    av_notef(t,
             "Both replicas read %s. They agree, but each author meant %s: the same text everywhere is all that is "
             "promised, not the text anyone wanted",
             a, av_get_str(input, "meant"));
  } else {
    av_notef(t, "Both replicas read %s: the same operations, applied in different orders, gave the same text", a);
  }
}

ALGOVIZ_TOPIC("developer-tools/text-crdt", run);
