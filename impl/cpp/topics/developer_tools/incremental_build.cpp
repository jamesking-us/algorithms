// Incremental build: after an edit, rebuild only what the edit can have changed. Each target's inputs
// are its own source and the outputs of the targets it depends on. Walk the targets in dependency order;
// if the hash of a target's inputs is the one recorded at the last build, its old output is still right (a
// cache hit), otherwise it is rebuilt. A rebuilt target whose output comes out the same as before changes
// nothing for the targets after it: the early cut-off. The compiler is a stand-in that hashes the source
// without its comments.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int KEY_WAS = 0;  // the columns of the table of hashes
constexpr int KEY_IS = 1;
constexpr int OUTPUT_WAS = 2;
constexpr int OUTPUT_IS = 3;

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (const char ch : text) {
    h ^= static_cast<unsigned char>(ch);
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
int fold16(std::uint32_t h) { return static_cast<int>((h >> 16) ^ (h % 65536)); }

// A 16-bit hash as four hexadecimal digits.
std::string hex4(int h) {
  const std::string digits = "0123456789abcdef";
  std::string out;
  for (int shift = 12; shift >= 0; shift -= 4) out += digits[static_cast<std::size_t>((h >> shift) % 16)];
  return out;
}

std::size_t at(int i) { return static_cast<std::size_t>(i); }

// The source as the compiler sees it: without a comment that starts at "#" or the spaces before it.
std::string without_comment(const std::string& source) {
  std::size_t end = source.find('#');
  if (end == std::string::npos) end = source.size();
  while (end > 0 && source[end - 1] == ' ') end--;
  return source.substr(0, end);
}

// The hash of everything a target is built from: its source, byte for byte, and its inputs' outputs.
int input_hash(const std::string& source, const std::vector<int>& inputs) {
  std::string text = source;
  for (const int output : inputs) text += "|" + hex4(output);
  return fold16(fnv1a(text));
}

// Stand-in for the compiler. The output, here just its hash, depends on the source without its
// comments and on the outputs of the inputs.
int compile_target(const std::string& source, const std::vector<int>& inputs) {
  std::string text = "out:" + without_comment(source);
  for (const int output : inputs) text += "|" + hex4(output);
  return fold16(fnv1a(text));
}

// A topological order of the targets: every target comes after the targets it depends on.
std::vector<int> build_order(int targets, const std::vector<std::vector<int>>& needs) {
  std::vector<int> waiting;  // how many of its inputs are not yet in the order
  std::vector<int> order;
  for (int v = 0; v < targets; v++) {
    waiting.push_back(static_cast<int>(needs[at(v)].size()));
    if (waiting[at(v)] == 0) order.push_back(v);
  }
  std::size_t done = 0;
  while (done < order.size()) {
    const int u = order[done];
    done++;
    for (int v = 0; v < targets; v++) {
      if (std::find(needs[at(v)].begin(), needs[at(v)].end(), u) != needs[at(v)].end()) {
        waiting[at(v)]--;
        if (waiting[at(v)] == 0) order.push_back(v);
      }
    }
  }
  return order;
}

struct Hashes {
  std::vector<int> keys;  // the input hash recorded for each target
  std::vector<int> outputs;  // and its output hash
};

// Build every target.
Hashes full_build(const std::vector<int>& order, const std::vector<std::vector<int>>& needs,
                  const std::vector<std::string>& sources) {
  Hashes built{std::vector<int>(sources.size(), 0), std::vector<int>(sources.size(), 0)};
  for (const int v : order) {
    std::vector<int> inputs;
    for (const int u : needs[at(v)]) inputs.push_back(built.outputs[at(u)]);
    built.keys[at(v)] = input_hash(sources[at(v)], inputs);
    built.outputs[at(v)] = compile_target(sources[at(v)], inputs);
  }
  return built;
}

struct Result {
  std::vector<bool> rebuilt;  // which targets were rebuilt
  std::vector<int> outputs;  // the output hash of each target
};

// Bring every target up to date after an edit to the source of target `edited`. With `by_timestamp`
// the rule is the older one: rebuild a target if its source or any of its inputs is newer than its output.
Result incremental_build(TracedGraph& g, TracedGrid& table, const std::vector<int>& order,
                         const std::vector<std::vector<int>>& needs, const std::vector<std::string>& sources,
                         const Hashes& old, int edited, bool by_timestamp) {
  Result result{std::vector<bool>(sources.size(), false), old.outputs};
  for (const int v : order) {
    g.mark_node(v, "active");
    std::vector<int> inputs;
    bool newer = v == edited;  // is something this target is built from newer than its output?
    for (const int u : needs[at(v)]) {
      g.inspect(u, v);
      inputs.push_back(result.outputs[at(u)]);
      if (result.rebuilt[at(u)]) newer = true;
    }
    const int key = input_hash(sources[at(v)], inputs);
    table.set_text(v, KEY_IS, hex4(key));
    const bool stale = by_timestamp ? newer : key != old.keys[at(v)];
    if (!stale) {
      table.set_text(v, OUTPUT_IS, hex4(result.outputs[at(v)]));
      g.mark_node(v, "done");  // a cache hit: the output of the last build is reused
      continue;
    }
    result.rebuilt[at(v)] = true;
    result.outputs[at(v)] = compile_target(sources[at(v)], inputs);
    table.set_text(v, OUTPUT_IS, hex4(result.outputs[at(v)]));
    if (result.outputs[at(v)] == old.outputs[at(v)]) {
      table.mark(v, OUTPUT_IS, "pivot");
      g.mark_node(v, "pivot");  // rebuilt, but nothing after it can tell
    } else {
      table.mark(v, OUTPUT_IS, "frontier");
      g.mark_node(v, "frontier");
    }
  }
  return result;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Being checked");
  t.legend("done", "Cache hit: not rebuilt");
  t.legend("frontier", "Rebuilt");
  t.legend("pivot", "Rebuilt, output unchanged");
  t.legend("target", "Edited");
  TracedGraph g = t.graph("targets", input["graph"]);
  const int n = g.size();
  std::vector<std::string> names;
  for (int v = 0; v < n; v++) names.push_back(g.label(v));
  std::vector<std::vector<int>> needs(at(n));  // the targets each target depends on
  for (const Edge& edge : g.edges()) needs[at(edge.v)].push_back(edge.u);
  std::vector<std::string> sources;
  for (const Json& source : input["sources"].as_array()) sources.push_back(source.as_string());
  const std::vector<int> costs = input["costs"].as_int_vector();
  const std::vector<int> order = build_order(n, needs);
  const Hashes old = full_build(order, needs, sources);
  TracedGrid table = t.table("hashes", names, {"inputs were", "inputs are", "output was", "output is"});
  for (int v = 0; v < n; v++) {
    table.set_text(v, KEY_WAS, hex4(old.keys[at(v)]));
    table.set_text(v, OUTPUT_WAS, hex4(old.outputs[at(v)]));
  }
  const Json& edit = input["edit"];
  const int edited = static_cast<int>(edit["target"].as_int());
  sources[at(edited)] = edit["source"].as_string();
  table.mark(edited, KEY_WAS, "target");
  t.note("The source of " + names[at(edited)] + " is edited to: " + sources[at(edited)]);
  const bool by_timestamp = input["rule"].as_string() == "timestamp";
  const Result result = incremental_build(g, table, order, needs, sources, old, edited, by_timestamp);
  int work = 0;
  int count = 0;
  int total = 0;
  for (int v = 0; v < n; v++) {
    total += costs[at(v)];
    if (result.rebuilt[at(v)]) {
      work += costs[at(v)];
      count++;
    }
  }
  const std::string of_n = std::to_string(count) + " of " + std::to_string(n);
  const std::string of_total = std::to_string(work) + " of " + std::to_string(total);
  t.set("targets rebuilt", of_n);
  t.set("seconds of work", of_total);
  if (by_timestamp && result.outputs == old.outputs) {
    t.note("By timestamps " + of_n + " targets were rebuilt, and every output came out as it was");
  } else if (count == n) {
    t.note("Every target is built from " + names[at(edited)] + ", directly or through others, so all " +
           std::to_string(n) + " are rebuilt: nothing is saved");
  } else if (count == 1 && result.outputs == old.outputs) {
    t.note(names[at(edited)] + " was rebuilt and its output did not change, so the build stops there: 1 of " +
           std::to_string(n) + " targets, " + of_total + " seconds");
  } else {
    t.note(of_n + " targets were rebuilt, " + of_total + " seconds; the rest were cache hits");
  }
}

ALGOVIZ_TOPIC("developer-tools/incremental-build", run)

}  // namespace
