// Prefix sums answer range-sum queries in O(1); difference arrays apply range updates in O(1).
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// prefix[i] becomes values[0] + ... + values[i-1]; prefix[0] is 0.
void build_prefix(TracedArray& values, TracedArray& prefix) {
  prefix.set(0, 0);
  for (int i = 0; i < values.size(); i++) {
    int value = values.get(i);
    int before = prefix.get(i);
    prefix.set(i + 1, before + value);
  }
}

// values[lo] + ... + values[hi], from two entries of the prefix array.
int range_sum(TracedArray& values, TracedArray& prefix, Tracer& t, int lo, int hi) {
  values.range("query", lo, hi);
  prefix.pointer("hi + 1", hi + 1);
  prefix.pointer("lo", lo);
  int upto_hi = prefix.get(hi + 1);
  int before_lo = prefix.get(lo);
  int total = upto_hi - before_lo;
  t.set("sum", total);
  return total;
}

struct Update {
  int lo;
  int hi;
  int delta;
};

// Add delta to values[lo .. hi] for each update, at O(1) per update.
void apply_updates(TracedArray& values, Tracer& t, const std::vector<Update>& updates) {
  int n = values.size();
  TracedArray diff = t.array("difference", std::vector<int>(static_cast<std::size_t>(n + 1), 0));
  // diff[i] = values[i] - values[i-1]: the values are the prefix sums of diff.
  int previous = 0;
  for (int i = 0; i < n; i++) {
    int value = values.get(i);
    diff.set(i, value - previous);
    previous = value;
  }
  for (const Update& update : updates) {
    t.set("delta", update.delta);
    values.range("update", update.lo, update.hi);
    int start = diff.get(update.lo);
    diff.set(update.lo, start + update.delta);  // from lo on, everything rises by delta
    int stop = diff.get(update.hi + 1);
    diff.set(update.hi + 1, stop - update.delta);  // and from hi + 1 on it falls back
  }
  values.range("update", 1, 0);
  // One pass of prefix sums turns the differences back into values.
  int running = 0;
  for (int i = 0; i < n; i++) {
    int step = diff.get(i);
    running += step;
    values.set(i, running);
  }
}

// prefix[r][c] becomes the sum of the table's top-left r rows by c columns.
void build_prefix_2d(TracedGrid& table, TracedGrid& prefix) {
  for (int r = 0; r <= table.rows(); r++) {
    prefix.set(r, 0, 0);
  }
  for (int c = 1; c <= table.cols(); c++) {
    prefix.set(0, c, 0);
  }
  for (int r = 1; r <= table.rows(); r++) {
    for (int c = 1; c <= table.cols(); c++) {
      int cell = table.get(r - 1, c - 1);
      int above = prefix.get(r - 1, c);
      int left = prefix.get(r, c - 1);
      int corner = prefix.get(r - 1, c - 1);  // counted twice, in above and in left
      prefix.set(r, c, cell + above + left - corner);
    }
  }
}

struct Rectangle {
  int r1;
  int c1;
  int r2;
  int c2;
};

// The sum of table[r1 .. r2][c1 .. c2], from four corners of the prefix table.
int rectangle_sum(TracedGrid& table, TracedGrid& prefix, Tracer& t, const Rectangle& q) {
  for (int r = q.r1; r <= q.r2; r++) {
    for (int c = q.c1; c <= q.c2; c++) {
      table.mark(r, c, "frontier");
    }
  }
  int whole = prefix.get(q.r2 + 1, q.c2 + 1);
  prefix.mark(q.r2 + 1, q.c2 + 1, "path");
  int above = prefix.get(q.r1, q.c2 + 1);
  prefix.mark(q.r1, q.c2 + 1, "rejected");
  int left = prefix.get(q.r2 + 1, q.c1);
  prefix.mark(q.r2 + 1, q.c1, "rejected");
  int corner = prefix.get(q.r1, q.c1);
  prefix.mark(q.r1, q.c1, "path");  // subtracted twice, so added back once
  int total = whole - above - left + corner;
  t.set("sum", total);
  return total;
}

void clear_rectangle(TracedGrid& table, TracedGrid& prefix, const Rectangle& q) {
  for (int r = q.r1; r <= q.r2; r++) {
    for (int c = q.c1; c <= q.c2; c++) {
      table.mark(r, c, "idle");
    }
  }
  prefix.mark(q.r2 + 1, q.c2 + 1, "idle");
  prefix.mark(q.r1, q.c2 + 1, "idle");
  prefix.mark(q.r2 + 1, q.c1, "idle");
  prefix.mark(q.r1, q.c1, "idle");
}

std::vector<std::string> numbered(int count) {
  std::vector<std::string> labels;
  for (int i = 0; i < count; i++) {
    labels.push_back(std::to_string(i));
  }
  return labels;
}

void run(const Json& input, Tracer& t) {
  if (input.contains("values")) {
    TracedArray values = t.array("values", input["values"]);
    const Json::Array& queries = input["queries"].as_array();
    if (!queries.empty()) {
      TracedArray prefix = t.array("prefix", std::vector<int>(static_cast<std::size_t>(values.size() + 1), 0));
      build_prefix(values, prefix);
      for (const Json& query : queries) {
        range_sum(values, prefix, t, static_cast<int>(query[0].as_int()), static_cast<int>(query[1].as_int()));
      }
      values.range("query", 1, 0);
    }
    std::vector<Update> updates;
    for (const Json& update : input["updates"].as_array()) {
      updates.push_back({static_cast<int>(update[0].as_int()), static_cast<int>(update[1].as_int()),
                         static_cast<int>(update[2].as_int())});
    }
    if (!updates.empty()) apply_updates(values, t, updates);
  }
  if (input.contains("table")) {
    TracedGrid table = t.grid("table", input["table"]);
    TracedGrid prefix_table = t.table("prefix", numbered(table.rows() + 1), numbered(table.cols() + 1));
    build_prefix_2d(table, prefix_table);
    std::vector<Rectangle> rectangles;
    for (const Json& q : input["rectangles"].as_array()) {
      rectangles.push_back({static_cast<int>(q[0].as_int()), static_cast<int>(q[1].as_int()),
                            static_cast<int>(q[2].as_int()), static_cast<int>(q[3].as_int())});
    }
    for (std::size_t i = 0; i < rectangles.size(); i++) {
      if (i > 0) clear_rectangle(table, prefix_table, rectangles[i - 1]);
      rectangle_sum(table, prefix_table, t, rectangles[i]);
    }
  }
}

ALGOVIZ_TOPIC("searching/prefix-sums", run)

}  // namespace
