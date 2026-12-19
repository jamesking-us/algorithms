// The C++ tracer library.
//
// A Tracer writes trace events (spec/trace-v1.md) to a stream. Algorithms never build
// events by hand: they use the traced structures created by Tracer::array, Tracer::graph,
// Tracer::queue and Tracer::stack, which behave like ordinary containers and record what
// is done to them. Tracer::none() records nothing.
#pragma once

#include <algorithm>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <source_location>
#include <stdexcept>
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
class TracedNet;
class TracedNodes;
class TracedGrid;
class TracedPlane;
class TracedPlot;
class TracedPegs;
class TracedText;
class TracedQueue;
class TracedStack;
class TracedSymbolStack;
class TracedPriorityQueue;
class TracedList;
class TracedSymbolQueue;
class TracedSymbolList;
class TracedSymbolPriorityQueue;

// Options for a chart (Tracer::plot): a logarithmic vertical axis, a fixed vertical range in
// place of one fitted to the data, and series drawn as step functions. With designated
// initializers: t.plot("cost", {"total"}, "step", "cost", {.log_y = true, .steps = {"total"}}).
struct PlotOptions {
  bool log_y = false;
  std::optional<double> y_min = std::nullopt;
  std::optional<double> y_max = std::nullopt;
  std::vector<std::string> steps = {};
};

class Tracer {
 public:
  explicit Tracer(std::ostream* out) : out_(out) {}
  static Tracer none() { return Tracer(nullptr); }
  bool enabled() const { return out_ != nullptr; }

  // Stop recording until resume(). The algorithm runs on; its steps are just not shown.
  void pause() { paused_ = true; }
  void resume() { paused_ = false; }

  // Show a caption.
  void note(std::string_view text, Where at = Where::current()) { emit("note", {{"text", text}}, at); }

  // Call a mark state by another name in the legend and captions, e.g. "done" -> "Alive".
  void legend(std::string_view state, std::string_view name, Where at = Where::current()) {
    emit("legend", {{"state", state}, {"name", name}}, at);
  }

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

  // layout "heap" also draws the array as the binary tree a heap stores in it.
  inline TracedArray array(std::string id, const Json& values, std::string_view layout = "bars",
                           Where at = Where::current());
  inline TracedArray array(std::string id, std::vector<int> values, std::string_view layout = "bars",
                           Where at = Where::current());
  // An array whose elements carry short names, drawn under the bars in place of the index.
  inline TracedArray labelled_array(std::string id, std::vector<int> values, const std::vector<std::string>& labels,
                                    Where at = Where::current());
  inline TracedGraph graph(std::string id, const Json& spec, Where at = Where::current());
  // layout "layers" (left to right) or "layers-down" (top to bottom) draws a directed acyclic graph in layers.
  inline TracedGraph graph(std::string id, const Json& spec, std::string_view layout, Where at = Where::current());
  // A graph with no nodes yet, to be grown with add_node and add_edge.
  inline TracedGraph empty_graph(std::string id, bool directed, Where at = Where::current());
  inline TracedGraph empty_graph(std::string id, bool directed, std::string_view layout, Where at = Where::current());
  // A grid from the standard input shape: a map ("cells") or a table ("values").
  inline TracedGrid grid(std::string id, const Json& spec, Where at = Where::current());
  // An empty table with one row and one column per label.
  inline TracedGrid table(std::string id, const std::vector<std::string>& row_labels,
                          const std::vector<std::string>& col_labels, Where at = Where::current());
  // A hash table of `count` empty buckets.
  inline TracedBuckets buckets(std::string id, int count, Where at = Where::current());
  // Buckets headed by `labels` rather than 0, 1, 2, ...
  inline TracedBuckets buckets(std::string id, int count, const std::vector<std::string>& labels,
                               Where at = Where::current());
  // A pool of linked nodes drawn as a "list" or as a "tree".
  inline TracedNodes nodes(std::string id, std::string_view layout, Where at = Where::current());
  // Points in two dimensions. `spec` gives x_min, x_max, y_min and y_max.
  inline TracedPlane plane(std::string id, const Json& spec, Where at = Where::current());
  // A line chart with the named series.
  // Pegs with `discs` discs of sizes 1 to `discs` stacked on the first, largest at the bottom.
  inline TracedPegs pegs(std::string id, const std::vector<std::string>& names, int discs, Where at = Where::current());
  // A string, drawn as a row of character tiles.
  inline TracedText text(std::string id, std::string text, Where at = Where::current());
  inline TracedPlot plot(std::string id, const std::vector<std::string>& series,
                         std::optional<std::string> x_label = std::nullopt,
                         std::optional<std::string> y_label = std::nullopt, Where at = Where::current());
  inline TracedPlot plot(std::string id, const std::vector<std::string>& series, std::optional<std::string> x_label,
                         std::optional<std::string> y_label, const PlotOptions& options, Where at = Where::current());
  // A picture of a layered neural network. `layers` gives the number of neurons in each layer.
  inline TracedNet net(std::string id, const std::vector<int>& layers, const std::vector<std::string>& inputs = {},
                       const std::vector<std::string>& outputs = {}, Where at = Where::current());
  inline TracedQueue queue(std::string id, std::optional<std::string> of = std::nullopt, Where at = Where::current());
  inline TracedStack stack(std::string id, std::optional<std::string> of = std::nullopt, Where at = Where::current());
  // A stack of short strings, such as operators or brackets.
  inline TracedSymbolStack symbol_stack(std::string id, Where at = Where::current());
  inline TracedPriorityQueue priority_queue(std::string id, std::optional<std::string> of = std::nullopt,
                                            Where at = Where::current());
  inline TracedList list(std::string id, std::optional<std::string> of = std::nullopt, Where at = Where::current());
  // Sequences of short strings, such as process names or words.
  inline TracedSymbolQueue symbol_queue(std::string id, Where at = Where::current());
  inline TracedSymbolList symbol_list(std::string id, Where at = Where::current());
  // Ties go to the string that comes first by character code.
  inline TracedSymbolPriorityQueue symbol_priority_queue(std::string id, Where at = Where::current());

  void header(std::string_view topic, std::string_view input) {
    if (!out_) return;
    Json::Object h{{"trace", 1}, {"topic", topic}, {"input", input}, {"lang", "cpp"}};
    *out_ << Json(std::move(h)).dump() << '\n';
  }

  void emit(std::string_view op, Fields fields, const Where& at) {
    if (!out_ || paused_) return;
    Json::Object event;
    event.emplace_back("op", op);
    for (const auto& [key, value] : fields) event.emplace_back(std::string(key), value);
    event.emplace_back("line", static_cast<int>(at.line()));
    *out_ << Json(std::move(event)).dump() << '\n';
  }

  // As emit, for events whose optional fields are decided at run time.
  void emit_fields(std::string_view op, Json::Object fields, const Where& at) {
    if (!out_ || paused_) return;
    Json::Object event;
    event.emplace_back("op", op);
    for (auto& field : fields) event.push_back(std::move(field));
    event.emplace_back("line", static_cast<int>(at.line()));
    *out_ << Json(std::move(event)).dump() << '\n';
  }

 private:
  std::ostream* out_;
  bool paused_ = false;
};

// A fixed-length array of integers.
class TracedArray {
 public:
  TracedArray(Tracer& t, std::string id, std::vector<int> values, std::string_view layout, const Where& at)
      : t_(&t), id_(std::move(id)), a_(std::move(values)) {
    if (layout == "bars") {
      t_->emit("array.new", {{"id", id_}, {"values", Json(a_)}}, at);
    } else {
      t_->emit("array.new", {{"id", id_}, {"values", Json(a_)}, {"layout", std::string(layout)}}, at);
    }
  }

  // An array whose elements carry labels (see Tracer::labelled_array).
  TracedArray(Tracer& t, std::string id, std::vector<int> values, const std::vector<std::string>& labels, const Where& at)
      : t_(&t), id_(std::move(id)), a_(std::move(values)) {
    if (labels.size() != a_.size()) throw std::invalid_argument("an array needs exactly one label per element");
    t_->emit("array.new", {{"id", id_}, {"values", Json(a_)}, {"labels", Json(labels)}}, at);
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

  // Say how much of the array is in use: slots from `size` on are empty, and slots from
  // `capacity` on do not exist.
  void extent(int size, int capacity, Where at = Where::current()) {
    t_->emit("array.extent", {{"id", id_}, {"size", size}, {"capacity", capacity}}, at);
  }

  // Element i, untraced.
  int peek(int i) const { return a_[static_cast<std::size_t>(i)]; }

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
  TracedGraph(Tracer& t, std::string id, const Json& spec, const std::optional<std::string>& layout, const Where& at)
      : t_(&t), id_(std::move(id)) {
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
    Json::Object fields{{"id", id_}, {"directed", directed_}, {"nodes", Json(std::move(nodes))}, {"edges", Json(std::move(edges))}};
    if (layout) fields.emplace_back("layout", *layout);
    t_->emit_fields("graph.new", std::move(fields), at);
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

  // Change the weight of edge u-v (both ways if undirected), as weight() and edges() see it.
  void set_weight(int u, int v, double weight, Where at = Where::current()) {
    weight_[{u, v}] = weight;
    if (!directed_) weight_[{v, u}] = weight;
    for (Edge& e : edges_) {
      if ((e.u == u && e.v == v) || (!directed_ && e.u == v && e.v == u)) {
        e.weight = weight;
        break;
      }
    }
    t_->emit("graph.weight", {{"id", id_}, {"u", u}, {"v", v}, {"weight", weight}}, at);
  }

  // Show text such as "3/5" on edge u-v in place of its weight.
  void label_edge(int u, int v, std::string_view text, Where at = Where::current()) {
    t_->emit("graph.label", {{"id", id_}, {"u", u}, {"v", v}, {"text", text}}, at);
  }

  void clear_edge_label(int u, int v, Where at = Where::current()) {
    t_->emit("graph.label", {{"id", id_}, {"u", u}, {"v", v}, {"text", nullptr}}, at);
  }

  // Add a node and return its number.
  int add_node(std::string_view label, Where at = Where::current()) { return grow(label, Json(), Json(), at); }
  // Add a node with layout hints x and y in 0..1.
  int add_node(std::string_view label, double x, double y, Where at = Where::current()) {
    return grow(label, Json(x), Json(y), at);
  }

  // Add edge u-v. It comes after every existing edge in edges() and in the neighbour lists.
  void add_edge(int u, int v, double weight = 1, Where at = Where::current()) {
    edges_.push_back({u, v, weight});
    adj_[static_cast<std::size_t>(u)].push_back(v);
    weight_[{u, v}] = weight;
    if (!directed_) {
      adj_[static_cast<std::size_t>(v)].push_back(u);
      weight_[{v, u}] = weight;
    }
    t_->emit("graph.add_edge", {{"id", id_}, {"u", u}, {"v", v}, {"weight", weight}}, at);
  }

  // Remove edge u-v (the first one, if there are several).
  void remove_edge(int u, int v, Where at = Where::current()) {
    auto same = [&](const Edge& e) { return (e.u == u && e.v == v) || (!directed_ && e.u == v && e.v == u); };
    auto found = std::find_if(edges_.begin(), edges_.end(), same);
    if (found == edges_.end()) throw std::invalid_argument("there is no such edge");
    const int a = found->u;
    const int b = found->v;
    edges_.erase(found);
    unlink(a, b);
    if (!directed_) unlink(b, a);
    if (std::none_of(edges_.begin(), edges_.end(), same)) {
      weight_.erase({u, v});
      if (!directed_) weight_.erase({v, u});
    }
    t_->emit("graph.remove_edge", {{"id", id_}, {"u", u}, {"v", v}}, at);
  }

 private:
  Tracer* t_;
  std::string id_;
  bool directed_ = false;
  std::vector<std::string> labels_;
  std::vector<std::vector<int>> adj_;
  std::map<std::pair<int, int>, double> weight_;
  std::vector<Edge> edges_;

  int grow(std::string_view label, Json x, Json y, const Where& at) {
    labels_.emplace_back(label);
    adj_.emplace_back();
    const int node = static_cast<int>(labels_.size()) - 1;
    t_->emit("graph.add_node", {{"id", id_}, {"node", node}, {"label", label}, {"x", std::move(x)}, {"y", std::move(y)}}, at);
    return node;
  }

  void unlink(int from, int to) {
    std::vector<int>& list = adj_[static_cast<std::size_t>(from)];
    list.erase(std::find(list.begin(), list.end(), to));
  }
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
    labelled_rows_ = !spec["row_labels"].is_null();
    wall_.assign(static_cast<std::size_t>(rows_ * cols_), false);
    v_.assign(static_cast<std::size_t>(rows_ * cols_), 0);
    real_.assign(static_cast<std::size_t>(rows_ * cols_), 0.0);
    Json::Array walls;
    for (int r = 0; r < rows_; ++r) {
      for (int c = 0; c < cols_; ++c) {
        if (!cells.is_null() && cells[r].as_string()[static_cast<std::size_t>(c)] == '#') {
          wall_[index(r, c)] = true;
          walls.push_back(Json(Json::Array{r, c}));
        }
        if (!values.is_null() && !values[r][c].is_null()) {
          v_[index(r, c)] = static_cast<int>(values[r][c].as_int());
          real_[index(r, c)] = values[r][c].as_double();
        }
      }
    }
    t_->emit("grid.new", {{"id", id_}, {"rows", rows_}, {"cols", cols_}, {"walls", Json(std::move(walls))},
                          {"values", values}, {"row_labels", spec["row_labels"]},
                          {"col_labels", spec["col_labels"]}}, at);
  }

  int rows() const { return rows_; }
  int cols() const { return cols_; }

  // Add an empty row at the bottom of a table without row labels and return its index.
  // A table can start with no rows.
  int add_row(Where at = Where::current()) { return grow(Json(), false, at); }

  // Add an empty row with this label at the bottom of a table made with row labels.
  int add_row(std::string_view label, Where at = Where::current()) { return grow(Json(label), true, at); }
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
    real_[index(r, c)] = value;
    t_->emit("grid.set", {{"id", id_}, {"r", r}, {"c", c}, {"value", value}}, at);
  }

  // Show the cell empty again. Its value reads as 0.
  void clear(int r, int c, Where at = Where::current()) {
    v_[index(r, c)] = 0;
    real_[index(r, c)] = 0;
    t_->emit("grid.set", {{"id", id_}, {"r", r}, {"c", c}, {"value", nullptr}}, at);
  }

  // Read a cell that holds a real number.
  double get_real(int r, int c, Where at = Where::current()) {
    t_->emit("grid.get", {{"id", id_}, {"r", r}, {"c", c}}, at);
    return real_[index(r, c)];
  }

  // The cell's real value, untraced.
  double real_value(int r, int c) const { return real_[index(r, c)]; }

  // Show a short text in a cell, such as "inf", "T" or an arrow. Its value reads as 0.
  void set_text(int r, int c, std::string_view text, Where at = Where::current()) {
    v_[index(r, c)] = 0;
    real_[index(r, c)] = 0;
    t_->emit("grid.text", {{"id", id_}, {"r", r}, {"c", c}, {"text", text}}, at);
  }

  // Write a real number into a cell.
  void set_real(int r, int c, double value, Where at = Where::current()) {
    real_[index(r, c)] = value;
    v_[index(r, c)] = static_cast<int>(value);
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

  int grow(Json label, bool labelled, const Where& at) {
    if (labelled != labelled_rows_) {
      throw std::invalid_argument("a new row needs a label exactly when the table has row labels");
    }
    wall_.resize(wall_.size() + static_cast<std::size_t>(cols_), false);
    v_.resize(v_.size() + static_cast<std::size_t>(cols_), 0);
    real_.resize(real_.size() + static_cast<std::size_t>(cols_), 0.0);
    ++rows_;
    t_->emit("grid.add_row", {{"id", id_}, {"label", std::move(label)}}, at);
    return rows_ - 1;
  }

  Tracer* t_;
  std::string id_;
  int rows_ = 0;
  int cols_ = 0;
  bool labelled_rows_ = false;
  std::vector<bool> wall_;
  std::vector<int> v_;
  std::vector<double> real_;
};

namespace detail {
inline Json optional_id(const std::optional<std::string>& of) { return of ? Json(*of) : Json(nullptr); }
}  // namespace detail

// Points in two dimensions, optionally over a scalar field such as a fitness landscape.
class TracedPlane {
 public:
  TracedPlane(Tracer& t, std::string id, const Json& spec, const Where& at)
      : t_(&t),
        id_(std::move(id)),
        x_min_(spec["x_min"].as_double()),
        x_max_(spec["x_max"].as_double()),
        y_min_(spec["y_min"].as_double()),
        y_max_(spec["y_max"].as_double()) {
    t_->emit("plane.new",
             {{"id", id_}, {"x_min", x_min_}, {"x_max", x_max_}, {"y_min", y_min_}, {"y_max", y_max_},
              {"x_label", spec["x_label"]}, {"y_label", spec["y_label"]}},
             at);
  }

  double x_min() const { return x_min_; }
  double x_max() const { return x_max_; }
  double y_min() const { return y_min_; }
  double y_max() const { return y_max_; }

  // Show the function f(x, y) over the plane, sampled on a cols-by-rows lattice.
  template <class F>
  void set_field(int cols, int rows, F&& f, bool relief = false, Where at = Where::current()) {
    Json::Array values;
    values.reserve(static_cast<std::size_t>(cols) * static_cast<std::size_t>(rows));
    for (int r = 0; r < rows; r++) {
      const double y = y_min_ + (y_max_ - y_min_) * r / (rows - 1);
      for (int c = 0; c < cols; c++) {
        const double x = x_min_ + (x_max_ - x_min_) * c / (cols - 1);
        const double value = f(x, y);
        values.emplace_back(value);
      }
    }
    t_->emit("plane.field",
             {{"id", id_}, {"cols", cols}, {"rows", rows}, {"values", Json(std::move(values))}, {"relief", relief}}, at);
  }

  // As set_field, with colours (and heights) on the fixed scale lo..hi, so they mean the same in
  // every field drawn, instead of being fitted to each field's own smallest and largest values.
  template <class F>
  void set_field(int cols, int rows, F&& f, bool relief, double lo, double hi, Where at = Where::current()) {
    Json::Array values;
    values.reserve(static_cast<std::size_t>(cols) * static_cast<std::size_t>(rows));
    for (int r = 0; r < rows; r++) {
      const double y = y_min_ + (y_max_ - y_min_) * r / (rows - 1);
      for (int c = 0; c < cols; c++) {
        const double x = x_min_ + (x_max_ - x_min_) * c / (cols - 1);
        const double value = f(x, y);
        values.emplace_back(value);
      }
    }
    t_->emit("plane.field",
             {{"id", id_}, {"cols", cols}, {"rows", rows}, {"values", Json(std::move(values))}, {"relief", relief},
              {"lo", lo}, {"hi", hi}},
             at);
  }

  // Add a point and return its number.
  int add(double x, double y, Where at = Where::current()) { return add(x, y, std::nullopt, "dot", at); }
  // Add a point with a label (or std::nullopt) and a shape: "dot" or "diamond".
  int add(double x, double y, const std::optional<std::string>& label, std::string_view shape = "dot",
          Where at = Where::current()) {
    x_.push_back(x);
    y_.push_back(y);
    const int point = static_cast<int>(x_.size()) - 1;
    t_->emit("plane.add",
             {{"id", id_}, {"point", point}, {"x", x}, {"y", y}, {"label", detail::optional_id(label)}, {"shape", shape}},
             at);
    return point;
  }

  double x(int point) const { return x_.at(static_cast<std::size_t>(point)); }
  double y(int point) const { return y_.at(static_cast<std::size_t>(point)); }

  void move(int point, double x, double y, Where at = Where::current()) {
    x_.at(static_cast<std::size_t>(point)) = x;
    y_.at(static_cast<std::size_t>(point)) = y;
    t_->emit("plane.move", {{"id", id_}, {"point", point}, {"x", x}, {"y", y}}, at);
  }

  void remove(int point, Where at = Where::current()) { remove_all({point}, at); }
  // Remove several points in one step.
  void remove_all(const std::vector<int>& points, Where at = Where::current()) {
    t_->emit("plane.remove", {{"id", id_}, {"points", Json(points)}}, at);
  }

  void mark(int point, std::string_view state, Where at = Where::current()) { mark_all({point}, state, at); }
  // Give several points the same state in one step.
  void mark_all(const std::vector<int>& points, std::string_view state, Where at = Where::current()) {
    t_->emit("plane.mark", {{"id", id_}, {"points", Json(points)}, {"state", state}}, at);
  }

  // Put the point in a numbered group, or in none with std::nullopt.
  void group(int point, std::optional<int> group, Where at = Where::current()) {
    t_->emit("plane.group", {{"id", id_}, {"point", point}, {"group", group ? Json(*group) : Json()}}, at);
  }

  // Record that the function being optimised was evaluated at the point.
  void probe(int point, Where at = Where::current()) { t_->emit("plane.probe", {{"id", id_}, {"point", point}}, at); }

  // Record that two points are being compared, measured or combined.
  void pair(int a, int b, Where at = Where::current()) { t_->emit("plane.pair", {{"id", id_}, {"a", a}, {"b", b}}, at); }

  // Draw a named line through the positions, replacing any earlier one of that name.
  void path(std::string_view name, const std::vector<std::pair<double, double>>& points, bool closed = false,
            const std::optional<std::string>& state = std::nullopt, Where at = Where::current()) {
    Json::Array positions;
    for (const auto& [x, y] : points) positions.emplace_back(Json::Array{Json(x), Json(y)});
    t_->emit("plane.path",
             {{"id", id_}, {"name", name}, {"points", Json(std::move(positions))}, {"closed", closed},
              {"state", detail::optional_id(state)}},
             at);
  }

  // As path; with fill true the region the path encloses is shaded in its colour, and the path is closed.
  void path(std::string_view name, const std::vector<std::pair<double, double>>& points, bool closed,
            const std::optional<std::string>& state, bool fill, Where at = Where::current()) {
    if (!fill) {
      path(name, points, closed, state, at);
      return;
    }
    Json::Array positions;
    for (const auto& [x, y] : points) positions.emplace_back(Json::Array{Json(x), Json(y)});
    t_->emit("plane.path",
             {{"id", id_}, {"name", name}, {"points", Json(std::move(positions))}, {"closed", true},
              {"state", detail::optional_id(state)}, {"fill", true}},
             at);
  }

  // Add one more position to the end of a named line.
  void extend(std::string_view name, double x, double y, Where at = Where::current()) {
    t_->emit("plane.extend", {{"id", id_}, {"name", name}, {"x", x}, {"y", y}}, at);
  }

 private:
  Tracer* t_;
  std::string id_;
  double x_min_, x_max_, y_min_, y_max_;
  std::vector<double> x_, y_;
};

// Pegs holding discs of different sizes, as in the Tower of Hanoi.
class TracedPegs {
 public:
  TracedPegs(Tracer& t, std::string id, const std::vector<std::string>& names, int discs, const Where& at)
      : t_(&t), id_(std::move(id)), p_(names.size()) {
    for (int disc = discs; disc >= 1; disc--) p_[0].push_back(disc);
    t_->emit("pegs.new", {{"id", id_}, {"pegs", Json(names)}, {"discs", discs}}, at);
  }

  // The number of pegs.
  int count() const { return static_cast<int>(p_.size()); }

  // The number of discs on a peg.
  int height(int peg) const { return static_cast<int>(p_[static_cast<std::size_t>(peg)].size()); }

  // The size of the top disc on a peg, or 0 if the peg is empty.
  int top(int peg) const {
    const std::vector<int>& discs = p_[static_cast<std::size_t>(peg)];
    return discs.empty() ? 0 : discs.back();
  }

  // Move the top disc of one peg to the top of another. A disc may not go on a smaller one.
  void move(int source, int target, Where at = Where::current()) {
    std::vector<int>& from = p_[static_cast<std::size_t>(source)];
    std::vector<int>& to = p_[static_cast<std::size_t>(target)];
    if (from.empty()) throw std::invalid_argument("there is no disc to move");
    int disc = from.back();
    if (!to.empty() && to.back() < disc) throw std::invalid_argument("a disc may not go on a smaller one");
    from.pop_back();
    to.push_back(disc);
    t_->emit("pegs.move", {{"id", id_}, {"from", source}, {"to", target}}, at);
  }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<std::vector<int>> p_;
};

// A string of printable ASCII characters, drawn as a row of tiles.
class TracedText {
 public:
  TracedText(Tracer& t, std::string id, std::string text, const Where& at)
      : t_(&t), id_(std::move(id)), s_(std::move(text)) {
    t_->emit("text.new", {{"id", id_}, {"text", s_}}, at);
  }

  int size() const { return static_cast<int>(s_.size()); }

  // Character i, recorded as a read.
  char get(int i, Where at = Where::current()) {
    t_->emit("text.get", {{"id", id_}, {"i", i}}, at);
    return s_[static_cast<std::size_t>(i)];
  }

  // Character i, untraced.
  char peek(int i) const { return s_[static_cast<std::size_t>(i)]; }

  // The whole string, untraced.
  const std::string& str() const { return s_; }

  // Is character i the same as character j of other? other may be this text.
  bool equal(int i, const TracedText& other, int j, Where at = Where::current()) {
    t_->emit("text.compare", {{"id", id_}, {"i", i}, {"other", other.id_}, {"j", j}}, at);
    return s_[static_cast<std::size_t>(i)] == other.s_[static_cast<std::size_t>(j)];
  }

  // Draw this text under another, with its first character below position offset.
  void align(const TracedText& under, int offset, Where at = Where::current()) {
    t_->emit("text.align", {{"id", id_}, {"under", under.id_}, {"offset", offset}}, at);
  }

  // Add characters at the end.
  void append(std::string_view text, Where at = Where::current()) {
    s_ += text;
    t_->emit("text.append", {{"id", id_}, {"text", text}}, at);
  }

  // Remove `count` characters starting at `i` and put `text` in their place.
  void splice(int i, int count, std::string_view text, Where at = Where::current()) {
    s_.replace(static_cast<std::size_t>(i), static_cast<std::size_t>(count), text);
    t_->emit("text.splice", {{"id", id_}, {"i", i}, {"count", count}, {"text", text}}, at);
  }
  // Replace character `i`.
  void set(int i, char c, Where at = Where::current()) { splice(i, 1, std::string(1, c), at); }
  // Insert characters before position `i`.
  void insert(int i, std::string_view text, Where at = Where::current()) { splice(i, 0, text, at); }
  // Remove `count` characters starting at `i`.
  void remove(int i, int count = 1, Where at = Where::current()) { splice(i, count, "", at); }
  // Remove every character.
  void clear(Where at = Where::current()) { splice(0, static_cast<int>(s_.size()), "", at); }

  void mark(int i, std::string_view state, Where at = Where::current()) {
    t_->emit("text.mark", {{"id", id_}, {"i", i}, {"state", state}}, at);
  }

  // Highlight the inclusive range lo..hi. lo > hi removes it.
  void range(std::string_view name, int lo, int hi, Where at = Where::current()) {
    t_->emit("text.range", {{"id", id_}, {"name", name}, {"lo", lo}, {"hi", hi}}, at);
  }

  // Show a named index pointer. -1 removes it.
  void pointer(std::string_view name, int i, Where at = Where::current()) {
    t_->emit("text.pointer", {{"id", id_}, {"name", name}, {"i", i}}, at);
  }

 private:
  Tracer* t_;
  std::string id_;
  std::string s_;
};

// A line chart of numbers the algorithm produces as it runs.
class TracedPlot {
 public:
  TracedPlot(Tracer& t, std::string id, const std::vector<std::string>& series, const std::optional<std::string>& x_label,
             const std::optional<std::string>& y_label, const Where& at)
      : t_(&t), id_(std::move(id)) {
    t_->emit("plot.new",
             {{"id", id_}, {"series", Json(series)}, {"x_label", detail::optional_id(x_label)},
              {"y_label", detail::optional_id(y_label)}},
             at);
  }

  TracedPlot(Tracer& t, std::string id, const std::vector<std::string>& series, const std::optional<std::string>& x_label,
             const std::optional<std::string>& y_label, const PlotOptions& options, const Where& at)
      : t_(&t), id_(std::move(id)) {
    Json::Object fields{{"id", id_}, {"series", Json(series)}, {"x_label", detail::optional_id(x_label)},
                        {"y_label", detail::optional_id(y_label)}};
    if (options.log_y) fields.emplace_back("y_scale", "log");
    if (options.y_min.has_value() != options.y_max.has_value()) {
      throw std::invalid_argument("a fixed vertical range needs both y_min and y_max");
    }
    if (options.y_min) {
      fields.emplace_back("y_min", *options.y_min);
      fields.emplace_back("y_max", *options.y_max);
    }
    if (!options.steps.empty()) {
      Json::Array styles;
      for (const std::string& step : options.steps) {
        if (std::find(series.begin(), series.end(), step) == series.end()) {
          throw std::invalid_argument("no series named " + step);
        }
      }
      for (const std::string& name : series) {
        const bool step = std::find(options.steps.begin(), options.steps.end(), name) != options.steps.end();
        styles.emplace_back(step ? "step" : "line");
      }
      fields.emplace_back("styles", Json(std::move(styles)));
    }
    t_->emit_fields("plot.new", std::move(fields), at);
  }

  void add(std::string_view series, double x, double y, Where at = Where::current()) {
    t_->emit("plot.add", {{"id", id_}, {"series", series}, {"x", x}, {"y", y}}, at);
  }

  // Draw a named horizontal line at height y, such as a threshold or a target, replacing any
  // earlier one of that name.
  void reference(std::string_view name, double y, Where at = Where::current()) {
    t_->emit("plot.reference", {{"id", id_}, {"name", name}, {"y", y}}, at);
  }

  // Remove the named horizontal line.
  void clear_reference(std::string_view name, Where at = Where::current()) {
    t_->emit("plot.reference", {{"id", id_}, {"name", name}, {"y", nullptr}}, at);
  }

 private:
  Tracer* t_;
  std::string id_;
};

// A picture of a layered, fully connected neural network. The network's numbers live in the
// algorithm's own arrays; this shows them. Layer 0 is the inputs.
class TracedNet {
 public:
  TracedNet(Tracer& t, std::string id, const std::vector<int>& layers, const std::vector<std::string>& inputs,
            const std::vector<std::string>& outputs, const Where& at)
      : t_(&t), id_(std::move(id)) {
    t_->emit("net.new",
             {{"id", id_}, {"layers", Json(layers)}, {"inputs", inputs.empty() ? Json() : Json(inputs)},
              {"outputs", outputs.empty() ? Json() : Json(outputs)}},
             at);
  }

  // Show the weights and biases of the connections into `layer`. weights[j][i] is the weight
  // from neuron i of the layer before to neuron j.
  void set_weights(int layer, const std::vector<std::vector<double>>& weights, const std::vector<double>& biases,
                   Where at = Where::current()) {
    Json::Array rows;
    for (const std::vector<double>& row : weights) rows.emplace_back(Json(row));
    t_->emit("net.weights", {{"id", id_}, {"layer", layer}, {"weights", Json(std::move(rows))}, {"biases", Json(biases)}},
             at);
  }

  // Show the outputs of the neurons in `layer`.
  void activate(int layer, const std::vector<double>& values, Where at = Where::current()) {
    t_->emit("net.activate", {{"id", id_}, {"layer", layer}, {"values", Json(values)}}, at);
  }

  // Show the error signal at the neurons in `layer`.
  void error(int layer, const std::vector<double>& values, Where at = Where::current()) {
    t_->emit("net.error", {{"id", id_}, {"layer", layer}, {"values", Json(values)}}, at);
  }

  // Stop showing outputs and error signals, ready for the next example.
  void clear(Where at = Where::current()) { t_->emit("net.clear", {{"id", id_}}, at); }

 private:
  Tracer* t_;
  std::string id_;
};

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

// A last-in, first-out stack of short strings, such as operators or brackets.
class TracedSymbolStack {
 public:
  TracedSymbolStack(Tracer& t, std::string id, const Where& at) : t_(&t), id_(std::move(id)) {
    t_->emit("seq.new", {{"id", id_}, {"kind", "stack"}, {"of", nullptr}}, at);
  }

  int size() const { return static_cast<int>(items_.size()); }
  bool empty() const { return items_.empty(); }
  const std::string& top() const { return items_.back(); }

  void push(std::string_view value, Where at = Where::current()) {
    items_.emplace_back(value);
    t_->emit("seq.push_back", {{"id", id_}, {"value", value}}, at);
  }

  std::string pop(Where at = Where::current()) {
    std::string value = items_.back();
    items_.pop_back();
    t_->emit("seq.pop_back", {{"id", id_}}, at);
    return value;
  }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<std::string> items_;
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

// A first-in, first-out queue of short strings, such as process names.
class TracedSymbolQueue {
 public:
  TracedSymbolQueue(Tracer& t, std::string id, const Where& at) : t_(&t), id_(std::move(id)) {
    t_->emit("seq.new", {{"id", id_}, {"kind", "queue"}, {"of", nullptr}}, at);
  }

  int size() const { return static_cast<int>(items_.size() - head_); }
  bool empty() const { return size() == 0; }
  const std::string& front() const { return items_[head_]; }

  void push(std::string_view value, Where at = Where::current()) {
    items_.emplace_back(value);
    t_->emit("seq.push_back", {{"id", id_}, {"value", value}}, at);
  }

  std::string pop(Where at = Where::current()) {
    std::string value = items_[head_++];
    t_->emit("seq.pop_front", {{"id", id_}}, at);
    return value;
  }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<std::string> items_;
  std::size_t head_ = 0;
};

// A growing list of short strings.
class TracedSymbolList {
 public:
  TracedSymbolList(Tracer& t, std::string id, const Where& at) : t_(&t), id_(std::move(id)) {
    t_->emit("seq.new", {{"id", id_}, {"kind", "list"}, {"of", nullptr}}, at);
  }

  int size() const { return static_cast<int>(items_.size()); }
  bool empty() const { return items_.empty(); }
  const std::string& get(int i) const { return items_[static_cast<std::size_t>(i)]; }
  const std::vector<std::string>& to_vector() const { return items_; }

  void append(std::string_view value, Where at = Where::current()) {
    items_.emplace_back(value);
    t_->emit("seq.push_back", {{"id", id_}, {"value", value}}, at);
  }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<std::string> items_;
};

// A priority queue of short strings. Ties go to the string that comes first by character code,
// then to the earlier push, in every language.
class TracedSymbolPriorityQueue {
 public:
  TracedSymbolPriorityQueue(Tracer& t, std::string id, const Where& at) : t_(&t), id_(std::move(id)) {
    t_->emit("seq.new", {{"id", id_}, {"kind", "priority"}, {"of", nullptr}}, at);
  }

  int size() const { return static_cast<int>(items_.size()); }
  bool empty() const { return items_.empty(); }
  double min_priority() const { return items_.front().first; }

  void push(std::string_view value, double priority, Where at = Where::current()) {
    const std::pair<double, std::string> item{priority, std::string(value)};
    std::size_t i = 0;
    while (i < items_.size() && items_[i] <= item) ++i;
    items_.insert(items_.begin() + static_cast<std::ptrdiff_t>(i), item);
    t_->emit("seq.insert", {{"id", id_}, {"i", i}, {"value", value}, {"priority", priority}}, at);
  }

  std::string pop(Where at = Where::current()) {
    std::string value = items_.front().second;
    items_.erase(items_.begin());
    t_->emit("seq.pop_front", {{"id", id_}}, at);
    return value;
  }

 private:
  Tracer* t_;
  std::string id_;
  std::vector<std::pair<double, std::string>> items_;  // sorted by (priority, value), stable
};

// The storage of a hash table: numbered buckets, each a list of (key, value) entries.
class TracedBuckets {
 public:
  TracedBuckets(Tracer& t, std::string id, int count, const Where& at)
      : t_(&t), id_(std::move(id)), b_(static_cast<std::size_t>(count)) {
    t_->emit("buckets.new", {{"id", id_}, {"count", count}}, at);
  }

  TracedBuckets(Tracer& t, std::string id, int count, const std::vector<std::string>& labels, const Where& at)
      : t_(&t), id_(std::move(id)), b_(static_cast<std::size_t>(count)) {
    Json::Array shown;
    for (const std::string& text : labels) shown.push_back(Json(text));
    t_->emit("buckets.new", {{"id", id_}, {"count", count}, {"labels", Json(std::move(shown))}}, at);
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

  // Show a few characters beside the node: a height, a bound, a count. An empty string removes them.
  void note(std::string_view text, Where at = Where::current()) {
    t_->emit("nodes.note", {{"id", *pool_}, {"node", id_}, {"text", text}}, at);
  }

  // A node that holds several keys in order, and a child between each two of them: a B-tree node.

  int key_count() const { return static_cast<int>(keys_.size()); }
  // Read key `i` of a node created with TracedNodes::create_keys.
  int key(int i, Where at = Where::current()) {
    t_->emit("nodes.read", {{"id", *pool_}, {"node", id_}, {"i", i}}, at);
    return keys_[static_cast<std::size_t>(i)];
  }
  // Key `i`, untraced.
  int peek_key(int i) const { return keys_[static_cast<std::size_t>(i)]; }
  // The node's keys, untraced.
  const std::vector<int>& keys() const { return keys_; }
  // Replace the node's keys.
  void set_keys(std::vector<int> keys, Where at = Where::current()) {
    keys_ = std::move(keys);
    t_->emit("nodes.keys", {{"id", *pool_}, {"node", id_}, {"keys", Json(keys_)}}, at);
  }

  int child_count() const { return static_cast<int>(children_.size()); }
  // Child `i` in order. Following a link is not recorded.
  TracedNode* child_at(int i) const { return children_[static_cast<std::size_t>(i)]; }
  // The node's ordered children, untraced.
  const std::vector<TracedNode*>& children() const { return children_; }
  // Replace the node's ordered children. An empty list makes it a leaf.
  void set_children(std::vector<TracedNode*> children, Where at = Where::current()) {
    children_ = std::move(children);
    std::vector<int> ids;
    for (const TracedNode* child : children_) ids.push_back(child->id_);
    t_->emit("nodes.children", {{"id", *pool_}, {"node", id_}, {"children", Json(ids)}}, at);
  }

  // Paint the node "red" or "black", as a red-black tree does. An empty string removes the paint.
  void colour(std::string_view colour, Where at = Where::current()) {
    t_->emit("nodes.colour", {{"id", *pool_}, {"node", id_}, {"colour", colour}}, at);
  }

 private:
  friend class TracedNodes;
  TracedNode(Tracer* t, const std::string* pool, int id, int value) : t_(t), pool_(pool), id_(id), value_(value) {}

  Tracer* t_;
  const std::string* pool_;
  int id_;
  int value_;
  std::vector<std::pair<std::string, TracedNode*>> links_;
  std::vector<int> keys_;
  std::vector<TracedNode*> children_;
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

  // Allocate a node that holds several keys in order, as a B-tree node does.
  TracedNode* create_keys(std::vector<int> keys, Where at = Where::current()) {
    int node = static_cast<int>(nodes_.size());
    nodes_.emplace_back(new TracedNode(t_, id_.get(), node, 0));
    nodes_.back()->keys_ = std::move(keys);
    t_->emit("nodes.add", {{"id", *id_}, {"node", node}, {"keys", Json(nodes_.back()->keys_)}}, at);
    return nodes_.back().get();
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

inline TracedArray Tracer::array(std::string id, const Json& values, std::string_view layout, Where at) {
  return TracedArray(*this, std::move(id), values.as_int_vector(), layout, at);
}
inline TracedArray Tracer::array(std::string id, std::vector<int> values, std::string_view layout, Where at) {
  return TracedArray(*this, std::move(id), std::move(values), layout, at);
}
inline TracedArray Tracer::labelled_array(std::string id, std::vector<int> values, const std::vector<std::string>& labels,
                                           Where at) {
  return TracedArray(*this, std::move(id), std::move(values), labels, at);
}
inline TracedGraph Tracer::graph(std::string id, const Json& spec, Where at) {
  return TracedGraph(*this, std::move(id), spec, std::nullopt, at);
}
inline TracedGraph Tracer::graph(std::string id, const Json& spec, std::string_view layout, Where at) {
  return TracedGraph(*this, std::move(id), spec, std::string(layout), at);
}
inline TracedGraph Tracer::empty_graph(std::string id, bool directed, Where at) {
  Json spec(Json::Object{{"directed", directed}, {"nodes", Json(Json::Array{})}, {"edges", Json(Json::Array{})}});
  return TracedGraph(*this, std::move(id), spec, std::nullopt, at);
}
inline TracedGraph Tracer::empty_graph(std::string id, bool directed, std::string_view layout, Where at) {
  Json spec(Json::Object{{"directed", directed}, {"nodes", Json(Json::Array{})}, {"edges", Json(Json::Array{})}});
  return TracedGraph(*this, std::move(id), spec, std::string(layout), at);
}
inline TracedGrid Tracer::grid(std::string id, const Json& spec, Where at) {
  return TracedGrid(*this, std::move(id), spec, at);
}
inline TracedGrid Tracer::table(std::string id, const std::vector<std::string>& row_labels,
                                const std::vector<std::string>& col_labels, Where at) {
  Json spec(Json::Object{{"row_labels", Json(row_labels)}, {"col_labels", Json(col_labels)}});
  return TracedGrid(*this, std::move(id), spec, at);
}
inline TracedBuckets Tracer::buckets(std::string id, int count, const std::vector<std::string>& labels, Where at) {
  return TracedBuckets(*this, std::move(id), count, labels, at);
}

inline TracedBuckets Tracer::buckets(std::string id, int count, Where at) {
  return TracedBuckets(*this, std::move(id), count, at);
}
inline TracedNodes Tracer::nodes(std::string id, std::string_view layout, Where at) {
  return TracedNodes(*this, std::move(id), layout, at);
}
inline TracedPlane Tracer::plane(std::string id, const Json& spec, Where at) {
  return TracedPlane(*this, std::move(id), spec, at);
}
inline TracedPegs Tracer::pegs(std::string id, const std::vector<std::string>& names, int discs, Where at) {
  return TracedPegs(*this, std::move(id), names, discs, at);
}
inline TracedText Tracer::text(std::string id, std::string text, Where at) {
  return TracedText(*this, std::move(id), std::move(text), at);
}
inline TracedPlot Tracer::plot(std::string id, const std::vector<std::string>& series, std::optional<std::string> x_label,
                               std::optional<std::string> y_label, Where at) {
  return TracedPlot(*this, std::move(id), series, x_label, y_label, at);
}
inline TracedPlot Tracer::plot(std::string id, const std::vector<std::string>& series, std::optional<std::string> x_label,
                               std::optional<std::string> y_label, const PlotOptions& options, Where at) {
  return TracedPlot(*this, std::move(id), series, x_label, y_label, options, at);
}
inline TracedNet Tracer::net(std::string id, const std::vector<int>& layers, const std::vector<std::string>& inputs,
                             const std::vector<std::string>& outputs, Where at) {
  return TracedNet(*this, std::move(id), layers, inputs, outputs, at);
}
inline TracedQueue Tracer::queue(std::string id, std::optional<std::string> of, Where at) {
  return TracedQueue(*this, std::move(id), of, at);
}
inline TracedStack Tracer::stack(std::string id, std::optional<std::string> of, Where at) {
  return TracedStack(*this, std::move(id), of, at);
}
inline TracedSymbolStack Tracer::symbol_stack(std::string id, Where at) {
  return TracedSymbolStack(*this, std::move(id), at);
}
inline TracedPriorityQueue Tracer::priority_queue(std::string id, std::optional<std::string> of, Where at) {
  return TracedPriorityQueue(*this, std::move(id), of, at);
}
inline TracedList Tracer::list(std::string id, std::optional<std::string> of, Where at) {
  return TracedList(*this, std::move(id), of, at);
}
inline TracedSymbolQueue Tracer::symbol_queue(std::string id, Where at) { return TracedSymbolQueue(*this, std::move(id), at); }
inline TracedSymbolList Tracer::symbol_list(std::string id, Where at) { return TracedSymbolList(*this, std::move(id), at); }
inline TracedSymbolPriorityQueue Tracer::symbol_priority_queue(std::string id, Where at) {
  return TracedSymbolPriorityQueue(*this, std::move(id), at);
}

}  // namespace algoviz
