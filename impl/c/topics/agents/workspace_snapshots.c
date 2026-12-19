// Snapshots and rewind: an agent's workspace of files is kept as a tree whose nodes are never changed
// once made. Writing a file makes a new leaf and new copies of the directories on the path up to the
// root, and everything else is shared with the tree before. A snapshot is then just a pointer to a root:
// taking one before each step costs nothing, rewinding is moving a pointer back, and two attempts can
// branch from the same snapshot. What a step does outside the workspace, such as sending a message, is
// not in the tree and no rewind brings it back. The steps are scripted; no agent runs here.
#include "algoviz/topic.h"

enum { FILES = 0, COPIED = 1, FULL = 2 };  // the columns of the cost table

// A file or a directory in one or more versions of the workspace. Never changed once the step that
// made it is over.
typedef struct Entry Entry;
typedef AV_VEC(Entry *) Entries;
struct Entry {
  const char *name;
  int version;       // of a file's content; 0 for a directory
  bool is_file;
  Entries children;  // empty for a file
  int made_in;       // the step that made this entry
  AvNode *node;      // its picture
};

typedef struct {
  const char *path;
  int version;
} FileVersion;
typedef AV_VEC(FileVersion) FileVersions;

static bool holds(const Entries *entries, const Entry *entry) {
  for (int k = 0; k < entries->len; k++) {
    if (entries->items[k] == entry) {
      return true;
    }
  }
  return false;
}

static AvStrs split_path(const char *path) {
  AvStrs parts = {0};
  const char *start = path;
  for (const char *p = path;; p++) {
    if (*p == '/' || *p == '\0') {
      av_push(&parts, av_format("%.*s", (int)(p - start), start));
      start = p + 1;
      if (*p == '\0') {
        break;
      }
    }
  }
  return parts;
}

typedef struct {
  AvNodes *nodes;
  Entries all;  // every entry that still exists, in the order made
  int step;
  Entries fresh;  // the entries the last step made
  Entry *current;
  Entries snapshots;
} Workspace;

static AvNode **pictures(const Entries *children) {
  AvNode **nodes = AV_NEW(AvNode *, children->len + 1);
  for (int k = 0; k < children->len; k++) {
    nodes[k] = children->items[k]->node;
  }
  return nodes;
}

static Entry *make(Workspace *w, const char *name, int version, bool is_file, Entries children) {
  AvNode *node = av_nodes_create_label(w->nodes, version, name);
  Entry *entry = AV_NEW(Entry, 1);
  *entry = (Entry){name, version, is_file, children, w->step, node};
  if (!is_file) {
    av_node_set_children(entry->node, pictures(&children), children.len);
  }
  av_push(&w->all, entry);
  return entry;
}

static Entry *build(Workspace *w, const AvJson *spec) {
  if (!av_has(spec, "children")) {
    return make(w, av_get_str(spec, "name"), 1, true, (Entries){0});
  }
  Entries children = {0};
  const AvJson *list = av_get(spec, "children");
  for (int k = 0; k < av_len(list); k++) {
    Entry *child = build(w, av_at(list, k));
    av_push(&children, child);
  }
  return make(w, av_get_str(spec, "name"), 0, false, children);
}

static void new_workspace(Workspace *w, AvTracer *t, const AvJson *spec) {
  *w = (Workspace){0};
  w->nodes = av_nodes(t, "workspace", "tree");
  w->current = build(w, spec);
  av_nodes_pointer(w->nodes, "head", w->current->node);
}

// The number of entries in the tree under `entry`: what a full copy would have to make.
static int count_entries(const Entry *entry) {
  int total = 1;
  for (int k = 0; k < entry->children.len; k++) {
    total += count_entries(entry->children.items[k]);
  }
  return total;
}

// Remember the current tree. Nothing is copied: a snapshot is its root. Returns its number; if
// nothing has changed since the last snapshot, that one is returned.
static int snapshot(Workspace *w) {
  for (int k = 0; k < w->snapshots.len; k++) {
    if (w->snapshots.items[k] == w->current) {
      return k;
    }
  }
  av_push(&w->snapshots, w->current);
  const int number = w->snapshots.len - 1;
  av_node_note(w->current->node, av_format("s%d", number));
  return number;
}

static void begin_step(Workspace *w) {
  for (int k = 0; k < w->fresh.len; k++) {
    av_node_mark(w->fresh.items[k]->node, "idle");
  }
  w->fresh.len = 0;
  w->step++;
}

static void mark_fresh(Workspace *w, Entry *entry) {
  av_node_mark(entry->node, "frontier");
  av_push(&w->fresh, entry);
}

// A version of `entry` in which the file at path[depth:] is new. Entries this step has already made
// are its own to change; anything older is copied, sharing all its other children.
static Entry *write_at(Workspace *w, Entry *entry, const AvStrs *path, int depth) {
  if (depth == path->len) {
    Entry *leaf = make(w, entry->name, entry->version + 1, true, (Entries){0});
    av_node_note(leaf->node, av_format("v%d", leaf->version));
    mark_fresh(w, leaf);
    return leaf;
  }
  int k = 0;
  while (strcmp(entry->children.items[k]->name, path->items[depth]) != 0) {
    k++;
  }
  Entry *changed = write_at(w, entry->children.items[k], path, depth + 1);
  if (entry->made_in == w->step) {
    if (changed != entry->children.items[k]) {
      entry->children.items[k] = changed;
      av_node_set_children(entry->node, pictures(&entry->children), entry->children.len);
    }
    return entry;
  }
  Entries children = {0};
  for (int j = 0; j < entry->children.len; j++) {
    av_push(&children, entry->children.items[j]);
  }
  children.items[k] = changed;
  Entry *copy = make(w, entry->name, 0, false, children);
  mark_fresh(w, copy);
  return copy;
}

// Give the file at `path` new content, in a new version of the tree.
static void write_file(Workspace *w, const AvStrs *path) {
  Entry *root = write_at(w, w->current, path, 0);
  if (root != w->current) {
    w->current = root;
    av_nodes_pointer(w->nodes, "head", root->node);
  }
}

static void reach(Entry *entry, Entries *reached) {
  if (holds(reached, entry)) {
    return;
  }
  av_push(reached, entry);
  for (int k = 0; k < entry->children.len; k++) {
    reach(entry->children.items[k], reached);
  }
}

// Go back to a snapshot: move the pointer. Entries that no snapshot and no current tree reaches any
// more are released. Returns how many were.
static int rewind_to(Workspace *w, int snap) {
  w->current = w->snapshots.items[snap];
  av_nodes_pointer(w->nodes, "head", w->current->node);
  Entries reached = {0};
  for (int k = 0; k < w->snapshots.len; k++) {
    reach(w->snapshots.items[k], &reached);
  }
  Entries kept = {0};
  int released = 0;
  for (int k = 0; k < w->all.len; k++) {
    Entry *entry = w->all.items[k];
    if (holds(&reached, entry)) {
      av_push(&kept, entry);
    } else {
      av_nodes_free(w->nodes, entry->node);
      released++;
    }
  }
  w->all = kept;
  Entries still_fresh = {0};
  for (int k = 0; k < w->fresh.len; k++) {
    if (holds(&kept, w->fresh.items[k])) {
      av_push(&still_fresh, w->fresh.items[k]);
    }
  }
  w->fresh = still_fresh;
  return released;
}

// Every file under `entry` with the version of its content, untraced.
static void files_under(const Entry *entry, const char *path, FileVersions *found) {
  if (entry->is_file) {
    av_push(found, (FileVersion){path, entry->version});
    return;
  }
  for (int k = 0; k < entry->children.len; k++) {
    const Entry *child = entry->children.items[k];
    files_under(child, path[0] == '\0' ? child->name : av_format("%s/%s", path, child->name), found);
  }
}

typedef struct {
  int copied;  // entries copied in all
  int full;    // what full copies would have cost
} Totals;

// Carry out the scripted steps.
static Totals run_steps(Workspace *workspace, const AvJson *steps, AvGrid *cost, AvGrid *outbox, AvTracer *t) {
  int copied_total = 0;
  int full_total = 0;
  AvInts sent_rows = {0};   // rows of the outbox
  AvInts sent_after = {0};  // the snapshot each message was sent after
  int shown = 0;            // the number of snapshots last shown
  for (int s = 0; s < av_len(steps); s++) {
    const AvJson *step = av_at(steps, s);
    const char *kind = av_get_str(step, "do");
    if (strcmp(kind, "rewind") == 0) {
      const int to = (int)av_get_int(step, "to");
      const bool keep = av_get_bool(step, "keep");
      if (keep) {
        const int kept = snapshot(workspace);
        av_notef(t, "Keep this attempt as snapshot s%d, then go back to s%d to try another way", kept, to);
        shown = workspace->snapshots.len;
        av_set(t, "snapshots", av_int(shown));
      }
      const int released = rewind_to(workspace, to);
      if (!keep) {
        av_notef(t, "Rewind to s%d: the pointer moves back, and the %d entries only the abandoned step made are released",
                 to, released);
      }
      int still_sent = 0;
      for (int k = 0; k < sent_rows.len; k++) {
        if (sent_after.items[k] >= to && outbox != NULL) {
          av_grid_mark(outbox, sent_rows.items[k], 0, "target");
          still_sent++;
        }
      }
      if (still_sent > 0) {
        av_note(t,
                "What was sent after that snapshot is not in the tree: the rewind restores every file and "
                "leaves the message sent");
      }
      continue;
    }
    const int before = snapshot(workspace);
    if (workspace->snapshots.len != shown) {
      shown = workspace->snapshots.len;
      av_set(t, "snapshots", av_int(shown));
    }
    begin_step(workspace);
    if (strcmp(kind, "send") == 0 && outbox != NULL) {
      const int row = av_grid_add_row(outbox, av_get_str(step, "text"));
      av_grid_set(outbox, row, 0, workspace->step);
      av_push(&sent_rows, row);
      av_push(&sent_after, before);
      continue;
    }
    const int full = count_entries(workspace->current);
    const AvJson *paths = av_get(step, "paths");
    for (int k = 0; k < av_len(paths); k++) {
      const AvStrs parts = split_path(av_at_str(paths, k));
      write_file(workspace, &parts);
    }
    const int copied = workspace->fresh.len;
    const int row = av_grid_add_row(cost, av_format("step %d: %s", workspace->step, av_get_str(step, "what")));
    av_grid_set(cost, row, FILES, av_len(paths));
    av_grid_set(cost, row, COPIED, copied);
    av_grid_set(cost, row, FULL, full);
    copied_total += copied;
    full_total += full;
    if (copied == full) {
      av_notef(t,
               "Every file changed, so every directory above them is copied too: %d new entries, the same as a full "
               "copy. Nothing is shared with the snapshot",
               copied);
    }
  }
  return (Totals){copied_total, full_total};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "New in this step");
  av_legend(t, "target", "Outside the workspace: a rewind cannot undo it");
  Workspace workspace;
  new_workspace(&workspace, t, av_get(input, "workspace"));
  static const char *const no_rows[] = {""};
  const char *cost_columns[] = {"files written", "entries copied", "full copy"};
  AvGrid *cost = av_table(t, "cost", no_rows, 0, cost_columns, 3);
  bool sends = false;
  const AvJson *steps = av_get(input, "steps");
  for (int k = 0; k < av_len(steps); k++) {
    sends = sends || strcmp(av_get_str(av_at(steps, k), "do"), "send") == 0;
  }
  AvGrid *outbox = NULL;
  if (sends) {
    const char *outbox_columns[] = {"step"};
    outbox = av_table(t, "sent messages", no_rows, 0, outbox_columns, 1);
  }
  const Totals totals = run_steps(&workspace, steps, cost, outbox, t);
  av_set(t, "entries copied in all", av_int(totals.copied));
  av_set(t, "full copies would be", av_int(totals.full));
  FileVersions files = {0};
  files_under(workspace.current, "", &files);
  const char *changed = "";
  for (int k = 0; k < files.len; k++) {
    if (files.items[k].version > 1) {
      changed = av_format("%s%s%s v%d", changed, changed[0] == '\0' ? "" : ", ", files.items[k].path,
                          files.items[k].version);
    }
  }
  Entries versions = {0};
  for (int k = 0; k < workspace.snapshots.len; k++) {
    av_push(&versions, workspace.snapshots.items[k]);
  }
  if (!holds(&versions, workspace.current)) {
    av_push(&versions, workspace.current);
  }
  int held = 0;
  for (int k = 0; k < versions.len; k++) {
    held += count_entries(versions.items[k]);
  }
  av_notef(t,
           "The workspace ends with %s. The %d versions still kept (the snapshots and the workspace as it is now) are "
           "held in %d entries; as separate copies they would take %d",
           changed[0] == '\0' ? "every file as it began" : changed, versions.len, workspace.all.len, held);
}

ALGOVIZ_TOPIC("agents/workspace-snapshots", run);
