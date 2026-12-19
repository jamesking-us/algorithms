// Tests for the tracer library itself: the PRNG against the shared vectors, JSON, events.
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

static int failures = 0;

#define CHECK(condition)                                                          \
  do {                                                                            \
    if (!(condition)) {                                                           \
      ++failures;                                                                 \
      std::cerr << __FILE__ << ":" << __LINE__ << ": failed: " #condition "\n";   \
    }                                                                             \
  } while (false)

static void test_prng_vectors() {
  std::ifstream in(std::string(SPEC_DIR) + "/prng-vectors.json");
  std::stringstream text;
  text << in.rdbuf();
  Json spec = Json::parse(text.str());
  CHECK(spec["vectors"].size() > 0);
  for (const Json& vector : spec["vectors"].as_array()) {
    std::uint64_t seed = std::stoull(vector["seed"].as_string());
    Prng a(seed);
    for (const Json& expected : vector["next_u64"].as_array()) CHECK(a.next_u64() == std::stoull(expected.as_string()));
    Prng b(seed);
    for (const Json& expected : vector["next_int_100"].as_array()) CHECK(b.next_int(100) == expected.as_int());
    Prng c(seed);
    for (const Json& expected : vector["next_double"].as_array()) CHECK(c.next_double() == expected.as_double());
    Prng d(seed);
    std::vector<int> items{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    d.shuffle(items);
    CHECK(items == vector["shuffle_0_to_9"].as_int_vector());
    Prng g(seed);
    for (const Json& expected : vector["next_gaussian"].as_array()) CHECK(g.next_gaussian() == expected.as_double());
  }
}

static void test_fmath_vectors() {
  std::ifstream in(std::string(SPEC_DIR) + "/fmath-vectors.json");
  std::stringstream text;
  text << in.rdbuf();
  Json spec = Json::parse(text.str());
  const Json& functions = spec["functions"];
  auto check = [&](const char* name, double (*f)(double)) {
    CHECK(functions[name].size() > 0);
    for (const Json& entry : functions[name].as_array()) CHECK(f(entry[0].as_double()) == entry[1].as_double());
  };
  check("exp", fmath::exp);
  check("log", fmath::log);
  check("sin", fmath::sin);
  check("cos", fmath::cos);
  check("tanh", fmath::tanh);
  check("sigmoid", fmath::sigmoid);
}

static void test_json_round_trip() {
  const char* text = R"({"a":[1,-2,3.5,true,false,null],"s":"q\"\\\né","o":{"k":1e-7}})";
  Json value = Json::parse(text);
  CHECK(value["a"][0].as_int() == 1);
  CHECK(value["a"][2].as_double() == 3.5);
  CHECK(value["a"][5].is_null());
  CHECK(value["s"].as_string() == "q\"\\\n\xC3\xA9");
  CHECK(value["o"]["k"].as_double() == 1e-7);
  CHECK(value["missing"].is_null());
  Json again = Json::parse(value.dump());
  CHECK(again.dump() == value.dump());
}

static void test_events() {
  std::ostringstream out;
  Tracer t(&out);
  TracedArray a = t.array("a", Json::parse("[3,1,2]"));
  CHECK(a.less(1, 0));
  a.swap(0, 1);
  CHECK(a.to_vector() == (std::vector<int>{1, 3, 2}));
  std::istringstream lines(out.str());
  std::string line;
  int count = 0;
  while (std::getline(lines, line)) {
    Json event = Json::parse(line);
    CHECK(event["line"].as_int() > 0);
    ++count;
  }
  CHECK(count == 3);

  Tracer silent = Tracer::none();
  TracedArray b = silent.array("b", Json::parse("[2,1]"));
  b.swap(0, 1);
  CHECK(b.to_vector() == (std::vector<int>{1, 2}));
}

// The calls behind spec/tracer-vectors.json, as in impl/python/tests/test_tracer_extensions.py.
static void record_extensions(Tracer& t) {
  TracedGraph g = t.empty_graph("history", true, "layers");
  int a = g.add_node("A");
  int b = g.add_node("B", 0.5, 0.25);
  g.add_edge(a, b);
  int c = g.add_node("C");
  g.add_edge(b, c, 2.5);
  g.add_edge(a, c);
  g.remove_edge(a, b);
  CHECK(g.size() == 3);
  CHECK(g.edges().size() == 2 && g.edges()[0].u == 1 && g.edges()[0].weight == 2.5 && g.edges()[1].v == 2);
  std::vector<int> next;
  for (int v : g.neighbors(a)) next.push_back(v);
  CHECK(next == (std::vector<int>{2}));

  TracedGraph h = t.graph("h", Json::parse(R"({"directed":false,"nodes":[{"label":"X"},{"label":"Y"}],"edges":[[0,1]]})"),
                          "layers-down");
  h.remove_edge(1, 0);
  CHECK(h.edges().empty());

  TracedPlot chart = t.plot("chart", {"cost", "queue"}, "step", "size",
                            {.log_y = true, .y_min = 1, .y_max = 1000, .steps = {"queue"}});
  chart.add("queue", 1, 4);
  chart.reference("budget", 250.5);
  chart.clear_reference("budget");

  TracedPlane plane = t.plane("region", Json::parse(R"({"x_min":0,"x_max":1,"y_min":0,"y_max":1})"));
  plane.set_field(2, 2, [](double x, double y) { return x + y; }, false, 0, 4);
  plane.path("box", {{0.25, 0.25}, {0.75, 0.25}, {0.75, 0.75}}, false, "tree", true);

  TracedSymbolQueue q = t.symbol_queue("ready");
  q.push("P1");
  q.push("P2");
  CHECK(q.pop() == "P1");
  TracedSymbolList words = t.symbol_list("words");
  words.append("cat");
  TracedSymbolPriorityQueue jobs = t.symbol_priority_queue("jobs");
  jobs.push("b", 2);
  jobs.push("a", 2);
  jobs.push("c", 1);
  CHECK(jobs.pop() == "c");
  CHECK(jobs.pop() == "a");

  TracedArray counts = t.labelled_array("counts", {3, 0, 2}, {"a", "b", "c"});
  counts.swap(0, 2);
}

static void test_extensions_match_shared_vectors() {
  std::ostringstream out;
  Tracer t(&out);
  record_extensions(t);
  std::ifstream in(std::string(SPEC_DIR) + "/tracer-vectors.json");
  std::stringstream text;
  text << in.rdbuf();
  const Json vectors = Json::parse(text.str());
  const Json::Array& expected = vectors["events"].as_array();
  std::istringstream lines(out.str());
  std::string line;
  std::size_t k = 0;
  while (std::getline(lines, line)) {
    Json event = Json::parse(line);
    CHECK(event["line"].as_int() > 0);
    Json::Object fields;
    for (const auto& [key, value] : event.as_object()) {
      if (key != "line") fields.emplace_back(key, value);
    }
    // Whole numbers are written the same way whether they were integers or doubles.
    const bool same = k < expected.size() && Json(std::move(fields)).dump() == expected[k].dump();
    if (!same) std::cerr << "event " << k << " differs: " << line << "\n";
    CHECK(same);
    ++k;
  }
  CHECK(k == expected.size());
}

int main() {
  test_prng_vectors();
  test_fmath_vectors();
  test_json_round_trip();
  test_events();
  test_extensions_match_shared_vectors();
  if (failures == 0) std::cout << "all tracer tests passed\n";
  return failures == 0 ? 0 : 1;
}
