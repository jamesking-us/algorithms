// The C++ tracer library.
//
// A Tracer writes trace events (spec/trace-v1.md) to a stream. Algorithms never build
// events by hand: they use the traced structures created by Tracer::array, Tracer::graph,
// Tracer::queue and Tracer::stack, which behave like ordinary containers and record what
// is done to them. Tracer::none() records nothing.
#pragma once

#include <initializer_list>
#include <map>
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
class TracedGraph;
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

inline TracedArray Tracer::array(std::string id, const Json& values, Where at) {
  return TracedArray(*this, std::move(id), values.as_int_vector(), at);
}
inline TracedGraph Tracer::graph(std::string id, const Json& spec, Where at) {
  return TracedGraph(*this, std::move(id), spec, at);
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
