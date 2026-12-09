// The C++ tracer library.
//
// A Tracer writes trace events (spec/trace-v1.md) to a stream. Algorithms never build
// events by hand: they use the traced structures created by Tracer::array, Tracer::graph,
// Tracer::queue and Tracer::stack, which behave like ordinary containers and record what
// is done to them. Tracer::none() records nothing.
#pragma once

#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "algoviz/json.hpp"

namespace algoviz {

using Where = std::source_location;
using Fields = std::initializer_list<std::pair<std::string_view, Json>>;

class TracedArray;
class TracedBuckets;
class TracedGraph;
class TracedNodes;
class TracedGrid;
class TracedQueue;
class TracedStack;
class TracedPriorityQueue;
class TracedList;

class Tracer {
 public:
  explicit Tracer(std::ostream* out) : out_(out) {}
  static Tracer none() { return Tracer(nullptr); }
  bool enabled() const { return out_ != nullptr; }

  // Show a caption.
  void note(std::string_view text, Where at = Where::current()) { emit("note", {{"text", text}}, at); }

  // Show a named variable. A null value removes it.
  void set(std::string_view name, Json value, Where at = Where::current()) {
    emit("var", {{"name", name}, {"value", std::move(value)}}, at);
  }

  // Push a frame on the displayed call stack.
  void enter(std::string_view name, Fields args = {}, Where at = Where::current()) {
    Json::Object object;
    for (const auto& [key, value] : args) object.emplace_back(std::string(key), value);
    emit("call", {{"name", name}, {"args", Json(std::move(object))}}, at);
  }

  // Pop the top frame of the displayed call stack.
  void exit(Where at = Where::current()) { emit("return", {}, at); }

  inline TracedArray array(std::string id, const Json& values, Where at = Where::current());
  inline TracedGraph graph(std::string id, const Json& spec, Where at = Where::current());
  // A grid from the standard input shape: a map ("cells") or a table ("values").
  inline TracedGrid grid(std::string id, const Json& spec, Where at = Where::current());
  // An empty table with one row and one column per label.
  inline TracedGrid table(std::string id, const std::vector<std::string>& row_labels,
                          const std::vector<std::string>& col_labels, Where at = Where::current());
  // A hash table of `count` empty buckets.
  inline TracedBuckets buckets(std::string id, int count, Where at = Where::current());
  // A pool of linked nodes drawn as a "list" or as a "tree".
  inline TracedNodes nodes(std::string id, std::string_view layout, Where at = Where::current());
  inline TracedQueue queue(std::string id, std::optional<std::string> of = std::nullopt, Where at = Where::current());
  inline TracedStack stack(std::string id, std::optional<std::string> of = std::nullopt, Where at = Where::current());
  inline TracedPriorityQueue priority_queue(std::string id, std::optional<std::string> of = std::nullopt,
                                            Where at = Where::current());
  inline TracedList list(std::string id, std::optional<std::string> of = std::nullopt, Where at = Where::current());

  void header(std::string_view topic, std::string_view input) {
    if (!out_) return;
    Json::Object h{{"trace", 1}, {"topic", topic}, {"input", input}, {"lang", "cpp"}};
    *out_ << Json(std::move(h)).dump() << '\n';
  }

  void emit(std::string_view op, Fields fields, const Where& at) {
    if (!out_) return;
    Json::Object event;
    event.emplace_back("op", op);
    for (const auto& [key, value] : fields) event.emplace_back(std::string(key), value);
    event.emplace_back("line", static_cast<int>(at.line()));
    *out_ << Json(std::move(event)).dump() << '\n';
  }

 private:
  std::ostream* out_;
};

// A fixed-length array of integers.
class TracedArray {
 public:
  TracedArray(Tracer& t, std::string id, std::vector<int> values, const Where& at)
      : t_(&t), id_(std::move(id)), a_(std::move(values)) {
    t_->emit("array.new", {{"id", id_}, {"values", Json(a_)}}, at);
  }

  int size() const { return static_cast<int>(a_.size()); }

  int get(int i, Where at = Where::current()) {
    t_->emit("array.get", {{"id", id_}, {"i", i}}, at);
    return a_[i];
  }

  void set(int i, int value, Where at = Where::current()) {
    a_[i] = value;
    t_->emit("array.set", {{"id", id_}, {"i", i}, {"value", value}}, at);
  }

  // Is a[i] < a[j]?
  bool less(int i, int j, Where at = Where::current()) {
    t_->emit("array.compare", {{"id", id_}, {"i", i}, {"j", j}}, at);
    return a_[i] < a_[j];
  }

  void swap(int i, int j, Where at = Where::current()) {
    std::swap(a_[i], a_[j]);
    t_->emit("array.swap", {{"id", id_}, {"i", i}, {"j", j}}, at);
  }

  void mark(int i, std::string_view state, Where at = Where::current()) {
    t_->emit("array.mark", {{"id", id_}, {"i", i}, {"state", state}}, at);
  }

  // Highlight the inclusive range lo..hi. lo > hi removes it.
  void range(std::string_view name, int lo, int hi, Where at = Where::current()) {
    t_->emit("array.range", {{"id", id_}, {"name", name}, {"lo", lo}, {"hi", hi}}, at);
  }

  // Show a named index pointer. -1 removes it.
  void pointer(std::string_view name, int i, Where at = Where::current()) {
    t_->emit("array.pointer", {{"id", id_}, {"name", name}, {"i", i}}, at);
  }

  // The current contents, untraced.
  const std::vector<int>& to_vector() const { return a_; }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<int> a_;
};

struct Edge {
  int u;
  int v;
  double weight;
};

// A graph with nodes numbered from 0, built from the standard graph input shape.
class TracedGraph {
 public:
  TracedGraph(Tracer& t, std::string id, const Json& spec, const Where& at) : t_(&t), id_(std::move(id)) {
    directed_ = spec.contains("directed") && spec["directed"].as_bool();
    Json::Array nodes;
    for (const Json& node : spec["nodes"].as_array()) {
      const Json& label = node["label"];
      labels_.push_back(label.as_string());
      nodes.push_back(Json(Json::Object{{"label", label}, {"x", node["x"]}, {"y", node["y"]}}));
    }
    adj_.resize(labels_.size());
    Json::Array edges;
    for (const Json& edge : spec["edges"].as_array()) {
      int u = static_cast<int>(edge[0].as_int());
      int v = static_cast<int>(edge[1].as_int());
      Json w = edge.size() > 2 ? edge[2] : Json(1);
      edges_.push_back({u, v, w.as_double()});
      adj_[u].push_back(v);
      weight_[{u, v}] = w.as_double();
      if (!directed_) {
        adj_[v].push_back(u);
        weight_[{v, u}] = w.as_double();
      }
      edges.push_back(Json(Json::Array{u, v, w}));
    }
    t_->emit("graph.new", {{"id", id_}, {"directed", directed_}, {"nodes", Json(std::move(nodes))},
                           {"edges", Json(std::move(edges))}}, at);
  }

  int size() const { return static_cast<int>(labels_.size()); }
  bool directed() const { return directed_; }
  const std::string& label(int node) const { return labels_[node]; }
  double weight(int u, int v) const { return weight_.at({u, v}); }

  // All edges in input order, untraced.
  const std::vector<Edge>& edges() const { return edges_; }

  // Iterating the result visits each neighbour of u in input order and records the
  // edge inspection as it goes.
  class Neighbors {
   public:
    struct End {};
    class Iterator {
     public:
      Iterator(const Neighbors* range, std::size_t index) : range_(range), index_(index) { inspect(); }
      int operator*() const { return range_->list()[index_]; }
      Iterator& operator++() {
        ++index_;
        inspect();
        return *this;
      }
      bool operator!=(End) const { return index_ < range_->list().size(); }

     private:
      void inspect() const {
        if (index_ < range_->list().size()) {
          const TracedGraph* g = range_->g_;
          g->t_->emit("graph.inspect", {{"id", g->id_}, {"u", range_->u_}, {"v", range_->list()[index_]}}, range_->at_);
        }
      }
      const Neighbors* range_;
      std::size_t index_;
    };

    Iterator begin() const { return Iterator(this, 0); }
    End end() const { return {}; }

   private:
    friend class TracedGraph;
    Neighbors(const TracedGraph* g, int u, const Where& at) : g_(g), u_(u), at_(at) {}
    const std::vector<int>& list() const { return g_->adj_[u_]; }
    const TracedGraph* g_;
    int u_;
    Where at_;
  };

  Neighbors neighbors(int u, Where at = Where::current()) const { return Neighbors(this, u, at); }

  // Record that edge u-v is being examined, for algorithms that walk the edge list.
  void inspect(int u, int v, Where at = Where::current()) {
    t_->emit("graph.inspect", {{"id", id_}, {"u", u}, {"v", v}}, at);
  }

  void mark_node(int node, std::string_view state, Where at = Where::current()) {
    t_->emit("graph.node", {{"id", id_}, {"node", node}, {"state", state}}, at);
  }

  void mark_edge(int u, int v, std::string_view state, Where at = Where::current()) {
    t_->emit("graph.edge", {{"id", id_}, {"u", u}, {"v", v}, {"state", state}}, at);
  }

  // Show a number beside a node.
  void set_value(int node, double value, Where at = Where::current()) {
    t_->emit("graph.value", {{"id", id_}, {"node", node}, {"value", value}}, at);
  }

  void clear_value(int node, Where at = Where::current()) {
    t_->emit("graph.value", {{"id", id_}, {"node", node}, {"value", nullptr}}, at);
  }

 private:
  Tracer* t_;
  std::string id_;
  bool directed_ = false;
  std::vector<std::string> labels_;
  std::vector<std::vector<int>> adj_;
  std::map<std::pair<int, int>, double> weight_;
  std::vector<Edge> edges_;
};

// A rectangle of integer cells, used as a map with walls or as a table.
class TracedGrid {
 public:
  TracedGrid(Tracer& t, std::string id, const Json& spec, const Where& at) : t_(&t), id_(std::move(id)) {
    const Json& cells = spec["cells"];
    const Json& values = spec["values"];
    if (!cells.is_null()) {
      rows_ = static_cast<int>(cells.size());
      cols_ = static_cast<int>(cells[0].as_string().size());
    } else if (!values.is_null()) {
      rows_ = static_cast<int>(values.size());
      cols_ = static_cast<int>(values[0].size());
    } else {
      rows_ = static_cast<int>(spec["row_labels"].size());
      cols_ = static_cast<int>(spec["col_labels"].size());
    }
    wall_.assign(static_cast<std::size_t>(rows_ * cols_), false);
    v_.assign(static_cast<std::size_t>(rows_ * cols_), 0);
    Json::Array walls;
    for (int r = 0; r < rows_; ++r) {
      for (int c = 0; c < cols_; ++c) {
        if (!cells.is_null() && cells[r].as_string()[static_cast<std::size_t>(c)] == '#') {
          wall_[index(r, c)] = true;
          walls.push_back(Json(Json::Array{r, c}));
        }
        if (!values.is_null() && !values[r][c].is_null()) v_[index(r, c)] = static_cast<int>(values[r][c].as_int());
      }
    }
    t_->emit("grid.new", {{"id", id_}, {"rows", rows_}, {"cols", cols_}, {"walls", Json(std::move(walls))},
                          {"values", values}, {"row_labels", spec["row_labels"]},
                          {"col_labels", spec["col_labels"]}}, at);
  }

  int rows() const { return rows_; }
  int cols() const { return cols_; }
  int size() const { return rows_ * cols_; }  // the number of cells

  // The single number that names cell (r, c), and back again.
  int cell(int r, int c) const { return r * cols_ + c; }
  int row(int cell) const { return cell / cols_; }
  int col(int cell) const { return cell % cols_; }

  bool is_wall(int r, int c) const { return wall_[index(r, c)]; }

  // Iterating the result visits the open cells above, right of, below and left of `cell`
  // and records each as it goes.
  class Neighbors {
   public:
    struct End {};
    class Iterator {
     public:
      Iterator(const Neighbors* range, std::size_t k) : range_(range), k_(k) { inspect(); }
      int operator*() const { return range_->cells_[k_]; }
      Iterator& operator++() {
        ++k_;
        inspect();
        return *this;
      }
      bool operator!=(End) const { return k_ < range_->cells_.size(); }

     private:
      void inspect() const {
        if (k_ < range_->cells_.size()) {
          const TracedGrid* g = range_->g_;
          int cell = range_->cells_[k_];
          g->t_->emit("grid.inspect", {{"id", g->id_}, {"r", g->row(cell)}, {"c", g->col(cell)}}, range_->at_);
        }
      }
      const Neighbors* range_;
      std::size_t k_;
    };

    Iterator begin() const { return Iterator(this, 0); }
    End end() const { return {}; }

   private:
    friend class TracedGrid;
    Neighbors(const TracedGrid* g, std::vector<int> cells, const Where& at)
        : g_(g), cells_(std::move(cells)), at_(at) {}
    const TracedGrid* g_;
    std::vector<int> cells_;
    Where at_;
  };

  Neighbors neighbors(int cell, Where at = Where::current()) const {
    static const int steps[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
    std::vector<int> open;
    for (const auto& step : steps) {
      int r = row(cell) + step[0];
      int c = col(cell) + step[1];
      if (r >= 0 && r < rows_ && c >= 0 && c < cols_ && !wall_[index(r, c)]) open.push_back(this->cell(r, c));
    }
    return Neighbors(this, std::move(open), at);
  }

  int get(int r, int c, Where at = Where::current()) {
    t_->emit("grid.get", {{"id", id_}, {"r", r}, {"c", c}}, at);
    return v_[index(r, c)];
  }

  // The cell's value, untraced.
  int value(int r, int c) const { return v_[index(r, c)]; }

  void set(int r, int c, int value, Where at = Where::current()) {
    v_[index(r, c)] = value;
    t_->emit("grid.set", {{"id", id_}, {"r", r}, {"c", c}, {"value", value}}, at);
  }

  void mark(int r, int c, std::string_view state, Where at = Where::current()) {
    t_->emit("grid.mark", {{"id", id_}, {"r", r}, {"c", c}, {"state", state}}, at);
  }

  void set_cell(int cell, int value, Where at = Where::current()) { set(row(cell), col(cell), value, at); }
  void mark_cell(int cell, std::string_view state, Where at = Where::current()) {
    mark(row(cell), col(cell), state, at);
  }

 private:
  std::size_t index(int r, int c) const { return static_cast<std::size_t>(r * cols_ + c); }

  Tracer* t_;
  std::string id_;
  int rows_ = 0;
  int cols_ = 0;
  std::vector<bool> wall_;
  std::vector<int> v_;
};

namespace detail {
inline Json optional_id(const std::optional<std::string>& of) { return of ? Json(*of) : Json(nullptr); }
}  // namespace detail

// A first-in, first-out queue of integers.
class TracedQueue {
 public:
  TracedQueue(Tracer& t, std::string id, const std::optional<std::string>& of, const Where& at)
      : t_(&t), id_(std::move(id)) {
    t_->emit("seq.new", {{"id", id_}, {"kind", "queue"}, {"of", detail::optional_id(of)}}, at);
  }

  int size() const { return static_cast<int>(items_.size() - head_); }
  bool empty() const { return size() == 0; }
  int front() const { return items_[head_]; }

  void push(int value, Where at = Where::current()) {
    items_.push_back(value);
    t_->emit("seq.push_back", {{"id", id_}, {"value", value}}, at);
  }

  int pop(Where at = Where::current()) {
    int value = items_[head_++];
    t_->emit("seq.pop_front", {{"id", id_}}, at);
    return value;
  }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<int> items_;
  std::size_t head_ = 0;
};

// A last-in, first-out stack of integers.
class TracedStack {
 public:
  TracedStack(Tracer& t, std::string id, const std::optional<std::string>& of, const Where& at)
      : t_(&t), id_(std::move(id)) {
    t_->emit("seq.new", {{"id", id_}, {"kind", "stack"}, {"of", detail::optional_id(of)}}, at);
  }

  int size() const { return static_cast<int>(items_.size()); }
  bool empty() const { return items_.empty(); }
  int top() const { return items_.back(); }

  void push(int value, Where at = Where::current()) {
    items_.push_back(value);
    t_->emit("seq.push_back", {{"id", id_}, {"value", value}}, at);
  }

  int pop(Where at = Where::current()) {
    int value = items_.back();
    items_.pop_back();
    t_->emit("seq.pop_back", {{"id", id_}}, at);
    return value;
  }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<int> items_;
};

// A growing list of integers, for showing output such as a visiting order.
class TracedList {
 public:
  TracedList(Tracer& t, std::string id, const std::optional<std::string>& of, const Where& at)
      : t_(&t), id_(std::move(id)) {
    t_->emit("seq.new", {{"id", id_}, {"kind", "list"}, {"of", detail::optional_id(of)}}, at);
  }

  int size() const { return static_cast<int>(items_.size()); }
  bool empty() const { return items_.empty(); }
  int get(int i) const { return items_[i]; }
  const std::vector<int>& to_vector() const { return items_; }

  void append(int value, Where at = Where::current()) {
    items_.push_back(value);
    t_->emit("seq.push_back", {{"id", id_}, {"value", value}}, at);
  }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<int> items_;
};

// A queue that always pops the value with the smallest priority.
// Ties go to the smaller value, then to the earlier push, in every language.
class TracedPriorityQueue {
 public:
  TracedPriorityQueue(Tracer& t, std::string id, const std::optional<std::string>& of, const Where& at)
      : t_(&t), id_(std::move(id)) {
    t_->emit("seq.new", {{"id", id_}, {"kind", "priority"}, {"of", detail::optional_id(of)}}, at);
  }

  int size() const { return static_cast<int>(items_.size()); }
  bool empty() const { return items_.empty(); }
  double min_priority() const { return items_.front().first; }

  void push(int value, double priority, Where at = Where::current()) {
    std::size_t i = 0;
    while (i < items_.size() && items_[i] <= std::pair{priority, value}) ++i;
    items_.insert(items_.begin() + static_cast<std::ptrdiff_t>(i), {priority, value});
    t_->emit("seq.insert", {{"id", id_}, {"i", i}, {"value", value}, {"priority", priority}}, at);
  }

  int pop(Where at = Where::current()) {
    int value = items_.front().second;
    items_.erase(items_.begin());
    t_->emit("seq.pop_front", {{"id", id_}}, at);
    return value;
  }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<std::pair<double, int>> items_;  // sorted by (priority, value), stable
};

// The storage of a hash table: numbered buckets, each a list of (key, value) entries.
class TracedBuckets {
 public:
  TracedBuckets(Tracer& t, std::string id, int count, const Where& at)
      : t_(&t), id_(std::move(id)), b_(static_cast<std::size_t>(count)) {
    t_->emit("buckets.new", {{"id", id_}, {"count", count}}, at);
  }

  // The number of buckets.
  int count() const { return static_cast<int>(b_.size()); }
  // The number of entries in a bucket.
  int size(int bucket) const { return static_cast<int>(at(bucket).size()); }

  // Record that the bucket is being examined.
  void probe(int bucket, Where at = Where::current()) { t_->emit("buckets.probe", {{"id", id_}, {"bucket", bucket}}, at); }

  // The key of entry i in the bucket, recorded as a read.
  int key(int bucket, int i, Where at = Where::current()) {
    t_->emit("buckets.read", {{"id", id_}, {"bucket", bucket}, {"i", i}}, at);
    return entry(bucket, i).key;
  }
  // The key of entry i in the bucket, untraced.
  int peek_key(int bucket, int i) const { return entry(bucket, i).key; }
  // The value of entry i in the bucket, untraced.
  int value(int bucket, int i) const { return entry(bucket, i).value; }

  // Add an entry at the end of the bucket.
  void put(int bucket, int key, Where at = Where::current()) { add(bucket, key, 0, Json(), Json(), at); }
  void put(int bucket, int key, int value, Where at = Where::current()) { add(bucket, key, value, Json(value), Json(), at); }
  // Add an entry that shows `label` in place of its key.
  void put(int bucket, int key, std::string_view label, Where at = Where::current()) {
    add(bucket, key, 0, Json(), Json(label), at);
  }
  void put(int bucket, int key, int value, std::string_view label, Where at = Where::current()) {
    add(bucket, key, value, Json(value), Json(label), at);
  }

  void set_value(int bucket, int i, int value, Where at = Where::current()) {
    b_.at(static_cast<std::size_t>(bucket)).at(static_cast<std::size_t>(i)).value = value;
    t_->emit("buckets.value", {{"id", id_}, {"bucket", bucket}, {"i", i}, {"value", value}}, at);
  }

  void remove(int bucket, int i, Where at = Where::current()) {
    auto& entries = b_.at(static_cast<std::size_t>(bucket));
    entries.erase(entries.begin() + i);
    t_->emit("buckets.remove", {{"id", id_}, {"bucket", bucket}, {"i", i}}, at);
  }

  void mark(int bucket, std::string_view state, Where at = Where::current()) {
    t_->emit("buckets.mark", {{"id", id_}, {"bucket", bucket}, {"state", state}}, at);
  }

  // Replace the table with `count` empty buckets. Save the entries first.
  void resize(int count, Where at = Where::current()) {
    b_.assign(static_cast<std::size_t>(count), {});
    t_->emit("buckets.resize", {{"id", id_}, {"count", count}}, at);
  }

 private:
  struct Entry {
    int key;
    int value;
  };

  const std::vector<Entry>& at(int bucket) const { return b_.at(static_cast<std::size_t>(bucket)); }
  const Entry& entry(int bucket, int i) const { return at(bucket).at(static_cast<std::size_t>(i)); }

  void add(int bucket, int key, int value, Json shown, Json label, const Where& where) {
    b_.at(static_cast<std::size_t>(bucket)).push_back({key, value});
    t_->emit("buckets.put",
             {{"id", id_}, {"bucket", bucket}, {"key", key}, {"value", std::move(shown)}, {"label", std::move(label)}},
             where);
  }

  Tracer* t_;
  std::string id_;
  std::vector<std::vector<Entry>> b_;
};

// One node of a linked structure. Create nodes with TracedNodes::create; the pool owns them.
class TracedNode {
 public:
  // The node's number, in order of creation.
  int id() const { return id_; }

  int value(Where at = Where::current()) {
    t_->emit("nodes.read", {{"id", *pool_}, {"node", id_}}, at);
    return value_;
  }
  void set_value(int value, Where at = Where::current()) {
    value_ = value;
    t_->emit("nodes.value", {{"id", *pool_}, {"node", id_}, {"value", value}}, at);
  }
  // The node's value, untraced.
  int peek() const { return value_; }

  // The node that link `field` points to, or nullptr.
  TracedNode* child(std::string_view field) const {
    for (const auto& [name, node] : links_) {
      if (name == field) return node;
    }
    return nullptr;
  }
  void set_child(std::string_view field, TracedNode* node, Where at = Where::current()) {
    bool found = false;
    for (auto& [name, target] : links_) {
      if (name == field) {
        target = node;
        found = true;
      }
    }
    if (!found) links_.emplace_back(std::string(field), node);
    t_->emit("nodes.link", {{"id", *pool_}, {"node", id_}, {"field", field}, {"to", node ? Json(node->id_) : Json()}}, at);
  }

  TracedNode* next() const { return child("next"); }
  TracedNode* prev() const { return child("prev"); }
  TracedNode* left() const { return child("left"); }
  TracedNode* right() const { return child("right"); }
  TracedNode* parent() const { return child("parent"); }
  void set_next(TracedNode* node, Where at = Where::current()) { set_child("next", node, at); }
  void set_prev(TracedNode* node, Where at = Where::current()) { set_child("prev", node, at); }
  void set_left(TracedNode* node, Where at = Where::current()) { set_child("left", node, at); }
  void set_right(TracedNode* node, Where at = Where::current()) { set_child("right", node, at); }
  void set_parent(TracedNode* node, Where at = Where::current()) { set_child("parent", node, at); }

  void mark(std::string_view state, Where at = Where::current()) {
    t_->emit("nodes.mark", {{"id", *pool_}, {"node", id_}, {"state", state}}, at);
  }

 private:
  friend class TracedNodes;
  TracedNode(Tracer* t, const std::string* pool, int id, int value) : t_(t), pool_(pool), id_(id), value_(value) {}

  Tracer* t_;
  const std::string* pool_;
  int id_;
  int value_;
  std::vector<std::pair<std::string, TracedNode*>> links_;
};

// A pool of separately allocated nodes joined by links: a linked list or a tree.
class TracedNodes {
 public:
  TracedNodes(Tracer& t, std::string id, std::string_view layout, const Where& at)
      : t_(&t), id_(std::make_unique<std::string>(std::move(id))) {
    t_->emit("nodes.new", {{"id", *id_}, {"layout", layout}}, at);
  }

  // Allocate a node. The pool keeps it alive, so algorithms hold plain pointers.
  TracedNode* create(int value, Where at = Where::current()) { return add(value, Json(), at); }
  // Allocate a node that shows `label` instead of its value.
  TracedNode* create(int value, std::string_view label, Where at = Where::current()) {
    return add(value, Json(label), at);
  }

  // Release a node that nothing links to any more.
  void free(TracedNode* node, Where at = Where::current()) {
    t_->emit("nodes.free", {{"id", *id_}, {"node", node->id_}}, at);
  }

  // Show a named reference to a node. nullptr shows it pointing at nothing.
  void pointer(std::string_view name, TracedNode* node, Where at = Where::current()) {
    t_->emit("nodes.pointer", {{"id", *id_}, {"name", name}, {"node", node ? Json(node->id_) : Json()}}, at);
  }

  // Stop showing a named reference.
  void drop(std::string_view name, Where at = Where::current()) {
    t_->emit("nodes.drop", {{"id", *id_}, {"name", name}}, at);
  }

 private:
  TracedNode* add(int value, Json label, const Where& at) {
    int node = static_cast<int>(nodes_.size());
    nodes_.emplace_back(new TracedNode(t_, id_.get(), node, value));
    t_->emit("nodes.add", {{"id", *id_}, {"node", node}, {"value", value}, {"label", std::move(label)}}, at);
    return nodes_.back().get();
  }

  Tracer* t_;
  std::unique_ptr<std::string> id_;  // on the heap so nodes can refer to it after a move
  std::vector<std::unique_ptr<TracedNode>> nodes_;
};

inline TracedArray Tracer::array(std::string id, const Json& values, Where at) {
  return TracedArray(*this, std::move(id), values.as_int_vector(), at);
}
inline TracedGraph Tracer::graph(std::string id, const Json& spec, Where at) {
  return TracedGraph(*this, std::move(id), spec, at);
}
inline TracedGrid Tracer::grid(std::string id, const Json& spec, Where at) {
  return TracedGrid(*this, std::move(id), spec, at);
}
inline TracedGrid Tracer::table(std::string id, const std::vector<std::string>& row_labels,
                                const std::vector<std::string>& col_labels, Where at) {
  Json spec(Json::Object{{"row_labels", Json(row_labels)}, {"col_labels", Json(col_labels)}});
  return TracedGrid(*this, std::move(id), spec, at);
}
inline TracedBuckets Tracer::buckets(std::string id, int count, Where at) {
  return TracedBuckets(*this, std::move(id), count, at);
}
inline TracedNodes Tracer::nodes(std::string id, std::string_view layout, Where at) {
  return TracedNodes(*this, std::move(id), layout, at);
}
inline TracedQueue Tracer::queue(std::string id, std::optional<std::string> of, Where at) {
  return TracedQueue(*this, std::move(id), of, at);
}
inline TracedStack Tracer::stack(std::string id, std::optional<std::string> of, Where at) {
  return TracedStack(*this, std::move(id), of, at);
}
inline TracedPriorityQueue Tracer::priority_queue(std::string id, std::optional<std::string> of, Where at) {
  return TracedPriorityQueue(*this, std::move(id), of, at);
}
inline TracedList Tracer::list(std::string id, std::optional<std::string> of, Where at) {
  return TracedList(*this, std::move(id), of, at);
}

}  // namespace algoviz
