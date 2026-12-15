// Traces and spans: a trace arrives as a flat list of span records, each naming its parent. Link the
// records into a tree, then walk it bottom-up: a span's time is its end minus its start, its self time is
// what is left once the stretches covered by its children are taken out, and its tokens add up over its
// subtree. The slowest path follows the longest child down from the root.
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int START = 0, END = 1, TIME = 2, SELF = 3, TOKENS = 4, ALL_TOKENS = 5;  // the columns of the table

struct Span {
  int id;
  int parent_id;  // 0 for a root
  std::string name;
  int start;
  int end;
  int tokens;
  int row;                    // its row of the table
  TracedNode* view;           // its node on screen
  std::vector<int> children;  // positions in the list of spans
  bool orphan = false;        // true if its parent is not in the trace
  int time = 0;
  int self_time = 0;
  int all_tokens = 0;
};

// Insertion sort by start time; spans that start together stay in input order.
void by_start(std::vector<int>& children, const std::vector<Span>& spans) {
  for (std::size_t i = 1; i < children.size(); i++) {
    const int span = children[i];
    std::size_t j = i;
    while (j > 0 && spans[static_cast<std::size_t>(children[j - 1])].start > spans[static_cast<std::size_t>(span)].start) {
      children[j] = children[j - 1];
      j--;
    }
    children[j] = span;
  }
}

// Make a span of each record and hang it under its parent. Return the roots, in input order: the
// spans with no parent, and the orphans whose parent is not in the trace.
std::vector<int> assemble(const Json& records, std::vector<Span>& spans, TracedNodes& nodes, TracedGrid& table,
                          Tracer& t) {
  std::map<int, int> by_id;
  int row = 0;
  for (const Json& record : records.as_array()) {
    Span span{static_cast<int>(record["id"].as_int()), static_cast<int>(record["parent"].as_int()),
              record["name"].as_string(), static_cast<int>(record["start"].as_int()),
              static_cast<int>(record["end"].as_int()), static_cast<int>(record["tokens"].as_int()), row, nullptr, {}, false, 0, 0, 0};
    span.view = nodes.create(span.id, span.name);
    table.set(row, START, span.start);
    table.set(row, END, span.end);
    table.set(row, TOKENS, span.tokens);
    by_id[span.id] = row;
    spans.push_back(span);
    row++;
  }
  std::vector<int> roots;
  for (std::size_t i = 0; i < spans.size(); i++) {
    Span& span = spans[i];
    const auto parent = by_id.find(span.parent_id);
    if (span.parent_id == 0) {
      roots.push_back(static_cast<int>(i));
    } else if (parent != by_id.end()) {
      spans[static_cast<std::size_t>(parent->second)].children.push_back(static_cast<int>(i));
    } else {
      span.orphan = true;
      span.view->mark("rejected");
      t.note("Span " + std::to_string(span.id) + " (" + span.name + ") names parent " + std::to_string(span.parent_id) +
             ", which is not in the trace: it is an orphan, kept as a root of its own");
      roots.push_back(static_cast<int>(i));
    }
  }
  for (Span& span : spans) {
    if (!span.children.empty()) {
      by_start(span.children, spans);
      std::vector<TracedNode*> views;
      for (int child : span.children) views.push_back(spans[static_cast<std::size_t>(child)].view);
      span.view->set_children(views);
    }
  }
  return roots;
}

// Post-order: finish the children, then fill in this span's time, self time and subtree tokens.
void measure(int at, std::vector<Span>& spans, TracedGrid& table) {
  Span& span = spans[static_cast<std::size_t>(at)];
  span.view->mark("active");
  span.all_tokens = span.tokens;
  int covered = 0;           // how much of this span its children cover; they may overlap each other
  int reached = span.start;  // the children cover everything up to here, as far as they have been counted
  for (int index : span.children) {
    measure(index, spans, table);
    const Span& child = spans[static_cast<std::size_t>(index)];
    span.all_tokens += child.all_tokens;
    const int begin = std::max(child.start, reached);
    const int finish = std::min(child.end, span.end);
    if (finish > begin) {
      covered += finish - begin;
      reached = finish;
    }
  }
  span.time = span.end - span.start;
  span.self_time = span.time - covered;
  table.set(span.row, TIME, span.time);
  table.set(span.row, SELF, span.self_time);
  table.set(span.row, ALL_TOKENS, span.all_tokens);
  span.view->note(std::to_string(span.time) + " ms");
  span.view->mark(span.orphan ? "rejected" : "visited");
}

// From the root, step into the longest child, until a span spends more time in itself than in any
// one child. Return the spans on the path.
std::vector<int> slowest_path(int root, std::vector<Span>& spans, TracedGrid& table) {
  std::vector<int> path;
  int at = root;
  while (true) {
    Span& span = spans[static_cast<std::size_t>(at)];
    path.push_back(at);
    span.view->mark("path");
    int longest = -1;
    for (int child : span.children) {
      if (longest < 0 || spans[static_cast<std::size_t>(child)].time > spans[static_cast<std::size_t>(longest)].time) {
        longest = child;
      }
    }
    if (longest < 0 || spans[static_cast<std::size_t>(longest)].time < span.self_time) {
      table.mark(span.row, SELF, "path");
      return path;
    }
    at = longest;
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Orphan");
  t.legend("path", "Slowest path");
  const Json& records = input["spans"];
  TracedNodes nodes = t.nodes("trace", "tree");
  std::vector<std::string> rows;
  for (const Json& record : records.as_array()) {
    rows.push_back(std::to_string(record["id"].as_int()) + " " + record["name"].as_string());
  }
  TracedGrid table = t.table("spans", rows, {"start", "end", "time", "self time", "tokens", "all tokens"});
  std::vector<Span> spans;
  const std::vector<int> roots = assemble(records, spans, nodes, table, t);
  if (roots.empty()) {
    t.note("No span is a root: the parent links run in a circle");
    return;
  }
  for (int root : roots) measure(root, spans, table);
  const Span& main = spans[static_cast<std::size_t>(roots.front())];
  const Span& last = spans[static_cast<std::size_t>(slowest_path(roots.front(), spans, table).back())];
  t.note("The run took " + std::to_string(main.time) + " ms and " + std::to_string(main.all_tokens) +
         " tokens. The slowest path ends at span " + std::to_string(last.id) + " (" + last.name + "), with " +
         std::to_string(last.self_time) + " ms of its own");
}

ALGOVIZ_TOPIC("agents/trace-tree", run)

}  // namespace
