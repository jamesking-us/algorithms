// Dancing links: Knuth's Algorithm X for exact cover, on a sparse table of doubly linked nodes.
//
// Each 1 in the table is a node linked to its neighbours left, right, up and down. Covering an item
// unlinks the options that contain it; uncovering puts the same nodes back in reverse order, which
// works because a removed node still remembers its neighbours.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Finds every set of options (rows) that together contain each item (column) exactly once.
//
// Node 0 is the root, nodes 1..m head the item columns, and the rest are the 1s of the table.
// The sizes table above the options shows how many options are still linked into each column.
class DancingLinks {
 public:
  DancingLinks(TracedGrid& options, TracedGrid& sizes, Tracer& t, std::vector<std::string> names)
      : options_(options), sizes_(sizes), t_(t), names_(std::move(names)) {
    const int items = options.cols();
    size_.assign(static_cast<std::size_t>(items + 1), 0);
    for (int c = 0; c <= items; c++) {
      // The root and the headers form one circular row; each header starts as an empty column.
      add_node(c, -1);
      left_[c] = c > 0 ? c - 1 : items;
      right_[c] = c < items ? c + 1 : 0;
    }
    for (int r = 0; r < options.rows(); r++) {
      int first = -1;  // the option's first node
      for (int item = 0; item < items; item++) {
        if (options.value(r, item) == 0) continue;
        const int c = item + 1;
        const int node = add_node(c, r);
        if (first < 0) {
          first = node;
        } else {
          // Append the node at the end of its option's circular row ...
          left_[node] = left_[first];
          right_[node] = first;
          right_[left_[first]] = node;
          left_[first] = node;
        }
        // ... and at the bottom of its column.
        up_[node] = up_[c];
        down_[node] = c;
        down_[up_[c]] = node;
        up_[c] = node;
        size_[c]++;
      }
    }
    for (int c = 1; c <= items; c++) {
      sizes.set(0, c - 1, size_[c]);
    }
  }

  const std::vector<std::vector<int>>& solutions() const { return solutions_; }

  // Algorithm X: cover the item with the fewest options left, then try each of those options in turn.
  void search() {
    t_.enter("search", {{"depth", static_cast<int>(chosen_.size())}});
    if (right_[0] == 0) {
      // Every item is covered: the chosen options are an exact cover.
      std::vector<int> cover = chosen_;
      std::sort(cover.begin(), cover.end());
      solutions_.push_back(cover);
      t_.set("solutions", solutions_.size());
      std::string names;
      for (std::size_t k = 0; k < cover.size(); k++) {
        names += (k > 0 ? ", " : "") + names_[static_cast<std::size_t>(cover[k])];
      }
      t_.set("cover", names);
      t_.exit();
      return;
    }
    // Choose the column with the fewest options left: the leftmost of them on a tie.
    int best = 0;
    int fewest = 0;
    for (int c = right_[0]; c != 0; c = right_[c]) {
      const int count = sizes_.get(0, c - 1);
      if (best == 0 || count < fewest) {
        best = c;
        fewest = count;
      }
    }
    if (fewest == 0) {
      // No option left contains this item, so nothing below here can cover it.
      sizes_.mark(0, best - 1, "active");
      sizes_.mark(0, best - 1, "idle");
      t_.exit();
      return;
    }
    cover(best);
    for (int r = down_[best]; r != best; r = down_[r]) {
      chosen_.push_back(row_[r]);
      mark_option(r, "path");
      for (int j = right_[r]; j != r; j = right_[j]) {
        cover(column_[j]);
      }
      search();
      for (int j = left_[r]; j != r; j = left_[j]) {
        uncover(column_[j]);
      }
      mark_option(r, "rejected");  // still out of play while column `best` is covered
      chosen_.pop_back();
    }
    uncover(best);
    t_.exit();
  }

 private:
  // A new node in this column and option, linked only to itself in all four directions.
  int add_node(int column, int row) {
    const int node = static_cast<int>(left_.size());
    left_.push_back(node);
    right_.push_back(node);
    up_.push_back(node);
    down_.push_back(node);
    column_.push_back(column);
    row_.push_back(row);
    return node;
  }

  // Take node j out of its column. It keeps its own up and down links.
  void unlink(int j) {
    down_[up_[j]] = down_[j];
    up_[down_[j]] = up_[j];
    const int c = column_[j];
    size_[c]--;
    options_.mark(row_[j], c - 1, "rejected");
    sizes_.set(0, c - 1, size_[c]);
  }

  // Put node j back where it was, using the links it kept.
  void relink(int j) {
    const int c = column_[j];
    size_[c]++;
    sizes_.set(0, c - 1, size_[c]);
    options_.mark(row_[j], c - 1, "idle");
    down_[up_[j]] = j;
    up_[down_[j]] = j;
  }

  // Remove column c from the header row, and every option that contains c from the other columns.
  void cover(int c) {
    sizes_.mark(0, c - 1, "rejected");
    right_[left_[c]] = right_[c];
    left_[right_[c]] = left_[c];
    for (int i = down_[c]; i != c; i = down_[i]) {
      options_.mark(row_[i], c - 1, "rejected");
      for (int j = right_[i]; j != i; j = right_[j]) {
        unlink(j);
      }
    }
  }

  // Undo cover(c), visiting the nodes in exactly the opposite order.
  void uncover(int c) {
    for (int i = up_[c]; i != c; i = up_[i]) {
      for (int j = left_[i]; j != i; j = left_[j]) {
        relink(j);
      }
      options_.mark(row_[i], c - 1, "idle");
    }
    right_[left_[c]] = c;
    left_[right_[c]] = c;
    sizes_.mark(0, c - 1, "idle");
  }

  // Mark every cell of the option that node r belongs to.
  void mark_option(int r, const char* state) {
    int j = r;
    do {
      options_.mark(row_[j], column_[j] - 1, state);
      j = right_[j];
    } while (j != r);
  }

  TracedGrid& options_;
  TracedGrid& sizes_;
  Tracer& t_;
  std::vector<std::string> names_;  // what each option is called
  std::vector<int> left_, right_, up_, down_;
  std::vector<int> column_;  // the header of the node's column
  std::vector<int> row_;     // the option the node belongs to (-1 for the root and headers)
  std::vector<int> size_;    // how many options are still linked into each column
  std::vector<int> chosen_;  // the options picked so far
  std::vector<std::vector<int>> solutions_;
};

// Return every exact cover of the options table, each as a sorted list of row numbers.
std::vector<std::vector<int>> exact_covers(Tracer& t, TracedGrid& options, TracedGrid& sizes,
                                           std::vector<std::string> names) {
  DancingLinks links(options, sizes, t, std::move(names));
  links.search();
  if (links.solutions().empty()) {
    t.note("Every branch ended at an item that no option left could cover: there is no exact cover");
  }
  return links.solutions();
}

void run(const Json& input, Tracer& t) {
  const Json& spec = input["options"];
  std::vector<std::string> items;
  for (const Json& label : spec["col_labels"].as_array()) items.push_back(label.as_string());
  std::vector<std::string> names;
  for (const Json& label : spec["row_labels"].as_array()) names.push_back(label.as_string());
  TracedGrid sizes = t.table("sizes", {"size"}, items);
  TracedGrid options = t.grid("options", spec);
  t.legend("path", "Chosen");
  t.legend("rejected", "Covered");
  t.legend("active", "No option left");
  exact_covers(t, options, sizes, names);
}

ALGOVIZ_TOPIC("recursion/dancing-links", run)

}  // namespace
