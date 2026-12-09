// Copying collection (Cheney's algorithm): copy the objects the roots refer to into an empty
// to-space, then sweep a scan pointer through to-space, copying whatever each copied object refers
// to. Each copy leaves a forwarding address behind, so an object is copied once however many
// pointers lead to it. What is left in from-space is garbage, and the whole space is free at once.
#include <map>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kNull = -1;  // a pointer to nothing

// Two semispaces of words. An object is a header word holding its number of pointer fields,
// followed by the fields, each the address of another object in the same space or kNull.
class Cheney {
 public:
  Cheney(Tracer& t, const Json& objects, const Json& roots)
      : from_space_(t.array("from-space", layout(objects))),
        to_space_(t.array("to-space", std::vector<int>(static_cast<std::size_t>(from_space_.size()), 0))),
        roots_(t.array("roots", root_addresses(roots))) {
    for (const Json& object : objects.as_array()) {
      const std::string& name = object[0].as_string();
      int at = address_.at(name);
      name_at_[at] = name;
      from_space_.range(name, at, at + static_cast<int>(object[1].size()));
    }
    to_space_.extent(0, from_space_.size());
    forwarded_.assign(static_cast<std::size_t>(from_space_.size()), false);
  }

  // Evacuate everything reachable into to-space. Return the number of words copied.
  int collect() {
    for (int i = 0; i < roots_.size(); i++) {
      int root = roots_.get(i);
      if (root != kNull) {
        int moved = forward(root);
        roots_.set(i, moved);
      }
    }
    int scan = 0;
    to_space_.pointer("scan", scan);
    while (scan < free_) {
      // Between scan and free lie copied objects whose fields still point into from-space.
      int fields = to_space_.get(scan);
      for (int k = 1; k <= fields; k++) {
        int target = to_space_.get(scan + k);
        if (target != kNull) {
          int moved = forward(target);
          to_space_.set(scan + k, moved);
        }
      }
      for (int k = 0; k <= fields; k++) {
        to_space_.mark(scan + k, "visited");
      }
      scan += fields + 1;
      to_space_.pointer("scan", scan);
    }
    return free_;
  }

  TracedArray& from_space() { return from_space_; }

 private:
  // Lay the objects out one after another and turn the names in their fields into addresses.
  std::vector<int> layout(const Json& objects) {
    int at = 0;
    for (const Json& object : objects.as_array()) {
      address_[object[0].as_string()] = at;
      at += 1 + static_cast<int>(object[1].size());
    }
    std::vector<int> words;
    for (const Json& object : objects.as_array()) {
      words.push_back(static_cast<int>(object[1].size()));
      for (const Json& target : object[1].as_array()) {
        words.push_back(target.is_null() ? kNull : address_.at(target.as_string()));
      }
    }
    return words;
  }

  std::vector<int> root_addresses(const Json& roots) const {
    std::vector<int> addresses;
    for (const Json& name : roots.as_array()) {
      addresses.push_back(name.is_null() ? kNull : address_.at(name.as_string()));
    }
    return addresses;
  }

  // The to-space address of the object at from-space address p, copying it if this is the first visit.
  int forward(int p) {
    if (forwarded_[p]) {
      return from_space_.get(p);  // copied already: its header now holds the new address
    }
    int next = free_;
    int fields = from_space_.get(p);
    to_space_.set(next, fields);
    for (int k = 1; k <= fields; k++) {
      int word = from_space_.get(p + k);
      to_space_.set(next + k, word);
    }
    free_ = next + fields + 1;
    to_space_.pointer("free", free_);
    to_space_.range(name_at_.at(p), next, next + fields);
    for (int k = 0; k <= fields; k++) {
      to_space_.mark(next + k, "frontier");
    }
    from_space_.set(p, next);  // leave the forwarding address in the old header
    forwarded_[p] = true;
    from_space_.mark(p, "done");
    return next;
  }

  std::map<std::string, int> address_;  // where each object starts in from-space
  TracedArray from_space_;
  TracedArray to_space_;
  TracedArray roots_;
  std::map<int, std::string> name_at_;
  std::vector<bool> forwarded_;  // the tag that tells a forwarding address from a header
  int free_ = 0;  // the next free word in to-space
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Copied, fields not yet scanned");
  t.legend("visited", "Copied and scanned");
  t.legend("done", "Forwarding address");
  Cheney heap(t, input["objects"], input["roots"]);
  int size = heap.from_space().size();
  int copied = heap.collect();
  t.set("copied", std::to_string(copied) + " of " + std::to_string(size) + " words");
  t.note("Every reachable object is in to-space; the other " + std::to_string(size - copied) +
         " words of from-space were garbage. The spaces now swap roles");
  heap.from_space().extent(0, size);
}

ALGOVIZ_TOPIC("systems/copying-collector", run)

}  // namespace
