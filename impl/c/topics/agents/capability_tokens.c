// Capability tokens with caveats, in the style of macaroons. A token is an identifier, a list of
// caveats and one signature. The service signs the identifier with a root key only it knows, and each
// caveat added after that is signed with the previous signature as the key. Anyone holding a token can
// add a caveat (attenuate it), since that needs only the current signature, but cannot remove one: that
// would need the signature from before it, which the token no longer carries. To check a request the
// service recomputes the chain from its root key, compares the result with the token's signature, and
// then requires every caveat to hold.
//
// The signature here is a stand-in for HMAC built from the 32-bit FNV-1a hash, which is not a secure
// message authentication code: the chaining is the real mechanism, the hash is not.
#include <stdint.h>
#include <stdlib.h>

#include "algoviz/topic.h"

enum { CHAIN = 0, SERVICE = 1, CHECK = 2 };  // the columns of the token table

static uint32_t fnv1a(const char *text) {
  uint32_t h = 2166136261u;
  for (const char *p = text; *p != '\0'; p++) {
    h ^= (uint32_t)(unsigned char)*p;
    h *= 16777619u;
  }
  return h;
}

// The stand-in for HMAC(key, message).
static uint32_t mac(uint32_t key, const char *message) { return fnv1a(av_format("%08x:%s", key, message)); }

// A signature folded to four hex digits for display.
static const char *short_form(uint32_t signature) {
  return av_format("%04x", (unsigned)((signature >> 16) ^ (signature & 0xFFFFu)));
}

typedef struct {
  const char *op;
  const char *path;
  int time;
  int drop;  // the caveat the holder removes before presenting the token, or -1
} Request;

// Does the request satisfy the caveat? A caveat the service does not understand fails.
static bool caveat_holds(const char *caveat, const Request *request) {
  const char *space = strchr(caveat, ' ');
  const char *kind = space == NULL ? caveat : av_format("%.*s", (int)(space - caveat), caveat);
  const char *value = space == NULL ? "" : space + 1;
  if (strcmp(kind, "path") == 0) {
    return strncmp(request->path, value, strlen(value)) == 0;
  }
  if (strcmp(kind, "op") == 0) {
    return strcmp(request->op, value) == 0;
  }
  if (strcmp(kind, "expires") == 0) {
    return request->time < atoi(value);
  }
  return false;
}

typedef struct {
  AvGrid *table;
  const char *identifier;
  AvStrs caveats;
  uint32_t signature;
} Token;

// The service mints a token: the identifier, signed with the root key. Row 0 of the table is the
// identifier and row k + 1 caveat k.
static void mint(Token *token, AvGrid *table, uint32_t root_key, const char *identifier, AvTracer *t) {
  *token = (Token){table, identifier, {0}, mac(root_key, identifier)};
  int row = av_grid_add_row(table, av_format("id %s", identifier));
  av_grid_set_text(table, row, CHAIN, short_form(token->signature));
  av_notef(t, "The service signs the identifier %s with its root key", identifier);
}

// Add a caveat, signed with the current signature as the key. No root key is needed.
static void attenuate(Token *token, const char *caveat) {
  token->signature = mac(token->signature, caveat);
  av_push(&token->caveats, caveat);
  int row = av_grid_add_row(token->table, caveat);
  av_grid_set_text(token->table, row, CHAIN, short_form(token->signature));
}

// The service recomputes the chain over the caveats presented (all but the dropped one) and compares it
// with the signature, then checks each caveat against the request.
static bool verify(Token *token, uint32_t root_key, const Request *request, AvTracer *t) {
  AvGrid *table = token->table;
  const AvStrs *caveats = &token->caveats;
  int n = caveats->len;
  uint32_t expected = mac(root_key, token->identifier);
  av_grid_set_text(table, 0, SERVICE, short_form(expected));
  int last = 0;
  for (int k = 0; k < n; k++) {
    if (k == request->drop) {
      av_grid_clear(table, k + 1, SERVICE);
      av_grid_set_text(table, k + 1, CHECK, "removed");
      av_grid_mark(table, k + 1, CHECK, "rejected");
      continue;
    }
    expected = mac(expected, caveats->items[k]);
    av_grid_set_text(table, k + 1, SERVICE, short_form(expected));
    last = k + 1;
  }
  if (expected != token->signature) {
    av_grid_mark(table, last, SERVICE, "rejected");
    for (int k = 0; k < n; k++) {
      if (k != request->drop) {  // no caveat is looked at
        av_grid_clear(table, k + 1, CHECK);
        av_grid_mark(table, k + 1, CHECK, "idle");
      }
    }
    av_notef(t,
             "The service's chain ends in %s but the token carries %s: the caveats have been altered, so the request "
             "is denied",
             short_form(expected), short_form(token->signature));
    return false;
  }
  av_grid_mark(table, last, SERVICE, "done");
  AvStrs failed = {0};
  for (int k = 0; k < n; k++) {
    const char *caveat = caveats->items[k];
    if (caveat_holds(caveat, request)) {
      av_grid_set_text(table, k + 1, CHECK, "holds");
      av_grid_mark(table, k + 1, CHECK, "done");
    } else {
      av_grid_set_text(table, k + 1, CHECK, "fails");
      av_grid_mark(table, k + 1, CHECK, "rejected");
      av_push(&failed, av_format("'%s'", caveat));
    }
  }
  if (failed.len == 0) {
    av_note(t, "The signature matches and every caveat holds: allowed");
  } else {
    const char *list = "";
    for (int i = 0; i < failed.len; i++) {
      list = av_format("%s%s%s", list, i == 0 ? "" : " and ", failed.items[i]);
    }
    av_notef(t, "The signature matches, but %s%s: denied", list, failed.len == 1 ? " fails" : " fail");
  }
  return failed.len == 0;
}

// Mint a token, attenuate it with the caveats in order, and check each request. A request may present
// the token with one caveat removed.
static void capability(uint32_t root_key, const char *identifier, const char *const *caveats,
                       const char *const *added_by, int ncaveats, const Request *requests, int nrequests,
                       AvTracer *t) {
  static const char *const no_rows[] = {""};
  const char *columns[] = {"chain", "service", "check"};
  AvGrid *table = av_table(t, "token", no_rows, 0, columns, 3);
  Token token;
  mint(&token, table, root_key, identifier, t);
  const char *holder = "service";
  for (int k = 0; k < ncaveats; k++) {
    if (strcmp(added_by[k], holder) != 0) {
      holder = added_by[k];
      av_notef(t, "The token passes to the %s, which can add caveats with the signature alone", holder);
    }
    attenuate(&token, caveats[k]);
  }
  av_set(t, "signature", av_str(short_form(token.signature)));
  for (int r = 0; r < nrequests; r++) {
    const Request *request = &requests[r];
    av_set(t, "request", av_str(av_format("%s %s at %d", request->op, request->path, request->time)));
    if (request->drop >= 0) {
      av_notef(t, "The holder deletes the caveat '%s' and presents the rest with the same signature",
               caveats[request->drop]);
    }
    verify(&token, root_key, request, t);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Holds");
  av_legend(t, "rejected", "Fails");
  const AvJson *caveat_specs = av_get(input, "caveats");
  const int ncaveats = av_len(caveat_specs);
  const char **caveats = AV_NEW(const char *, ncaveats + 1);
  const char **added_by = AV_NEW(const char *, ncaveats + 1);
  for (int k = 0; k < ncaveats; k++) {
    caveats[k] = av_get_str(av_at(caveat_specs, k), "caveat");
    added_by[k] = av_get_str(av_at(caveat_specs, k), "by");
  }
  const AvJson *request_specs = av_get(input, "requests");
  const int nrequests = av_len(request_specs);
  Request *requests = AV_NEW(Request, nrequests + 1);
  for (int k = 0; k < nrequests; k++) {
    const AvJson *r = av_at(request_specs, k);
    requests[k] = (Request){av_get_str(r, "op"), av_get_str(r, "path"), (int)av_get_int(r, "time"),
                            av_has(r, "drop") ? (int)av_get_int(r, "drop") : -1};
  }
  capability((uint32_t)av_get_int(input, "root_key"), av_get_str(input, "id"), caveats, added_by, ncaveats, requests,
             nrequests, t);
}

ALGOVIZ_TOPIC("agents/capability-tokens", run);
