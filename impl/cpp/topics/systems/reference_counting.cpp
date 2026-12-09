// Reference counting: every object counts the references to it. Storing a reference adds one,
// overwriting or dropping one takes one away, and an object whose count falls to 0 is freed at
// once, which releases everything it refers to in turn. A cycle keeps its own counts above 0.
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Objects with named fields, and the program's variables that refer to them.
class Heap {
 public:
  explicit Heap(Tracer& t) : t_(&t), objects_(t.nodes("heap", "tree")) {}

  // A new object. Its count is 0 until something refers to it.
  TracedNode* allocate(const std::string& name) {
    TracedNode* obj = objects_.create(0, name);
    live_.push_back(obj);
    named_[name] = obj;
    name_.push_back(name);
    count_.push_back(0);
    fields_.emplace_back();
    weak_.emplace_back();
    return obj;
  }

  void retain(TracedNode* obj) {
    if (obj == nullptr) {
      return;
    }
    count_[obj->id()]++;
    obj->note("rc=" + std::to_string(count_[obj->id()]));
  }

  // Take one reference away. At 0 the object is garbage: free it now.
  void release(TracedNode* obj) {
    if (obj == nullptr) {
      return;
    }
    count_[obj->id()]--;
    obj->note("rc=" + std::to_string(count_[obj->id()]));
    if (count_[obj->id()] == 0) {
      free(obj);
    }
  }

  // Release every strong reference the object holds, which may free more objects, then the object.
  void free(TracedNode* obj) {
    t_->enter("free", {{"object", name_[obj->id()]}});
    for (const std::string& field : fields_[obj->id()]) {
      TracedNode* target = obj->child(field);
      if (target != nullptr && !weak_[obj->id()].contains(field)) {
        obj->set_child(field, nullptr);
        release(target);
      }
    }
    clear_weak_references_to(obj);
    objects_.free(obj);
    live_.erase(std::find(live_.begin(), live_.end(), obj));
    named_.erase(name_[obj->id()]);
    t_->exit();
  }

  // A weak reference does not keep its target alive; when the target goes, it becomes null.
  void clear_weak_references_to(TracedNode* obj) {
    for (TracedNode* holder : live_) {
      for (const std::string& field : fields_[holder->id()]) {
        if (weak_[holder->id()].contains(field) && holder->child(field) == obj) {
          holder->set_child(field, nullptr);
        }
      }
    }
  }

  // variable = obj. Count the new reference before dropping the old one, so that x = x is safe.
  void assign(const std::string& variable, TracedNode* obj) {
    if (!variables_.contains(variable)) {
      order_.push_back(variable);
      variables_[variable] = nullptr;
    }
    TracedNode* old = variables_[variable];
    retain(obj);
    variables_[variable] = obj;
    objects_.pointer(variable, obj);
    release(old);
  }

  // holder.field = obj. A weak reference is stored without counting it.
  void store(TracedNode* holder, const std::string& field, TracedNode* obj, bool weak) {
    std::vector<std::string>& fields = fields_[holder->id()];
    if (std::find(fields.begin(), fields.end(), field) == fields.end()) {
      fields.push_back(field);
    }
    TracedNode* old = holder->child(field);
    bool was_weak = weak_[holder->id()].contains(field);
    if (weak) {
      weak_[holder->id()].insert(field);
    } else {
      weak_[holder->id()].erase(field);
      retain(obj);
    }
    holder->set_child(field, obj);
    if (!was_weak) {
      release(old);
    }
  }

  // Objects still allocated that no variable can reach: a cycle keeps their counts up.
  std::vector<TracedNode*> leaked() const {
    std::vector<bool> reached(count_.size(), false);
    std::vector<TracedNode*> pending;
    for (const std::string& variable : order_) {
      TracedNode* obj = variables_.at(variable);
      if (obj != nullptr) {
        pending.push_back(obj);
      }
    }
    while (!pending.empty()) {
      TracedNode* obj = pending.back();
      pending.pop_back();
      if (reached[obj->id()]) {
        continue;
      }
      reached[obj->id()] = true;
      for (const std::string& field : fields_[obj->id()]) {
        TracedNode* target = obj->child(field);
        if (target != nullptr) {
          pending.push_back(target);
        }
      }
    }
    std::vector<TracedNode*> lost;
    for (TracedNode* obj : live_) {
      if (!reached[obj->id()]) {
        lost.push_back(obj);
      }
    }
    return lost;
  }

  TracedNode* named(const std::string& name) const { return named_.at(name); }
  TracedNode* variable(const std::string& name) const {
    auto found = variables_.find(name);
    return found == variables_.end() ? nullptr : found->second;
  }
  const std::string& name(const TracedNode* obj) const { return name_[obj->id()]; }

 private:
  Tracer* t_;
  TracedNodes objects_;
  std::vector<TracedNode*> live_;  // allocated objects, in order of creation
  std::map<std::string, TracedNode*> named_;  // the same, by name
  std::vector<std::string> name_;  // node id -> name
  std::vector<int> count_;  // node id -> reference count
  std::vector<std::vector<std::string>> fields_;  // node id -> its fields, in order of first use
  std::vector<std::set<std::string>> weak_;  // node id -> the fields that hold a weak reference
  std::map<std::string, TracedNode*> variables_;
  std::vector<std::string> order_;  // variable names in order of first use
};

// Carry out one step of the program.
void execute(Heap& heap, const Json& step) {
  const std::string& op = step[0].as_string();
  if (op == "new") {  // variable = new Name
    TracedNode* obj = heap.allocate(step[2].as_string());
    heap.assign(step[1].as_string(), obj);
  } else if (op == "new_field") {  // Holder.field = new Name
    TracedNode* holder = heap.named(step[1].as_string());
    TracedNode* obj = heap.allocate(step[3].as_string());
    heap.store(holder, step[2].as_string(), obj, false);
  } else if (op == "copy") {  // variable = other variable
    heap.assign(step[1].as_string(), heap.variable(step[2].as_string()));
  } else if (op == "drop") {  // variable = null
    heap.assign(step[1].as_string(), nullptr);
  } else if (op == "store" || op == "weak") {  // Holder.field = Target or null
    TracedNode* target = step[3].is_null() ? nullptr : heap.named(step[3].as_string());
    heap.store(heap.named(step[1].as_string()), step[2].as_string(), target, op == "weak");
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Leaked");
  Heap heap(t);
  for (const Json& step : input["program"].as_array()) {
    execute(heap, step);
  }
  std::vector<TracedNode*> lost = heap.leaked();
  for (TracedNode* obj : lost) {
    obj->mark("rejected");
  }
  if (!lost.empty()) {
    std::string names;
    for (TracedNode* obj : lost) {
      names += (names.empty() ? "" : ", ") + heap.name(obj);
    }
    t.note("No variable reaches " + names +
           ", yet their counts are not 0: a cycle among them holds them up, so they are never freed");
  }
  t.set("leaked", static_cast<int>(lost.size()));
}

ALGOVIZ_TOPIC("systems/reference-counting", run)

}  // namespace
