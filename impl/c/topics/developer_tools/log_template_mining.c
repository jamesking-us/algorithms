// Log template mining with a Drain-style parse tree. Each log line is split into tokens and routed
// down a tree of fixed depth: first by its number of tokens, then by its first few tokens (a token
// holding a digit is routed as the wildcard <*>, since it is probably a variable). The leaf it reaches
// holds a short list of templates of that length. The line joins the most similar template if the share
// of positions where the two agree reaches a threshold, and every position where they differ becomes
// <*>; otherwise the line starts a new template. Wildcards in a template count as neither agreeing nor
// differing, as in the original algorithm.
#include "algoviz/topic.h"

static const char *const WILDCARD = "<*>";
enum { LINE = 0, TEMPLATE = 1 };  // the rows of the comparison table

static bool has_digit(const char *token) {
  for (const char *p = token; *p != '\0'; p++) {
    if (*p >= '0' && *p <= '9') return true;
  }
  return false;
}

static AvStrs split(const char *line) {
  AvStrs tokens = {0};
  const char *start = line;
  for (const char *p = line;; p++) {
    if (*p == ' ' || *p == '\0') {
      if (p > start) av_push(&tokens, av_format("%.*s", (int)(p - start), start));
      start = p + 1;
      if (*p == '\0') break;
    }
  }
  return tokens;
}

static const char *join(const AvStrs *tokens) {
  const char *text = "";
  for (int k = 0; k < tokens->len; k++) text = av_format("%s%s%s", text, k > 0 ? " " : "", tokens->items[k]);
  return text;
}

// How many positions agree, and how many of the template's tokens are wildcards.
static void similarity(const AvStrs *tmpl, const AvStrs *tokens, int *same, int *wildcards) {
  *same = 0;
  *wildcards = 0;
  for (int k = 0; k < tmpl->len && k < tokens->len; k++) {
    if (strcmp(tmpl->items[k], WILDCARD) == 0) {
      (*wildcards)++;
    } else if (strcmp(tmpl->items[k], tokens->items[k]) == 0) {
      (*same)++;
    }
  }
}

// A node of the parse tree: its children by key, and for a leaf the templates in it.
typedef struct {
  AvStrs keys;
  AvInts below;
  AvInts group;
} TreeNode;
typedef AV_VEC(TreeNode) TreeNodes;
typedef AV_VEC(AvStrs) Templates;

typedef struct {
  int depth;      // how many leading tokens route a line
  int threshold;  // in percent
  AvTracer *t;
  AvGraph *tree;
  int root;
  AvGrid *compare;
  TreeNodes children;  // tree node -> key -> child, and leaf node -> the templates in it
  Templates templates;
  AvInts counts;
  AvInts template_node;  // the tree node drawn for each template
  const char **shown[2];
  const char **marks[2];
  int width;
  AvInts lit;  // the tree nodes marked for the current line
  bool split_noted;
  const char *shown_template;  // the template the variables show; "" for none
} Miner;

static Miner *make_miner(int depth, int threshold, int width, AvTracer *t) {
  Miner *m = AV_NEW(Miner, 1);
  m->depth = depth;
  m->threshold = threshold;
  m->t = t;
  m->tree = av_empty_graph(t, "parse tree", true, "layers-down");
  m->root = av_graph_add_node(m->tree, "root");
  static const char *const rows[] = {"line", "template"};
  const char **columns = AV_NEW(const char *, width + 1);
  for (int k = 0; k < width; k++) columns[k] = av_format("%d", k + 1);
  m->compare = av_table(t, "compare", rows, 2, columns, width);
  m->width = width;
  for (int r = 0; r < 2; r++) {
    m->shown[r] = AV_NEW(const char *, width + 1);
    m->marks[r] = AV_NEW(const char *, width + 1);
    for (int k = 0; k < width; k++) {
      m->shown[r][k] = "";
      m->marks[r][k] = "idle";
    }
  }
  m->shown_template = "";
  TreeNode first = {{0}, {0}, {0}};
  av_push(&m->children, first);
  return m;
}

static void mark_cell(Miner *m, int row, int k, const char *state) {
  if (strcmp(m->marks[row][k], state) != 0) {
    av_grid_mark(m->compare, row, k, state);
    m->marks[row][k] = state;
  }
}

// Put tokens in one row of the comparison table, changing only cells that differ.
static void show_row(Miner *m, int row, const AvStrs *tokens) {
  for (int k = 0; k < m->width; k++) {
    const char *text = k < tokens->len ? tokens->items[k] : "";
    if (strcmp(text, m->shown[row][k]) != 0) {
      if (text[0] == '\0') {
        av_grid_clear(m->compare, row, k);
      } else {
        av_grid_set_text(m->compare, row, k, text);
      }
      m->shown[row][k] = text;
    }
    if (text[0] == '\0') mark_cell(m, row, k, "idle");
  }
}

// Show template `number` (-1 for none) in the variables, if it changes.
static void show_template(Miner *m, int number) {
  const char *text = number < 0 ? "" : av_format("T%d: %s", number + 1, join(&m->templates.items[number]));
  if (strcmp(text, m->shown_template) == 0) return;
  if (number < 0) {
    av_set(m->t, "template", av_null());
  } else {
    av_set(m->t, "template", av_str(text));
  }
  m->shown_template = text;
}

static void light(Miner *m, int node) {
  av_graph_mark_node(m->tree, node, "active");
  av_push(&m->lit, node);
}

// The child of a tree node under `key`, made if it is new.
static int child(Miner *m, int node, const char *key) {
  const int found = av_strs_index(&m->children.items[node].keys, key);
  if (found >= 0) return m->children.items[node].below.items[found];
  const int made = av_graph_add_node(m->tree, key);
  av_graph_add_edge(m->tree, node, made, 1);
  TreeNode fresh = {{0}, {0}, {0}};
  av_push(&m->children, fresh);
  av_push(&m->children.items[node].keys, key);
  av_push(&m->children.items[node].below, made);
  return made;
}

// Walk from the root to the leaf for these tokens, making nodes as needed.
static int route(Miner *m, const AvStrs *tokens) {
  const char *key = av_format("len %d", tokens->len);
  if (!av_strs_contains(&m->children.items[m->root].keys, key) && m->templates.len > 0) {
    av_note(m->t, av_format("The first line with %d tokens: it can only join a template of the same length",
                            tokens->len));
  }
  int node = child(m, m->root, key);
  light(m, node);
  for (int k = 0; k < m->depth && k < tokens->len; k++) {
    const char *token = tokens->items[k];
    node = child(m, node, has_digit(token) ? WILDCARD : token);
    light(m, node);
  }
  return node;
}

// Parse one line and return the number of the template it joins.
static int add(Miner *m, const char *line) {
  for (int k = 0; k < m->lit.len; k++) av_graph_mark_node(m->tree, m->lit.items[k], "idle");
  m->lit.len = 0;
  const AvStrs tokens = split(line);
  const int n = tokens.len;
  show_row(m, LINE, &tokens);
  for (int k = 0; k < n; k++) mark_cell(m, LINE, k, k < m->depth ? "active" : "idle");
  const int leaf = route(m, &tokens);
  // The leaf's list of templates, looked up afresh each time: the list of tree nodes can grow.
#define GROUP (&m->children.items[leaf].group)
  if (GROUP->len == 0) {
    const AvStrs none = {0};
    show_row(m, TEMPLATE, &none);
    show_template(m, -1);
    av_set(m->t, "similarity", av_str("no template in this leaf yet"));
  }
  int best = -1;
  int best_same = -1;
  int best_wildcards = -1;
  for (int g = 0; g < GROUP->len; g++) {
    const int number = GROUP->items[g];
    const AvStrs *tmpl = &m->templates.items[number];
    show_row(m, TEMPLATE, tmpl);
    show_template(m, number);
    for (int k = 0; k < tmpl->len; k++) {
      const char *word = tmpl->items[k];
      if (strcmp(word, WILDCARD) == 0) {
        mark_cell(m, TEMPLATE, k, "frontier");
      } else {
        mark_cell(m, TEMPLATE, k, strcmp(word, tokens.items[k]) == 0 ? "done" : "rejected");
      }
    }
    int same;
    int wildcards;
    similarity(tmpl, &tokens, &same, &wildcards);
    av_set(m->t, "similarity", av_str(av_format("T%d: %d/%d = %d%%", number + 1, same, n, same * 100 / n)));
    if (same > best_same || (same == best_same && wildcards > best_wildcards)) {
      best = number;
      best_same = same;
      best_wildcards = wildcards;
    }
  }
  if (best >= 0 && best_same * 100 >= m->threshold * n) {
    m->counts.items[best]++;
    AvStrs *tmpl = &m->templates.items[best];
    bool changed = false;
    for (int k = 0; k < tmpl->len; k++) {
      if (strcmp(tmpl->items[k], WILDCARD) != 0 && strcmp(tmpl->items[k], tokens.items[k]) != 0) {
        tmpl->items[k] = WILDCARD;
        changed = true;
      }
    }
    if (changed) {
      show_row(m, TEMPLATE, tmpl);
      for (int k = 0; k < tmpl->len; k++) {
        if (strcmp(tmpl->items[k], WILDCARD) == 0) mark_cell(m, TEMPLATE, k, "frontier");
      }
      av_note(m->t, av_format("T%d absorbs the line: the positions that differ become %s", best + 1, WILDCARD));
    }
  } else {
    if (best >= 0 && !m->split_noted) {
      m->split_noted = true;
      av_note(m->t, av_format("No template in this leaf reaches %d%%: the line starts a new one", m->threshold));
    }
    best = m->templates.len;
    AvStrs copy = {0};  // the template is changed in place later: give it its own list
    for (int k = 0; k < n; k++) av_push(&copy, tokens.items[k]);
    av_push(&m->templates, copy);
    av_push(&m->counts, 1);
    av_push(GROUP, best);
    const int node = av_graph_add_node(m->tree, av_format("T%d", best + 1));
    TreeNode fresh = {{0}, {0}, {0}};
    av_push(&m->children, fresh);
    av_graph_add_edge(m->tree, leaf, node, 1);
    av_push(&m->template_node, node);
  }
#undef GROUP
  show_template(m, best);
  av_graph_set_value(m->tree, m->template_node.items[best], m->counts.items[best]);
  light(m, m->template_node.items[best]);
  return best;
}

// Parse every line; return the template each line joined.
static AvInts mine(const AvStrs *lines, int depth, int threshold, AvTracer *t) {
  int width = 0;
  for (int k = 0; k < lines->len; k++) {
    const int size = split(lines->items[k]).len;
    if (size > width) width = size;
  }
  Miner *miner = make_miner(depth, threshold, width, t);
  av_set(t, "threshold", av_str(av_format("%d%%", threshold)));
  AvInts joined = {0};
  const int count = lines->len;
  for (int k = 0; k < count; k++) {
    const AvStrs tokens = split(lines->items[k]);
    av_set(t, "line", av_str(av_format("%d of %d: %s", k + 1, count, join(&tokens))));
    av_push(&joined, add(miner, lines->items[k]));
  }
  AvSymbolList *listing = av_symbol_list(t, "templates");
  for (int k = 0; k < miner->templates.len; k++) {
    av_symbol_list_append(listing, av_format("T%d (%d): %s", k + 1, miner->counts.items[k],
                                             join(&miner->templates.items[k])));
  }
  av_note(t, av_format("%d lines, %d templates at a threshold of %d%%", count, miner->templates.len, threshold));
  return joined;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Route");
  av_legend(t, "done", "Agrees");
  av_legend(t, "rejected", "Differs");
  av_legend(t, "frontier", "Wildcard");
  AvStrs lines = {0};
  const AvJson *list = av_get(input, "lines");
  for (int k = 0; k < av_len(list); k++) av_push(&lines, av_as_str(av_at(list, k)));
  mine(&lines, (int)av_get_int(input, "depth"), (int)av_get_int(input, "threshold"), t);
}

ALGOVIZ_TOPIC("developer-tools/log-template-mining", run);
