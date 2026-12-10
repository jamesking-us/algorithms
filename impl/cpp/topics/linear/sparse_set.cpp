// A sparse set: a set of small integers kept in two arrays that need no initialising, with
// constant-time insert, remove, membership test and clear.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Fresh memory holds whatever was there before: stand-in garbage from the generator.
std::vector<int> garbage(Prng& prng, int universe) {
  std::vector<int> values;
  for (int k = 0; k < universe; k++) {
    values.push_back(prng.next_int(universe));
  }
  return values;
}

// A set of integers from 0 to universe - 1.
//
// dense[0..n-1] lists the members in no particular order, and sparse[x] says where x is in
// dense. Neither array is ever cleared: x is a member exactly when the two agree,
// sparse[x] < n and dense[sparse[x]] == x, whatever else the arrays hold.
class SparseSet {
 public:
  SparseSet(Tracer& t, int universe, Prng& prng)
      : t_(&t), dense_(t.array("dense", garbage(prng, universe))), sparse_(t.array("sparse", garbage(prng, universe))) {
    dense_.extent(n_, universe);
    t.set("n", n_);
  }

  bool contains(int x) {
    int found = find(x);
    done();
    return found != -1;
  }

  // Add x at the end of dense. Returns false if it was already a member.
  bool insert(int x) {
    if (find(x) != -1) {
      done();
      return false;
    }
    dense_.set(n_, x);
    sparse_.set(x, n_);
    n_++;
    dense_.extent(n_, dense_.size());
    t_->set("n", n_);
    done();
    return true;
  }

  // Move the last member into x's place in dense. Returns false if x was not a member.
  bool remove(int x) {
    int i = find(x);
    if (i == -1) {
      done();
      return false;
    }
    int last = dense_.get(n_ - 1);
    dense_.set(i, last);
    sparse_.set(last, i);
    n_--;
    dense_.extent(n_, dense_.size());
    t_->set("n", n_);
    done();
    return true;
  }

  // Empty the set in one step: nothing is erased, n just goes back to 0.
  void clear() {
    n_ = 0;
    dense_.extent(n_, dense_.size());
    t_->set("n", n_);
    t_->set("check", Json());
  }

  // The members in the order dense holds them: a walk over n entries, not the universe.
  std::vector<int> members() {
    std::vector<int> found;
    std::string shown;
    for (int i = 0; i < n_; i++) {
      found.push_back(dense_.get(i));
      shown += (i > 0 ? " " : "") + std::to_string(found.back());
      t_->set("members", shown);
    }
    return found;
  }

 private:
  // Where x is in dense, or -1. The cross-check that makes garbage harmless.
  int find(int x) {
    sparse_.pointer("x", x);
    int i = sparse_.get(x);
    std::string at = "sparse[" + std::to_string(x) + "] = " + std::to_string(i);
    if (i >= n_) {
      t_->set("check", at + ", not below n = " + std::to_string(n_) + ": not a member");
      return -1;
    }
    dense_.pointer("i", i);
    int member = dense_.get(i);
    std::string in = "dense[" + std::to_string(i) + "] = ";
    if (member != x) {
      t_->set("check", at + " < " + std::to_string(n_) + ", but " + in + std::to_string(member) + ", not " +
                           std::to_string(x) + ": not a member");
      return -1;
    }
    t_->set("check", at + " < " + std::to_string(n_) + " and " + in + std::to_string(x) + ": a member");
    return i;
  }

  void done() {
    sparse_.pointer("x", -1);
    dense_.pointer("i", -1);
  }

  Tracer* t_;
  TracedArray dense_;
  TracedArray sparse_;
  int n_ = 0;
};

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  SparseSet items(t, static_cast<int>(input["universe"].as_int()), prng);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "insert") {
      items.insert(static_cast<int>(operation[1].as_int()));
    } else if (name == "remove") {
      items.remove(static_cast<int>(operation[1].as_int()));
    } else if (name == "contains") {
      items.contains(static_cast<int>(operation[1].as_int()));
    } else if (name == "clear") {
      items.clear();
    } else if (name == "members") {
      items.members();
    }
  }
}

ALGOVIZ_TOPIC("linear/sparse-set", run)

}  // namespace
