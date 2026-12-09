// Tri-colour incremental marking: the collector marks a few objects at a time while the program
// (the mutator) keeps running. White objects are not reached yet, grey ones are reached but their
// fields are not yet scanned, and black ones are done. A write barrier stops the mutator from hiding
// a white object behind a black one, where the collector would never look.
#include <algorithm>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Colour { kWhite, kGrey, kBlack };

// An object graph, its roots and the collector's colours, with the grey objects in a worklist.
class Collector {
 public:
  Collector(Tracer& t, std::string barrier)
      : t_(&t), barrier_(std::move(barrier)), objects_(t.nodes("heap", "tree")), grey_(t.text("grey worklist", "")) {}

  TracedNode* allocate(const std::string& name) {
    TracedNode* obj = objects_.create(0, name);
    all_.push_back(obj);
    named_[name] = obj;
    name_.push_back(name);
    fields_.emplace_back();
    colour_.push_back(kWhite);
    return obj;
  }

  void link(TracedNode* holder, const std::string& field, TracedNode* target) {
    std::vector<std::string>& fields = fields_[holder->id()];
    if (std::find(fields.begin(), fields.end(), field) == fields.end()) {
      fields.push_back(field);
    }
    holder->set_child(field, target);
  }

  // Turn a white object grey: it is reachable, and its fields still need scanning.
  void shade(TracedNode* obj) {
    if (obj == nullptr || colour_[obj->id()] != kWhite) {
      return;
    }
    colour_[obj->id()] = kGrey;
    obj->mark("frontier");
    pending_.push_back(obj);
    grey_.append(name_[obj->id()]);
  }

  // Marking begins: every object a root refers to is grey, everything else white.
  void start() {
    for (TracedNode* root : roots_) {
      shade(root);
    }
  }

  // One increment of marking: scan up to `budget` grey objects. Return how many were scanned.
  int step(int budget) {
    t_->enter("collector", {{"budget", budget}});
    int scanned = 0;
    while (scanned < budget && !pending_.empty()) {
      TracedNode* obj = pending_.front();
      pending_.pop_front();
      grey_.remove(0);
      for (const std::string& field : fields_[obj->id()]) {
        shade(obj->child(field));
      }
      colour_[obj->id()] = kBlack;
      obj->mark("visited");
      scanned++;
    }
    t_->exit();
    return scanned;
  }

  // The mutator runs `holder.field = target` while marking is under way, through the write barrier.
  void write(TracedNode* holder, const std::string& field, TracedNode* target) {
    t_->enter("mutator", {{"write", name_[holder->id()] + "." + field + " = " +
                                        (target == nullptr ? std::string("null") : name_[target->id()])}});
    if (barrier_ == "insertion") {
      shade(target);  // Dijkstra: never let a black object point to a white one
    } else if (barrier_ == "deletion") {
      shade(holder->child(field));  // Yuasa: whatever was reachable when marking began stays so
    }
    link(holder, field, target);
    if (target != nullptr && colour_[holder->id()] == kBlack && colour_[target->id()] == kWhite) {
      t_->note("Black " + name_[holder->id()] + " now points to white " + name_[target->id()] +
               ", and the collector never scans a black object again");
    }
    t_->exit();
  }

  // Scan the remaining grey objects, then sweep: free every white object and turn black ones
  // white for the next collection. Return the names of the objects freed.
  std::vector<std::string> finish() {
    while (!pending_.empty()) {
      step(static_cast<int>(pending_.size()));
    }
    t_->note("No grey objects are left, so marking is over. Sweep: free every object that is still white");
    std::vector<bool> live = reachable();
    std::vector<std::string> freed;
    for (TracedNode* obj : all_) {
      if (colour_[obj->id()] == kWhite) {
        if (live[obj->id()]) {
          TracedNode* holder = holder_of(obj, live);
          t_->note(name_[obj->id()] + " is still white, so it is freed, but " + name_[holder->id()] +
                   " points to it: the program is left holding a dangling pointer");
        }
        obj->mark("rejected");
        objects_.free(obj);
        freed.push_back(name_[obj->id()]);
      } else {
        colour_[obj->id()] = kWhite;
        obj->mark("idle");
      }
    }
    return freed;
  }

  void add_root(const std::string& variable, const std::string& name) {
    roots_.push_back(named_.at(name));
    objects_.pointer(variable, named_.at(name));
  }

  TracedNode* named(const std::string& name) const { return named_.at(name); }

 private:
  // Which objects the program can still reach from its roots, untraced.
  std::vector<bool> reachable() const {
    std::vector<bool> seen(all_.size(), false);
    std::vector<TracedNode*> pending = roots_;
    while (!pending.empty()) {
      TracedNode* obj = pending.back();
      pending.pop_back();
      if (seen[obj->id()]) {
        continue;
      }
      seen[obj->id()] = true;
      for (const std::string& field : fields_[obj->id()]) {
        TracedNode* target = obj->child(field);
        if (target != nullptr) {
          pending.push_back(target);
        }
      }
    }
    return seen;
  }

  // The first reachable object, in allocation order, with a field that points to `obj`.
  TracedNode* holder_of(TracedNode* obj, const std::vector<bool>& live) const {
    for (TracedNode* holder : all_) {
      if (live[holder->id()]) {
        for (const std::string& field : fields_[holder->id()]) {
          if (holder->child(field) == obj) {
            return holder;
          }
        }
      }
    }
    return obj;
  }

  Tracer* t_;
  std::string barrier_;  // "none", "insertion" (Dijkstra) or "deletion" (Yuasa)
  TracedNodes objects_;
  TracedText grey_;
  std::vector<TracedNode*> all_;  // every object, in order of allocation
  std::map<std::string, TracedNode*> named_;
  std::vector<std::string> name_;
  std::vector<std::vector<std::string>> fields_;  // each object's fields, in order of first use
  std::vector<Colour> colour_;
  std::vector<TracedNode*> roots_;
  std::deque<TracedNode*> pending_;  // the grey worklist, first in first out
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Grey");
  t.legend("visited", "Black");
  t.legend("rejected", "White: garbage");
  Collector gc(t, input["barrier"].as_string());
  for (const Json& name : input["objects"].as_array()) {
    gc.allocate(name.as_string());
  }
  for (const Json& field : input["fields"].as_array()) {
    gc.link(gc.named(field[0].as_string()), field[1].as_string(), gc.named(field[2].as_string()));
  }
  for (const Json& root : input["roots"].as_array()) {
    gc.add_root(root[0].as_string(), root[1].as_string());
  }
  t.set("write barrier", input["barrier"].as_string());
  gc.start();
  for (const Json& step : input["steps"].as_array()) {
    const std::string& kind = step[0].as_string();
    if (kind == "mark") {
      gc.step(static_cast<int>(step[1].as_int()));
    } else if (kind == "write") {
      TracedNode* target = step[3].is_null() ? nullptr : gc.named(step[3].as_string());
      gc.write(gc.named(step[1].as_string()), step[2].as_string(), target);
    }
  }
  std::vector<std::string> freed = gc.finish();
  t.set("freed", static_cast<int>(freed.size()));
}

ALGOVIZ_TOPIC("systems/tri-colour-marking", run)

}  // namespace
