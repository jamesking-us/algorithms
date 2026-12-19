// Idempotency keys: a client that gets no reply cannot tell whether its request was lost or only the
// answer, so it sends the request again. A server that keeps a table of keys looks the key up first: a
// key it has seen is answered from the stored result, and the side effect is not repeated. A key that is
// still being worked on makes the duplicate wait, a key reused with other arguments is refused, and a key
// that has expired is a new request again. The client and its lost replies are a script.
#include "algoviz/topic.h"

enum { TIME = 0, KEY = 1, SERVER = 2, REPLY = 3 };  // the columns of the client's attempts
enum { AMOUNT = 0, RECEIPT = 1, EXPIRES = 2 };      // the columns of the server's key table
enum { PAID = 0, AT = 1, NUMBER = 2 };              // the columns of the ledger

typedef struct {
  const char *did;  // what the server did: "act", "same", "wait" or "clash"
  int receipt;      // 0 if refused
  int reply_time;
} Handled;

typedef AV_VEC(bool) Flags;

// A payment service: every charge it performs is a row of the ledger.
typedef struct {
  AvGrid *keys;
  AvGrid *ledger;
  AvTracer *t;
  int work;  // a charge takes `work`
  int ttl;   // a key is remembered for `ttl` after its charge is finished
  AvStrs names;  // one entry per row of the key table
  AvInts amounts;
  AvInts receipts;
  AvInts finished;  // when the charge is done and its result stored
  Flags live;       // false once the key has expired
  AvInts charges;   // the operation behind each row of the ledger
  int charged;
} Server;

// The row of a key that is still remembered, or -1. Keys past their time are forgotten first.
static int find_key(Server *server, const char *key, int now) {
  int found = -1;
  for (int row = 0; row < server->names.len; row++) {
    if (!server->live.items[row]) continue;
    if (server->finished.items[row] + server->ttl <= now) {
      server->live.items[row] = false;
      av_grid_set_text(server->keys, row, EXPIRES, "gone");
    } else if (strcmp(server->names.items[row], key) == 0) {
      found = row;
    }
  }
  return found;
}

// The side effect: take the money and write it in the ledger. Return the receipt number.
static int charge(Server *server, int now, int op, int amount) {
  const int receipt = 101 + server->charges.len;
  const int row = av_grid_add_row(server->ledger, av_format("op %d", op));
  av_grid_set(server->ledger, row, PAID, amount);
  av_grid_set(server->ledger, row, AT, now);
  av_grid_set(server->ledger, row, NUMBER, receipt);
  const bool repeated = av_ints_contains(&server->charges, op);
  av_push(&server->charges, op);
  server->charged += amount;
  av_set(server->t, "charged in total", av_int(server->charged));
  if (repeated) {
    for (int column = 0; column <= NUMBER; column++) av_grid_mark(server->ledger, row, column, "rejected");
    av_notef(server->t, "Operation %d has been charged a second time: the server could not know this request was a retry",
             op);
  }
  return receipt;
}

// Serve one request.
static Handled handle(Server *server, int now, int op, const char *key, int amount) {
  if (key[0] == '\0') {  // no key: every request is new
    const int receipt = charge(server, now, op, amount);
    return (Handled){"act", receipt, now + server->work};
  }
  const int found = find_key(server, key, now);
  if (found < 0) {
    const int receipt = charge(server, now, op, amount);
    const int row = av_grid_add_row(server->keys, key);
    av_push(&server->names, key);
    av_push(&server->amounts, amount);
    av_push(&server->receipts, receipt);
    av_push(&server->finished, now + server->work);
    av_push(&server->live, true);
    av_grid_set(server->keys, row, AMOUNT, amount);
    av_grid_set(server->keys, row, RECEIPT, receipt);
    av_grid_set(server->keys, row, EXPIRES, now + server->work + server->ttl);
    return (Handled){"act", receipt, now + server->work};
  }
  const int row = found;
  av_grid_get(server->keys, found, AMOUNT);
  if (server->amounts.items[row] != amount) {  // the same key for a different request: a client bug
    av_notef(server->t, "Key %s was first used to pay %d, not %d: the server refuses a key reused for a different request",
             key, server->amounts.items[row], amount);
    return (Handled){"clash", 0, now};
  }
  av_grid_get(server->keys, found, RECEIPT);
  if (now < server->finished.items[row]) {  // the first request is still running
    av_notef(server->t, "Key %s is still being worked on: the duplicate waits until time %d and gets the first request's result",
             key, server->finished.items[row]);
    return (Handled){"wait", server->receipts.items[row], server->finished.items[row]};
  }
  return (Handled){"same", server->receipts.items[row], now};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Charged");
  av_legend(t, "visited", "Answered from the key table");
  av_legend(t, "frontier", "Reply lost");
  av_legend(t, "target", "Refused");
  av_legend(t, "rejected", "Charged twice");
  static const char *const no_rows[1] = {NULL};
  static const char *const attempt_columns[] = {"time", "key", "server", "reply"};
  static const char *const key_columns[] = {"amount", "receipt", "expires"};
  static const char *const ledger_columns[] = {"amount", "time", "receipt"};
  AvGrid *attempts = av_table(t, "attempts", no_rows, 0, attempt_columns, 4);
  AvGrid *keys = av_table(t, "key table", no_rows, 0, key_columns, 3);
  AvGrid *ledger = av_table(t, "ledger", no_rows, 0, ledger_columns, 3);
  Server server = {.keys = keys,
                   .ledger = ledger,
                   .t = t,
                   .work = (int)av_get_int(input, "work"),
                   .ttl = (int)av_get_int(input, "ttl")};
  av_set(t, "charged in total", av_int(0));
  const AvJson *list = av_get(input, "attempts");
  for (int a = 0; a < av_len(list); a++) {
    const AvJson *attempt = av_at(list, a);
    const int now = (int)av_get_int(attempt, "time");
    const int op = (int)av_get_int(attempt, "op");
    const int amount = (int)av_get_int(attempt, "amount");
    const char *key = av_get_str(attempt, "key");
    av_set(t, "time", av_int(now));
    const int row = av_grid_add_row(attempts, av_format("op %d: pay %d", op, amount));
    av_grid_set(attempts, row, TIME, now);
    av_grid_set_text(attempts, row, KEY, key[0] == '\0' ? "-" : key);
    const Handled handled = handle(&server, now, op, key, amount);
    av_grid_set_text(attempts, row, SERVER, handled.did);
    av_grid_mark(attempts, row, SERVER,
                 strcmp(handled.did, "act") == 0 ? "done" : strcmp(handled.did, "clash") == 0 ? "target" : "visited");
    if (strcmp(handled.did, "clash") == 0) {
      av_grid_set_text(attempts, row, REPLY, "err");
      av_grid_mark(attempts, row, REPLY, "target");
    } else if (av_get_bool(attempt, "lost")) {
      av_grid_set_text(attempts, row, REPLY, "lost");
      av_grid_mark(attempts, row, REPLY, "frontier");
    } else {
      av_grid_set(attempts, row, REPLY, handled.receipt);
    }
  }
  AvInts ops = {0};
  AvInts twice = {0};
  for (int c = 0; c < server.charges.len; c++) {
    const int op = server.charges.items[c];
    if (!av_ints_contains(&ops, op)) {
      av_push(&ops, op);
    } else if (!av_ints_contains(&twice, op)) {
      av_push(&twice, op);
    }
  }
  const char *summary =
      av_format("%d charges for %d %s", server.charges.len, ops.len, ops.len == 1 ? "operation" : "operations");
  if (twice.len == 0) {
    av_notef(t, "%s: every operation was paid exactly once", summary);
    return;
  }
  const char *names = "";
  for (int i = 0; i < twice.len; i++) names = av_format("%s%sop %d", names, i > 0 ? ", " : "", twice.items[i]);
  av_notef(t, "%s: %s paid more than once", summary, names);
}

ALGOVIZ_TOPIC("agents/idempotency-keys", run);
