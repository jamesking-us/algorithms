// Tests for the tracer library itself: Prng and fmath against the shared vectors, JSON, events, and
// the calls behind spec/tracer-vectors.json.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "algoviz/topic.h"

static int failures = 0;

#define CHECK(condition)                                                \
  do {                                                                  \
    if (!(condition)) {                                                 \
      ++failures;                                                       \
      fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
    }                                                                   \
  } while (0)

static char *read_file(const char *path) {
  FILE *in = fopen(path, "rb");
  if (in == NULL) {
    fprintf(stderr, "cannot read %s\n", path);
    exit(1);
  }
  fseek(in, 0, SEEK_END);
  long size = ftell(in);
  fseek(in, 0, SEEK_SET);
  char *text = av_alloc((size_t)size + 1);
  size_t got = fread(text, 1, (size_t)size, in);
  text[got] = '\0';
  fclose(in);
  return text;
}

static AvJson *read_spec(const char *name) { return av_json_parse(read_file(av_format("%s/%s", SPEC_DIR, name))); }

// Everything written to a temporary file, as one string.
static char *contents(FILE *out) {
  fflush(out);
  long size = ftell(out);
  rewind(out);
  char *text = av_alloc((size_t)size + 1);
  size_t got = fread(text, 1, (size_t)size, out);
  text[got] = '\0';
  return text;
}

// The lines of a trace, parsed.
static int parse_lines(char *text, AvJson **events, int max) {
  int count = 0;
  for (char *line = strtok(text, "\n"); line != NULL && count < max; line = strtok(NULL, "\n")) {
    events[count++] = av_json_parse(line);
  }
  return count;
}

static void test_prng_vectors(void) {
  AvJson *spec = read_spec("prng-vectors.json");
  const AvJson *vectors = av_get(spec, "vectors");
  CHECK(av_len(vectors) > 0);
  for (int v = 0; v < av_len(vectors); v++) {
    const AvJson *vector = av_at(vectors, v);
    uint64_t seed = strtoull(av_get_str(vector, "seed"), NULL, 10);
    AvPrng a = av_prng(seed);
    const AvJson *u64 = av_get(vector, "next_u64");
    for (int k = 0; k < av_len(u64); k++) CHECK(av_prng_next_u64(&a) == strtoull(av_at_str(u64, k), NULL, 10));
    AvPrng b = av_prng(seed);
    const AvJson *ints = av_get(vector, "next_int_100");
    for (int k = 0; k < av_len(ints); k++) CHECK(av_prng_next_int(&b, 100) == av_at_int(ints, k));
    AvPrng c = av_prng(seed);
    const AvJson *doubles = av_get(vector, "next_double");
    for (int k = 0; k < av_len(doubles); k++) CHECK(av_prng_next_double(&c) == av_at_real(doubles, k));
    AvPrng d = av_prng(seed);
    int items[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    av_prng_shuffle(&d, items, 10);
    const AvJson *shuffled = av_get(vector, "shuffle_0_to_9");
    for (int k = 0; k < 10; k++) CHECK(items[k] == av_at_int(shuffled, k));
    AvPrng e = av_prng(seed);
    double reals[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    av_prng_shuffle_any(&e, reals, 10, sizeof reals[0]);
    for (int k = 0; k < 10; k++) CHECK(reals[k] == av_at_real(shuffled, k));
    AvPrng g = av_prng(seed);
    const AvJson *gaussians = av_get(vector, "next_gaussian");
    for (int k = 0; k < av_len(gaussians); k++) CHECK(av_prng_next_gaussian(&g) == av_at_real(gaussians, k));
  }
}

static void check_function(const AvJson *functions, const char *name, double (*f)(double)) {
  const AvJson *entries = av_get(functions, name);
  CHECK(av_len(entries) > 0);
  for (int k = 0; k < av_len(entries); k++) {
    double x = av_at_real(av_at(entries, k), 0);
    double expected = av_at_real(av_at(entries, k), 1);
    if (f(x) != expected) {
      ++failures;
      fprintf(stderr, "fmath %s(%.17g) = %.17g, expected %.17g\n", name, x, f(x), expected);
    }
  }
}

static void test_fmath_vectors(void) {
  const AvJson *functions = av_get(read_spec("fmath-vectors.json"), "functions");
  check_function(functions, "exp", av_exp);
  check_function(functions, "log", av_log);
  check_function(functions, "sin", av_sin);
  check_function(functions, "cos", av_cos);
  check_function(functions, "tanh", av_tanh);
  check_function(functions, "sigmoid", av_sigmoid);
}

static void test_json(void) {
  AvJson *value = av_json_parse("{\"a\":[1,-2,3.5,true,false,null],\"s\":\"q\\\"\\\\\\n\\u00e9\\ud83d\\ude00\",\"o\":{\"k\":1e-7}}");
  CHECK(av_at_int(av_get(value, "a"), 0) == 1);
  CHECK(av_at_real(av_get(value, "a"), 2) == 3.5);
  CHECK(av_is_null(av_at(av_get(value, "a"), 5)));
  CHECK(strcmp(av_get_str(value, "s"), "q\"\\\n\xC3\xA9\xF0\x9F\x98\x80") == 0);
  CHECK(av_get_real(av_get(value, "o"), "k") == 1e-7);
  CHECK(av_is_null(av_get(value, "missing")));
  CHECK(!av_has(value, "missing"));

  FILE *out = tmpfile();
  av_write_json(out, value);
  AvJson *again = av_json_parse(contents(out));
  fclose(out);
  CHECK(av_json_equal(value, again));

  // Reals are written as the shortest text that reads back the same.
  const double reals[] = {1.0, 0.1, -0.5, 1e-7, 2.5e20, 1.0 / 3.0, 123456789.0, -0.0, 5e-324};
  const char *texts[] = {"1", "0.1", "-0.5", "1e-07", "2.5e+20", "0.333333333333333", "123456789", "-0", "4.94065645841247e-324"};
  for (int k = 0; k < (int)(sizeof reals / sizeof reals[0]); k++) {
    char buf[32];
    av_real_text(buf, reals[k]);
    CHECK(strtod(buf, NULL) == reals[k]);
    if (k != 5 && k != 8) CHECK(strcmp(buf, texts[k]) == 0);
  }
  char third[32];
  av_real_text(third, 1.0 / 3.0);
  CHECK(strcmp(third, "0.3333333333333333") == 0);

  // Building.
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *rows = av_json_put(spec, "values", av_json(av_json_array()));
  av_json_push(rows, av_int_list((int[]){1, 2}, 2));
  av_json_push(rows, av_raw("[3, null]"));
  CHECK(av_json_equal(spec, av_json_parse("{\"values\":[[1,2],[3,null]],\"directed\":true}")));
}

static void test_events(void) {
  FILE *out = tmpfile();
  AvTracer *t = av_tracer_new(out);
  AvArray *a = av_array_json(t, "a", av_json_parse("[3,1,2]"));
  CHECK(av_array_less(a, 1, 0));
  av_array_swap(a, 0, 1);
  CHECK(av_array_values(a)[0] == 1 && av_array_values(a)[1] == 3 && av_array_values(a)[2] == 2);
  av_enter_with(t, "sort", {"lo", av_int(0)}, {"hi", av_int(2)});
  av_set(t, "pivot", av_real(2.5));
  av_pause(t);
  av_note(t, "not recorded");
  av_resume(t);
  av_notef(t, "%d of %d", 1, 2);
  av_exit(t);
  AvJson *events[16];
  int count = parse_lines(contents(out), events, 16);
  fclose(out);
  CHECK(count == 7);
  for (int k = 0; k < count; k++) CHECK(av_get_int(events[k], "line") > 0);
  CHECK(av_json_equal(av_get(events[3], "args"), av_json_parse("{\"hi\":2,\"lo\":0}")));
  CHECK(strcmp(av_get_str(events[5], "text"), "1 of 2") == 0);

  AvTracer *silent = av_tracer_none();
  AvArray *b = av_array(silent, "b", ((int[]){2, 1}), 2);
  av_array_swap(b, 0, 1);
  CHECK(av_array_peek(b, 0) == 1 && av_array_peek(b, 1) == 2);
}

static double sum(void *context, double x, double y) {
  (void)context;
  return x + y;
}

// The calls behind spec/tracer-vectors.json, as in impl/python/tests/test_tracer_extensions.py.
static void record_extensions(AvTracer *t) {
  AvGraph *g = av_empty_graph(t, "history", true, "layers");
  int a = av_graph_add_node(g, "A");
  int b = av_graph_add_node_xy(g, "B", 0.5, 0.25);
  av_graph_add_edge(g, a, b, 1);
  int c = av_graph_add_node(g, "C");
  av_graph_add_edge(g, b, c, 2.5);
  av_graph_add_edge(g, a, c, 1);
  av_graph_remove_edge(g, a, b);
  CHECK(av_graph_size(g) == 3);
  CHECK(av_graph_edge_count(g) == 2 && av_graph_edge(g, 0).u == 1 && av_graph_edge(g, 0).weight == 2.5 &&
        av_graph_edge(g, 1).v == 2);
  CHECK(av_graph_degree(g, a) == 1);
  for (int k = 0; k < av_graph_degree(g, a); k++) CHECK(av_graph_neighbor(g, a, k) == 2);

  AvGraph *h = av_graph(t, "h", av_json_parse("{\"directed\":false,\"nodes\":[{\"label\":\"X\"},{\"label\":\"Y\"}],\"edges\":[[0,1]]}"),
                        "layers-down");
  av_graph_remove_edge(h, 1, 0);
  CHECK(av_graph_edge_count(h) == 0);

  const char *series[] = {"cost", "queue"};
  const char *steps[] = {"queue"};
  AvPlot *chart = av_plot_with(t, "chart", series, 2, "step", "size",
                               ((AvPlotOptions){.log_y = true, .y_min = 1, .y_max = 1000, .steps = steps, .step_count = 1}));
  av_plot_add(chart, "queue", 1, 4);
  av_plot_reference(chart, "budget", 250.5);
  av_plot_clear_reference(chart, "budget");

  AvPlane *plane = av_plane(t, "region", av_json_parse("{\"x_min\":0,\"x_max\":1,\"y_min\":0,\"y_max\":1}"));
  av_plane_field_scaled(plane, 2, 2, sum, NULL, false, 0, 4);
  const double box[] = {0.25, 0.25, 0.75, 0.25, 0.75, 0.75};
  av_plane_filled_path(plane, "box", box, 3, "tree");

  AvSymbolQueue *q = av_symbol_queue(t, "ready");
  av_symbol_queue_push(q, "P1");
  av_symbol_queue_push(q, "P2");
  CHECK(strcmp(av_symbol_queue_pop(q), "P1") == 0);
  AvSymbolList *words = av_symbol_list(t, "words");
  av_symbol_list_append(words, "cat");
  AvSymbolPriorityQueue *jobs = av_symbol_priority_queue(t, "jobs");
  av_symbol_priority_queue_push(jobs, "b", 2);
  av_symbol_priority_queue_push(jobs, "a", 2);
  av_symbol_priority_queue_push(jobs, "c", 1);
  CHECK(strcmp(av_symbol_priority_queue_pop(jobs), "c") == 0);
  CHECK(strcmp(av_symbol_priority_queue_pop(jobs), "a") == 0);

  const char *labels[] = {"a", "b", "c"};
  AvArray *counts = av_labelled_array(t, "counts", ((int[]){3, 0, 2}), 3, labels);
  av_array_swap(counts, 0, 2);
}

static void test_extensions_match_shared_vectors(void) {
  FILE *out = tmpfile();
  record_extensions(av_tracer_new(out));
  AvJson *events[64];
  int count = parse_lines(contents(out), events, 64);
  fclose(out);
  const AvJson *expected = av_get(read_spec("tracer-vectors.json"), "events");
  CHECK(count == av_len(expected));
  for (int k = 0; k < count && k < av_len(expected); k++) {
    CHECK(av_get_int(events[k], "line") > 0);
    AvJson *fields = av_json_object();
    for (int f = 0; f < events[k]->count; f++) {
      if (strcmp(events[k]->keys[f], "line") != 0) av_json_put(fields, events[k]->keys[f], av_json(events[k]->items[f]));
    }
    if (!av_json_equal(fields, av_at(expected, k))) {
      ++failures;
      fprintf(stderr, "event %d differs: ", k);
      av_write_json(stderr, fields);
      fputc('\n', stderr);
    }
  }
}

// The other structures, against events written out by hand from the Python tracer's behaviour.
static void test_other_structures(void) {
  FILE *out = tmpfile();
  AvTracer *t = av_tracer_new(out);
  AvGrid *grid = av_grid(t, "maze", av_json_parse("{\"cells\":[\"..#\",\"...\"]}"));
  CHECK(av_grid_is_wall(grid, 0, 2) && av_grid_neighbor_count(grid, av_grid_cell(grid, 0, 1)) == 2);
  CHECK(av_grid_neighbor(grid, av_grid_cell(grid, 0, 1), 1) == av_grid_cell(grid, 0, 0));
  const char *rows[] = {"x"};
  const char *cols[] = {"a", "b"};
  AvGrid *table = av_table(t, "dp", rows, 1, cols, 2);
  av_grid_set_real(table, 0, 1, 1.5);
  av_grid_set_text(table, 0, 0, "∞");
  CHECK(av_grid_add_row(table, "y") == 1);
  AvNodes *nodes = av_nodes(t, "tree", "tree");
  AvNode *root = av_nodes_create(nodes, 5);
  AvNode *leaf = av_nodes_create_label(nodes, 7, "seven");
  av_node_set_left(root, leaf);
  CHECK(av_node_left(root) == leaf && av_node_right(root) == NULL && av_node_value(leaf) == 7);
  av_nodes_pointer(nodes, "cur", NULL);
  AvNode *keys = av_nodes_create_keys(nodes, ((int[]){10, 20}), 2);
  av_node_set_children(keys, ((AvNode *[]){root, leaf}), 2);
  AvBuckets *buckets = av_buckets(t, "table", 2);
  av_buckets_put(buckets, 1, 42);
  av_buckets_put_value_label(buckets, 1, 7, 70, "seven");
  CHECK(av_buckets_key(buckets, 1, 1) == 7 && av_buckets_value(buckets, 1, 1) == 70);
  av_buckets_remove(buckets, 1, 0);
  CHECK(av_buckets_size(buckets, 1) == 1);
  AvText *text = av_text(t, "s", "abc");
  av_text_set(text, 1, 'X');
  av_text_insert(text, 0, ">>");
  av_text_remove(text, 4, 1);
  CHECK(strcmp(av_text_str(text), ">>aX") == 0);
  av_text_append(text, "!");
  av_text_clear(text);
  CHECK(av_text_size(text) == 0);
  const char *names[] = {"A", "B", "C"};
  AvPegs *pegs = av_pegs(t, "towers", names, 3, 2);
  av_pegs_move(pegs, 0, 2);
  CHECK(av_pegs_top(pegs, 2) == 1 && av_pegs_height(pegs, 0) == 1);
  AvPriorityQueue *pq = av_priority_queue(t, "pq", "g");
  av_priority_queue_push(pq, 5, 1.5);
  av_priority_queue_push(pq, 3, 1.5);
  av_priority_queue_push(pq, 9, 0.5);
  CHECK(av_priority_queue_pop(pq) == 9 && av_priority_queue_pop(pq) == 3);
  AvNet *net = av_net(t, "net", ((int[]){2, 1}), 2, names, 2, NULL, 0);
  av_net_set_weights(net, 1, ((double[]){0.5, -0.25}), 1, 2, ((double[]){0.125}));

  AvJson *events[64];
  int count = parse_lines(contents(out), events, 64);
  fclose(out);
  const char *expected[] = {
      "{\"op\":\"grid.new\",\"id\":\"maze\",\"rows\":2,\"cols\":3,\"walls\":[[0,2]],\"values\":null,\"row_labels\":null,\"col_labels\":null}",
      "{\"op\":\"grid.inspect\",\"id\":\"maze\",\"r\":0,\"c\":0}",
      "{\"op\":\"grid.new\",\"id\":\"dp\",\"rows\":1,\"cols\":2,\"walls\":[],\"values\":null,\"row_labels\":[\"x\"],\"col_labels\":[\"a\",\"b\"]}",
      "{\"op\":\"grid.set\",\"id\":\"dp\",\"r\":0,\"c\":1,\"value\":1.5}",
      "{\"op\":\"grid.text\",\"id\":\"dp\",\"r\":0,\"c\":0,\"text\":\"∞\"}",
      "{\"op\":\"grid.add_row\",\"id\":\"dp\",\"label\":\"y\"}",
      "{\"op\":\"nodes.new\",\"id\":\"tree\",\"layout\":\"tree\"}",
      "{\"op\":\"nodes.add\",\"id\":\"tree\",\"node\":0,\"value\":5,\"label\":null}",
      "{\"op\":\"nodes.add\",\"id\":\"tree\",\"node\":1,\"value\":7,\"label\":\"seven\"}",
      "{\"op\":\"nodes.link\",\"id\":\"tree\",\"node\":0,\"field\":\"left\",\"to\":1}",
      "{\"op\":\"nodes.read\",\"id\":\"tree\",\"node\":1}",
      "{\"op\":\"nodes.pointer\",\"id\":\"tree\",\"name\":\"cur\",\"node\":null}",
      "{\"op\":\"nodes.add\",\"id\":\"tree\",\"node\":2,\"keys\":[10,20]}",
      "{\"op\":\"nodes.children\",\"id\":\"tree\",\"node\":2,\"children\":[0,1]}",
      "{\"op\":\"buckets.new\",\"id\":\"table\",\"count\":2}",
      "{\"op\":\"buckets.put\",\"id\":\"table\",\"bucket\":1,\"key\":42,\"value\":null,\"label\":null}",
      "{\"op\":\"buckets.put\",\"id\":\"table\",\"bucket\":1,\"key\":7,\"value\":70,\"label\":\"seven\"}",
      "{\"op\":\"buckets.read\",\"id\":\"table\",\"bucket\":1,\"i\":1}",
      "{\"op\":\"buckets.remove\",\"id\":\"table\",\"bucket\":1,\"i\":0}",
      "{\"op\":\"text.new\",\"id\":\"s\",\"text\":\"abc\"}",
      "{\"op\":\"text.splice\",\"id\":\"s\",\"i\":1,\"count\":1,\"text\":\"X\"}",
      "{\"op\":\"text.splice\",\"id\":\"s\",\"i\":0,\"count\":0,\"text\":\">>\"}",
      "{\"op\":\"text.splice\",\"id\":\"s\",\"i\":4,\"count\":1,\"text\":\"\"}",
      "{\"op\":\"text.append\",\"id\":\"s\",\"text\":\"!\"}",
      "{\"op\":\"text.splice\",\"id\":\"s\",\"i\":0,\"count\":5,\"text\":\"\"}",
      "{\"op\":\"pegs.new\",\"id\":\"towers\",\"pegs\":[\"A\",\"B\",\"C\"],\"discs\":2}",
      "{\"op\":\"pegs.move\",\"id\":\"towers\",\"from\":0,\"to\":2}",
      "{\"op\":\"seq.new\",\"id\":\"pq\",\"kind\":\"priority\",\"of\":\"g\"}",
      "{\"op\":\"seq.insert\",\"id\":\"pq\",\"i\":0,\"value\":5,\"priority\":1.5}",
      "{\"op\":\"seq.insert\",\"id\":\"pq\",\"i\":0,\"value\":3,\"priority\":1.5}",
      "{\"op\":\"seq.insert\",\"id\":\"pq\",\"i\":0,\"value\":9,\"priority\":0.5}",
      "{\"op\":\"seq.pop_front\",\"id\":\"pq\"}",
      "{\"op\":\"seq.pop_front\",\"id\":\"pq\"}",
      "{\"op\":\"net.new\",\"id\":\"net\",\"layers\":[2,1],\"inputs\":[\"A\",\"B\"],\"outputs\":null}",
      "{\"op\":\"net.weights\",\"id\":\"net\",\"layer\":1,\"weights\":[[0.5,-0.25]],\"biases\":[0.125]}",
  };
  int n = (int)(sizeof expected / sizeof expected[0]);
  CHECK(count == n);
  for (int k = 0; k < count && k < n; k++) {
    AvJson *fields = av_json_object();
    for (int f = 0; f < events[k]->count; f++) {
      if (strcmp(events[k]->keys[f], "line") != 0) av_json_put(fields, events[k]->keys[f], av_json(events[k]->items[f]));
    }
    if (!av_json_equal(fields, av_json_parse(expected[k]))) {
      ++failures;
      fprintf(stderr, "event %d differs: ", k);
      av_write_json(stderr, fields);
      fprintf(stderr, "\n      expected %s\n", expected[k]);
    }
  }
}

typedef struct {
  int key;
  int order;
} Keyed;

static int by_key(const void *a, const void *b) {
  const Keyed *x = a;
  const Keyed *y = b;
  return (x->key > y->key) - (x->key < y->key);
}

static void test_helpers(void) {
  // av_sort keeps equal items in their original order.
  Keyed items[40];
  AvPrng prng = av_prng(7);
  for (int k = 0; k < 40; k++) items[k] = (Keyed){av_prng_next_int(&prng, 5), k};
  av_sort(items, 40, sizeof items[0], by_key);
  for (int k = 1; k < 40; k++) {
    CHECK(items[k - 1].key < items[k].key || (items[k - 1].key == items[k].key && items[k - 1].order < items[k].order));
  }
  CHECK(av_floordiv(-7, 2) == -4 && av_floordiv(7, 2) == 3 && av_floordiv(7, -2) == -4 && av_floordiv(-8, 2) == -4);
  CHECK(av_mod(-7, 3) == 2 && av_mod(7, 3) == 1 && av_mod(7, -3) == -2 && av_mod(-6, 3) == 0);

  AvInts v = {0};
  for (int k = 0; k < 10; k++) av_push(&v, k);
  av_insert(&v, 0, -1);
  av_remove(&v, 5);
  CHECK(v.len == 10 && v.items[0] == -1 && v.items[5] == 5 && av_last(&v) == 9 && av_pop(&v) == 9 && v.len == 9);
  CHECK(av_ints_index(&v, 5) == 5 && !av_ints_contains(&v, 4));
  CHECK(strcmp(av_format("%s-%d", "a", 7), "a-7") == 0);
}

int main(void) {
  test_helpers();
  test_prng_vectors();
  test_fmath_vectors();
  test_json();
  test_events();
  test_extensions_match_shared_vectors();
  test_other_structures();
  av_release_all();
  if (failures == 0) printf("all tracer tests passed\n");
  return failures == 0 ? 0 : 1;
}
