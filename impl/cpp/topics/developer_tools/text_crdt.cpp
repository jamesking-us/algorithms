// Text CRDT (a replicated growable array): several replicas of one text are edited at the same time,
// with no lock and no server deciding the order. Every character has an identity that never changes, made
// of a counter and the replica that typed it. An insertion names the character it goes after, and a
// deletion names the character it removes, which stays in the list as a tombstone so that later operations
// can still refer to it. Replicas apply each other's operations in whatever order they arrive and end with
// the same text.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int SITES = 4;  // an identity is counter * SITES + site, so identities compare by counter, then by site
const std::string SITE_NAMES = "sAB";  // site 0 wrote the starting text, sites 1 and 2 are the replicas A and B
constexpr int START = 0;  // the identity of the marker before the first character

std::size_t at_index(int i) { return static_cast<std::size_t>(i); }

// An identity as it is shown: the site and the counter, such as A5.
std::string id_name(int identity) {
  return std::string(1, SITE_NAMES[at_index(identity % SITES)]) + std::to_string(identity / SITES);
}

struct Operation {
  bool insert;  // an insertion or a deletion
  int identity;  // of the new character (0 for a deletion)
  int reference;  // the character to insert after, or the character to delete
  char letter;
  int number = -1;  // its row in the table of operations, once it has one

  std::string describe() const {
    if (insert) return id_name(identity) + ": put " + std::string(1, letter) + " after " + id_name(reference);
    return "delete " + id_name(reference);
  }
};

class Replica {
 public:
  Replica(int site, const std::string& start, Tracer& t)
      : site_(site),
        clock_(static_cast<int>(start.size())),
        nodes_(t.nodes("replica " + std::string(1, SITE_NAMES[at_index(site)]), "list")) {
    picture_.push_back(nodes_.create(0, "^"));
    for (int k = 0; k < static_cast<int>(start.size()); k++) place(k + 1, (k + 1) * SITES, start[at_index(k)]);
  }

  int site() const { return site_; }
  int waiting() const { return static_cast<int>(waiting_.size()); }

  // What a reader of this replica sees: the characters that are not deleted.
  std::string text() const {
    std::string out;
    for (std::size_t k = 1; k < ids_.size(); k++) {
      if (!deleted_[k]) out += chars_[k];
    }
    return out;
  }

  // The user of this replica types a character after visible character `position` (0: at the start).
  Operation type(int position, char letter) {
    clock_++;
    const Operation operation{true, clock_ * SITES + site_, ids_[at_index(visible(position))], letter};
    apply(operation);
    return operation;
  }

  // The user of this replica deletes visible character number `position`, counting from 1.
  Operation erase(int position) {
    const Operation operation{false, 0, ids_[at_index(visible(position))], ' '};
    apply(operation);
    return operation;
  }

  // Take an operation from the network. Return the operations that could now be applied: this one and
  // any that were waiting for it, or none if it has to wait itself.
  std::vector<Operation> receive(const Operation& operation) {
    if (!apply(operation)) {
      waiting_.push_back(operation);
      return {};
    }
    std::vector<Operation> applied = {operation};
    bool progress = true;
    while (progress) {
      progress = false;
      for (std::size_t k = 0; k < waiting_.size(); k++) {
        if (apply(waiting_[k])) {
          applied.push_back(waiting_[k]);
          waiting_.erase(waiting_.begin() + static_cast<std::ptrdiff_t>(k));
          progress = true;
          break;
        }
      }
    }
    return applied;
  }

 private:
  // Where the element with this identity is, or -1 if it has not arrived here.
  int find(int identity) const {
    for (std::size_t k = 0; k < ids_.size(); k++) {
      if (ids_[k] == identity) return static_cast<int>(k);
    }
    return -1;
  }

  // The element that is visible character number `position`, counting from 1; 0 is the start marker.
  int visible(int position) const {
    int k = 0;
    int seen = 0;
    while (seen < position) {
      k++;
      if (!deleted_[at_index(k)]) seen++;
    }
    return k;
  }

  // Put a new element at index `at` of the list.
  void place(int at, int identity, char letter) {
    TracedNode* node = nodes_.create(identity / SITES, std::string(1, letter));
    node->note(id_name(identity));
    if (at < static_cast<int>(picture_.size())) node->set_next(picture_[at_index(at)]);
    picture_[at_index(at - 1)]->set_next(node);
    ids_.insert(ids_.begin() + at, identity);
    chars_.insert(chars_.begin() + at, letter);
    deleted_.insert(deleted_.begin() + at, false);
    picture_.insert(picture_.begin() + at, node);
  }

  // Apply an operation, local or from another replica. Return false, changing nothing, if the
  // character it refers to has not arrived here yet.
  bool apply(const Operation& operation) {
    int at = find(operation.reference);
    if (at < 0) return false;
    if (!operation.insert) {
      deleted_[at_index(at)] = true;
      picture_[at_index(at)]->mark("rejected");  // a tombstone: hidden from readers, kept as an anchor
      return true;
    }
    clock_ = std::max(clock_, operation.identity / SITES);
    at++;
    // Others may have inserted after the same character. The larger identity goes first, on every
    // replica, so skip the elements here that outrank the new one.
    while (at < static_cast<int>(ids_.size()) && ids_[at_index(at)] > operation.identity) at++;
    place(at, operation.identity, operation.letter);
    picture_[at_index(at)]->mark("done");
    return true;
  }

  int site_;
  int clock_;  // the largest counter this replica has seen
  std::vector<int> ids_ = {START};  // the identity of every element, in text order; element 0 is the start marker
  std::vector<char> chars_ = {'^'};
  std::vector<bool> deleted_ = {false};
  std::vector<Operation> waiting_;  // operations that arrived before the character they refer to
  TracedNodes nodes_;
  std::vector<TracedNode*> picture_;
};

// Two replicas, the operations they have made, and a table of where each operation has got to.
class Session {
 public:
  Session(const std::string& start, Tracer& t)
      : t_(t), replicas_(two_replicas(start, t)), table_(t.table("operations", {}, {"at A", "at B"})) {
    show_text();
  }

  Replica& replica(int which) { return replicas_[at_index(which)]; }
  int operations() const { return static_cast<int>(operations_.size()); }

  // Record an operation that replica `by` has just made and applied to itself.
  void made(Operation operation, int by) {
    const int row = table_.add_row(operation.describe());
    operation.number = row;
    operations_.push_back(operation);
    delivered_.push_back({by == 0, by == 1});
    table_.set_text(row, by, "made");
    table_.mark(row, by, "done");
    table_.set_text(row, 1 - by, "...");
    table_.mark(row, 1 - by, "frontier");
    show_text();
  }

  // The network hands operation `number` to replica `to`.
  void deliver(int number, int to) {
    if (delivered_[at_index(number)][at_index(to)]) return;
    delivered_[at_index(number)][at_index(to)] = true;
    const std::vector<Operation> applied = replicas_[at_index(to)].receive(operations_[at_index(number)]);
    if (applied.empty()) {
      table_.set_text(number, to, "wait");
      table_.mark(number, to, "visited");
      t_.note("Replica " + std::string(1, SITE_NAMES[at_index(to + 1)]) + " has not yet seen " +
              id_name(operations_[at_index(number)].reference) +
              ", which this operation refers to: it is set aside until that character arrives");
    }
    for (const Operation& operation : applied) {
      table_.set_text(operation.number, to, "ok");
      table_.mark(operation.number, to, "done");
    }
    show_text();
  }

 private:
  static std::vector<Replica> two_replicas(const std::string& start, Tracer& t) {
    std::vector<Replica> replicas;
    replicas.reserve(2);
    replicas.emplace_back(1, start, t);
    replicas.emplace_back(2, start, t);
    return replicas;
  }

  void show_text() {
    for (const Replica& replica : replicas_) {
      t_.set(std::string(1, SITE_NAMES[at_index(replica.site())]) + " reads", replica.text());
    }
  }

  Tracer& t_;
  std::vector<Replica> replicas_;
  std::vector<Operation> operations_;
  std::vector<std::vector<bool>> delivered_;  // for each operation, whether each replica has been sent it
  TracedGrid table_;
};

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Deleted: a tombstone");
  t.legend("done", "Applied");
  t.legend("frontier", "On its way");
  t.legend("visited", "Waiting for its anchor");
  Session session(input["start"].as_string(), t);
  for (const Json& step : input["steps"].as_array()) {
    const std::string& action = step["do"].as_string();
    if (action == "deliver") {
      session.deliver(static_cast<int>(step["operation"].as_int()) - 1, step["to"].as_string() == "A" ? 0 : 1);
      continue;
    }
    const int by = step["at"].as_string() == "A" ? 0 : 1;
    const int position = static_cast<int>(step["position"].as_int());
    if (action == "insert") {
      session.made(session.replica(by).type(position, step["char"].as_string()[0]), by);
    } else {
      session.made(session.replica(by).erase(position), by);
    }
  }
  for (int number = 0; number < session.operations(); number++) {  // whatever is still on its way arrives in the end
    for (int to = 0; to < 2; to++) session.deliver(number, to);
  }
  const std::string a = session.replica(0).text();
  const std::string b = session.replica(1).text();
  if (a != b) {
    t.note("The replicas disagree: A reads " + a + " and B reads " + b);
  } else if (input.contains("meant") && a != input["meant"].as_string()) {
    t.note("Both replicas read " + a + ". They agree, but each author meant " + input["meant"].as_string() +
           ": the same text everywhere is all that is promised, not the text anyone wanted");
  } else {
    t.note("Both replicas read " + a + ": the same operations, applied in different orders, gave the same text");
  }
}

ALGOVIZ_TOPIC("developer-tools/text-crdt", run)

}  // namespace
