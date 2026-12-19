// Generational garbage collection: most objects die young, so new objects go into a small nursery
// that is collected often and cheaply. A minor collection traces only the young objects, starting from
// the roots and from the remembered set, copies the survivors into the survivor space, and promotes an
// object that survives a second time into the old generation, which a minor collection never examines.
// The remembered set lists the old objects that point to young ones: the write barrier adds an old
// object to it whenever the program stores a pointer to a young object into it. Without the barrier, a
// young object reachable only from an old one is freed while still in use.
#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Row { kNursery, kSurvivor };  // rows of the young generation table
const int kRoots = 0;              // the graph node that stands for the roots

template <typename T>
bool contains(const std::vector<T>& items, const T& item) {
  return std::find(items.begin(), items.end(), item) != items.end();
}

std::vector<std::string> slot_names(int size) {
  std::vector<std::string> names;
  for (int k = 0; k < size; k++) names.push_back(std::to_string(k));
  return names;
}

class Heap {
 public:
  Heap(int size, bool barrier, Tracer& t)
      : t_(&t), size_(size), barrier_(barrier), graph_(t.empty_graph("heap", true)) {
    graph_.add_node("roots");
    young_.emplace(t.table("young generation", {"nursery", "survivor"}, slot_names(size)));
    old_.emplace(t.symbol_list("old generation"));
    remembered_.emplace(t.symbol_queue("remembered set"));
  }

  int collections() const { return collections_; }
  int old_objects() const { return static_cast<int>(std::count(where_.begin(), where_.end(), "old")); }
  int number(const std::string& name) const { return number_.at(name); }
  const std::string& where(int node) const { return where_[static_cast<std::size_t>(node)]; }

  void allocate(const std::string& name) {
    if (static_cast<int>(nursery_.size()) == size_) {
      explain("full", "The nursery is full: a minor collection runs before " + name + " can be allocated");
      minor();
    }
    const int node = graph_.add_node(name);
    names_.push_back(name);
    number_[name] = node;
    where_.push_back("nursery");
    refs_.emplace_back();
    young_->set_text(kNursery, static_cast<int>(nursery_.size()), name);
    nursery_.push_back(node);
    graph_.mark_node(node, "frontier");
  }

  // Store a pointer to `target` in `source`. The write barrier runs on every such store.
  void link(int source, int target) {
    std::vector<int>& refs = refs_[static_cast<std::size_t>(source)];
    if (contains(refs, target)) return;
    refs.push_back(target);
    graph_.add_edge(source, target);
    if (source != kRoots && where(source) == "old" && young_object(target)) {
      const std::string& from = name(source);
      const std::string& to = name(target);
      if (!barrier_) {
        explain("no barrier", from + " is old and " + to + " young, but there is no write barrier: nothing records this pointer");
      } else if (!contains(recorded_, source)) {
        recorded_.push_back(source);
        remembered_->push(from);
        explain("barrier", from + " is old and now points to the young " + to + ": the write barrier puts " + from +
                               " in the remembered set");
      }
    }
  }

  void unlink(int source, int target) {
    std::vector<int>& refs = refs_[static_cast<std::size_t>(source)];
    auto it = std::find(refs.begin(), refs.end(), target);
    if (it != refs.end()) {
      refs.erase(it);
      graph_.remove_edge(source, target);
    }
  }

  // Trace the young objects from the roots and the remembered set, keep the survivors, free the rest.
  void minor() {
    collections_++;
    t_->set("minor collections", collections_);
    std::vector<int> reached;
    auto reach = [&](int node) {
      if (young_object(node) && !contains(reached, node)) {
        reached.push_back(node);
        graph_.mark_node(node, "visited");
      }
    };
    for (int target : graph_.neighbors(kRoots)) reach(target);
    std::vector<int> kept;  // remembered objects, scanned as if they were roots
    while (!remembered_->empty()) {
      const int node = number(remembered_->pop());
      kept.push_back(node);
      explain("scan", name(node) + " is in the remembered set: the collector follows its pointers as if it were a root, "
                                   "without tracing the rest of the old generation");
      for (int target : graph_.neighbors(node)) reach(target);
    }
    for (std::size_t scanned = 0; scanned < reached.size(); scanned++) {  // the reached objects are the work list
      for (int target : graph_.neighbors(reached[scanned])) reach(target);
    }
    std::vector<int> promoted;
    std::vector<int> survivors;
    for (int node : reached) {
      if (where(node) == "survivor") {
        where_[static_cast<std::size_t>(node)] = "old";
        old_->append(name(node));
        graph_.mark_node(node, "done");
        promoted.push_back(node);
        explain("promote", name(node) + " has survived a second collection: it is promoted to the old generation and "
                                        "no minor collection will look at it again");
      } else {
        survivors.push_back(node);
      }
    }
    std::vector<int> dead;
    for (const std::vector<int>* space : {&nursery_, &survivors_}) {
      for (int node : *space) {
        if (!contains(reached, node)) dead.push_back(node);
      }
    }
    for (int node : dead) {
      where_[static_cast<std::size_t>(node)] = "freed";
      graph_.mark_node(node, "rejected");
      const std::vector<int> targets = refs_[static_cast<std::size_t>(node)];
      for (int target : targets) unlink(node, target);
    }
    for (std::size_t k = 0; k < nursery_.size(); k++) young_->clear(kNursery, static_cast<int>(k));
    for (std::size_t k = 0; k < survivors_.size(); k++) young_->clear(kSurvivor, static_cast<int>(k));
    for (std::size_t k = 0; k < survivors.size(); k++) {
      const int node = survivors[k];
      where_[static_cast<std::size_t>(node)] = "survivor";
      young_->set_text(kSurvivor, static_cast<int>(k), name(node));
      graph_.mark_node(node, "frontier");
    }
    nursery_.clear();
    survivors_ = survivors;
    recorded_.clear();
    std::vector<int> still = kept;
    still.insert(still.end(), promoted.begin(), promoted.end());
    for (int node : still) {  // old objects that still point into the young generation stay remembered
      const std::vector<int>& refs = refs_[static_cast<std::size_t>(node)];
      const bool points_young = std::any_of(refs.begin(), refs.end(), [&](int target) { return young_object(target); });
      if (!contains(recorded_, node) && points_young) {
        recorded_.push_back(node);
        remembered_->push(name(node));
      }
    }
    for (int node = 1; node < static_cast<int>(names_.size()); node++) {
      for (int target : refs_[static_cast<std::size_t>(node)]) {
        if (where(node) == "old" && contains(dead, target)) {
          graph_.mark_edge(node, target, "rejected");
          t_->note(name(node) + " still points to " + name(target) +
                   ", which has just been freed: no root or remembered object led the collector to it");
        }
      }
    }
    t_->set("last collection", "traced " + std::to_string(reached.size()) + ", freed " + std::to_string(dead.size()) +
                                   ", promoted " + std::to_string(promoted.size()));
  }

 private:
  const std::string& name(int node) const { return names_[static_cast<std::size_t>(node)]; }

  bool young_object(int node) const { return where(node) == "nursery" || where(node) == "survivor"; }

  void explain(const std::string& key, const std::string& text) {
    if (explained_.insert(key).second) t_->note(text);
  }

  Tracer* t_;
  int size_;
  bool barrier_;
  TracedGraph graph_;
  std::optional<TracedGrid> young_;
  std::optional<TracedSymbolList> old_;
  std::optional<TracedSymbolQueue> remembered_;
  std::vector<std::string> names_ = {"roots"};          // by graph node
  std::map<std::string, int> number_;                   // by name
  std::vector<std::string> where_ = {"roots"};          // "nursery", "survivor", "old" or "freed", by node
  std::vector<std::vector<int>> refs_ = {{}};           // the objects each one points to, in the order stored
  std::vector<int> recorded_;                           // the old objects in the remembered set
  std::vector<int> nursery_;
  std::vector<int> survivors_;
  int collections_ = 0;
  std::set<std::string> explained_;
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Young");
  t.legend("visited", "Reached");
  t.legend("done", "Old");
  t.legend("rejected", "Freed");
  Heap heap(static_cast<int>(input["nursery"].as_int()), input["barrier"].as_bool(), t);
  for (const Json& op : input["ops"].as_array()) {
    const std::string& kind = op[0].as_string();
    if (kind == "new") {
      t.set("program", "new " + op[1].as_string());
      heap.allocate(op[1].as_string());
    } else if (kind == "minor") {
      t.set("program", "collect");
      heap.minor();
    } else {
      const bool from_roots = kind == "root" || kind == "drop";
      const int source = from_roots ? kRoots : heap.number(op[1].as_string());
      const int target = heap.number(op[op.size() - 1].as_string());
      if (heap.where(source) == "freed" || heap.where(target) == "freed") {
        continue;  // a real program cannot name an object it cannot reach; a script can, so skip it
      }
      t.set("program", source == kRoots ? kind + " " + op[1].as_string()
                                        : kind + " " + op[1].as_string() + " -> " + op[2].as_string());
      if (kind == "root" || kind == "link") {
        heap.link(source, target);
      } else {
        heap.unlink(source, target);
      }
    }
  }
  t.set("program", Json());
  const int old = heap.old_objects();
  t.note("After " + std::to_string(heap.collections()) + " minor collections the old generation holds " +
         std::to_string(old) + (old == 1 ? " object" : " objects"));
}

ALGOVIZ_TOPIC("systems/generational-gc", run)

}  // namespace
