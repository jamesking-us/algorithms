// Git object store: every object is kept under the hash of its own content. A blob is the content of
// one file, a tree is a directory listing (names and the hashes of blobs), and a commit names one tree, its
// parent commits and a message. Writing content that is already there finds the same hash and stores
// nothing, so a commit that changes one file adds one blob, one tree and one commit, and shares the rest.
#include <stdint.h>

#include "algoviz/topic.h"

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
static uint32_t fnv1a(const char *text) {
  uint32_t h = 2166136261u;
  for (const char *p = text; *p != '\0'; p++) {
    h ^= (unsigned char)*p;
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
static int fold16(uint32_t h) { return (int)((h >> 16) ^ (h % 65536)); }

// A 16-bit hash as four hexadecimal digits.
static const char *hex4(int h) {
  const char *digits = "0123456789abcdef";
  char out[5];
  int n = 0;
  for (int shift = 12; shift >= 0; shift -= 4) {
    out[n++] = digits[(h >> shift) % 16];
  }
  out[n] = '\0';
  return av_strdup(out);
}

// One object names another: the object, the object it names, and under which name.
typedef struct {
  int source;
  int target;
  const char *name;
} Link;
typedef AV_VEC(Link) Links;

// A file of a snapshot: its name and its content.
typedef struct {
  const char *name;
  const char *content;
} File;
typedef AV_VEC(File) Files;

// One step of the history: a commit to make.
typedef struct {
  const char *name;
  const char *branch;
  AvStrs parents;
  Files files;
} Step;
typedef AV_VEC(Step) Steps;

// The objects, each found by the hash of its content. With a picture, every write is shown on it.
typedef struct {
  AvInts hashes;
  AvStrs contents;
  Links links;
  int found;          // how many writes found their object already stored
  AvInts touched;     // the objects the commit being made has written or found
  AvGraph *picture;
  AvTracer *t;
} Store;

static int store_size(const Store *s) { return s->hashes.len; }

static void show(Store *s, int k, const char *state) {
  av_push(&s->touched, k);
  if (s->picture != NULL) {
    av_graph_mark_node(s->picture, k, state);
  }
}

// Store this content under its hash, unless an object with that hash is already there. Return the
// object's number.
static int put(Store *s, const char *content) {
  const int h = fold16(fnv1a(content));
  av_set(s->t, "content", av_str(content));
  av_set(s->t, "hash", av_str(hex4(h)));
  for (int k = 0; k < store_size(s); k++) {
    if (s->hashes.items[k] == h) {
      s->found++;
      show(s, k, "path");
      return k;
    }
  }
  av_push(&s->hashes, h);
  av_push(&s->contents, content);
  show(s, store_size(s) - 1, "done");
  return store_size(s) - 1;
}

// Record that object `source` names object `target`. This is already said by the content of `source`;
// the list is kept for the picture.
static void link_objects(Store *s, int source, int target, const char *name) {
  av_push(&s->links, (Link){source, target, name});
  if (s->picture != NULL) {
    av_graph_mark_edge(s->picture, source, target, "visited");
    av_graph_label_edge(s->picture, source, target, name);
  }
}

// The commit is made: what it wrote or found is now simply in the store.
static void settle(Store *s) {
  if (s->picture != NULL) {
    for (int k = 0; k < s->touched.len; k++) {
      av_graph_mark_node(s->picture, s->touched.items[k], "visited");
    }
  }
  s->touched.len = 0;
}

// The files in order of name (an insertion sort), so that one directory always gives one listing.
static Files by_name(const Files *files) {
  Files ordered = {0};
  for (int k = 0; k < files->len; k++) {
    av_push(&ordered, files->items[k]);
  }
  for (int i = 1; i < ordered.len; i++) {
    int j = i;
    while (j > 0 && strcmp(ordered.items[j].name, ordered.items[j - 1].name) < 0) {
      const File swap = ordered.items[j];
      ordered.items[j] = ordered.items[j - 1];
      ordered.items[j - 1] = swap;
      j--;
    }
  }
  return ordered;
}

// Write a snapshot: a blob for each file, a tree that lists them, and a commit that names the tree and
// the parent commits. Return the commit object's number.
static int commit(Store *store, const char *message, const Files *files, const AvInts *parents) {
  const char *listing = "tree";
  AvStrs names = {0};  // for each different blob in the tree, the file names it is listed under
  AvInts blobs = {0};
  const Files ordered = by_name(files);
  for (int k = 0; k < ordered.len; k++) {
    const File *file = &ordered.items[k];
    const int blob = put(store, av_format("blob %s", file->content));
    listing = av_format("%s %s=%s", listing, file->name, hex4(store->hashes.items[blob]));
    const int seen = av_ints_index(&blobs, blob);
    if (seen >= 0) {
      names.items[seen] = av_format("%s, %s", names.items[seen], file->name);  // two files with the same content are one blob
    } else {
      av_push(&blobs, blob);
      av_push(&names, file->name);
    }
  }
  int stored = store_size(store);
  const int tree = put(store, listing);
  if (tree == stored) {  // a new tree
    for (int k = 0; k < blobs.len; k++) {
      link_objects(store, tree, blobs.items[k], names.items[k]);
    }
  }
  const char *text = av_format("commit %s tree=%s", message, hex4(store->hashes.items[tree]));
  for (int k = 0; k < parents->len; k++) {
    text = av_format("%s parent=%s", text, hex4(store->hashes.items[parents->items[k]]));
  }
  stored = store_size(store);
  const int made = put(store, text);
  if (made == stored) {
    link_objects(store, made, tree, "tree");
    for (int k = 0; k < parents->len; k++) {
      link_objects(store, made, parents->items[k], "parent");
    }
  }
  return made;
}

// Make every commit of the history, in order. Return the object number of each commit.
static AvInts play(const Steps *history, Store *store, AvTracer *t) {
  AvInts made = {0};
  for (int s = 0; s < history->len; s++) {
    const Step *step = &history->items[s];
    AvInts parents = {0};
    for (int p = 0; p < step->parents.len; p++) {
      for (int k = 0; k < made.len; k++) {
        if (strcmp(history->items[k].name, step->parents.items[p]) == 0) {
          av_push(&parents, made.items[k]);
        }
      }
    }
    const int before = store_size(store);
    const int found = store->found;
    av_set(t, "commit", av_str(step->name));
    const int object = commit(store, step->name, &step->files, &parents);
    av_push(&made, object);
    av_set(t, "objects stored", av_int(store_size(store)));
    const int wrote = store_size(store) - before;
    if (store->found > found) {
      av_notef(t, "%s wrote %d new object%s and found %d already stored", step->name, wrote, wrote != 1 ? "s" : "",
               store->found - found);
    } else {
      av_notef(t, "%s wrote %d new objects: nothing it needed was stored yet", step->name, wrote);
    }
    settle(store);
  }
  return made;
}

// Where each object goes in the picture: commits in a row at the top, the tree of each under its first
// commit, blobs along the bottom.
static AvJson *drawing(const Steps *history, const Store *plan, const AvInts *commits) {
  const int count = plan->hashes.len;
  double *x = AV_NEW(double, count + 1);
  double *y = AV_NEW(double, count + 1);
  bool *is_commit = AV_NEW(bool, count + 1);
  bool *is_tree = AV_NEW(bool, count + 1);
  for (int i = 0; i < commits->len; i++) {
    const int c = commits->items[i];
    is_commit[c] = true;
    x[c] = (2.0 * (double)i + 1) / (2.0 * (double)commits->len);
    y[c] = strcmp(history->items[i].branch, "main") == 0 ? 0.08 : 0.3;
  }
  int trees = 0;
  for (int k = 0; k < plan->links.len; k++) {
    const Link *link = &plan->links.items[k];
    if (strcmp(link->name, "tree") == 0 && !is_tree[link->target]) {
      is_tree[link->target] = true;
      trees++;
      x[link->target] = x[link->source];
      y[link->target] = 0.62;
    }
  }
  const int blobs = count - commits->len - trees;
  int seen = 0;
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  for (int k = 0; k < count; k++) {
    if (!is_commit[k] && !is_tree[k]) {
      x[k] = (2.0 * seen + 1) / (2.0 * blobs);
      y[k] = 0.94;
      seen++;
    }
    AvJson *node = av_json_push(nodes, av_json(av_json_object()));
    av_json_put(node, "label", av_str(hex4(plan->hashes.items[k])));
    av_json_put(node, "x", av_real(x[k]));
    av_json_put(node, "y", av_real(y[k]));
  }
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int k = 0; k < plan->links.len; k++) {
    const int pair[2] = {plan->links.items[k].source, plan->links.items[k].target};
    av_json_push(edges, av_int_list(pair, 2));
  }
  return spec;
}

static Steps read_history(const AvJson *input) {
  Steps history = {0};
  const AvJson *entries = av_get(input, "commits");
  for (int i = 0; i < av_len(entries); i++) {
    const AvJson *entry = av_at(entries, i);
    Step step = {av_get_str(entry, "name"), av_get_str(entry, "branch"), {0}, {0}};
    const AvJson *parents = av_get(entry, "parents");
    for (int k = 0; k < av_len(parents); k++) {
      av_push(&step.parents, av_at_str(parents, k));
    }
    const AvJson *files = av_get(entry, "files");
    for (int k = 0; k < av_len(files); k++) {
      av_push(&step.files, (File){av_at_str(av_at(files, k), 0), av_at_str(av_at(files, k), 1)});
    }
    av_push(&history, step);
  }
  return history;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Not written yet");
  av_legend(t, "done", "Written by this commit");
  av_legend(t, "path", "Already stored: found by its hash, not written again");
  av_legend(t, "visited", "In the store");
  const Steps history = read_history(input);
  // A first run, not shown, finds out which objects there will be, so that the picture has a place for each.
  AvTracer *quiet = av_tracer_none();
  Store plan = {0};
  plan.t = quiet;
  const AvInts commits = play(&history, &plan, quiet);
  AvGraph *picture = av_graph(t, "objects", drawing(&history, &plan, &commits), NULL);
  for (int k = 0; k < av_graph_size(picture); k++) {
    av_graph_mark_node(picture, k, "rejected");
  }
  Store store = {0};
  store.picture = picture;
  store.t = t;
  play(&history, &store, t);
  int whole = 0;
  for (int s = 0; s < history.len; s++) {
    whole += 2 + history.items[s].files.len;
  }
  av_notef(t, "%d snapshot%s stored whole would be %d objects. Stored by content they are %d", history.len,
           history.len != 1 ? "s" : "", whole, store_size(&store));
}

ALGOVIZ_TOPIC("developer-tools/git-object-store", run);
