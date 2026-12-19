// Dependency resolution: choose one version of every package that is needed so that each range
// written by a chosen version is met. Backtracking does it: take the next package something needs, try its
// versions newest first, and go back when none fits. Conflict learning makes it bearable: at a dead end,
// write down which earlier choices caused it. Those choices can never appear together in a solution, so
// the search jumps straight back to one of them and never walks into the same dead end again.
#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::size_t at(int i) { return static_cast<std::size_t>(i); }

// One need of a version: a package, and the lowest and highest version of it that is accepted.
struct Need {
  int package;
  int lowest;
  int highest;
};

// A choice: a package and the place of one of its versions.
struct Choice {
  int package;
  int place;
};

// What can be installed: packages, their versions (newest first), and for each version the packages it
// needs, each with the lowest and highest version it accepts.
class Registry {
 public:
  explicit Registry(const Json& packages) {
    for (const Json& package : packages.as_array()) names.push_back(package["name"].as_string());
    for (const Json& package : packages.as_array()) {
      std::vector<int> listed;
      std::vector<std::vector<Need>> wanted;
      for (const Json& release : package["versions"].as_array()) {
        std::vector<Need> wants;
        for (const Json& need : release["needs"].as_array()) {
          wants.push_back({index(need[0].as_string()), static_cast<int>(need[1].as_int()),
                           static_cast<int>(need[2].as_int())});
        }
        const int version = static_cast<int>(release["version"].as_int());
        std::size_t place = 0;  // keep the versions in falling order: an insertion sort
        while (place < listed.size() && listed[place] > version) place++;
        listed.insert(listed.begin() + static_cast<std::ptrdiff_t>(place), version);
        wanted.insert(wanted.begin() + static_cast<std::ptrdiff_t>(place), wants);
      }
      versions.push_back(listed);
      needs.push_back(wanted);
    }
  }

  std::vector<std::string> names;
  std::vector<std::vector<int>> versions;
  std::vector<std::vector<std::vector<Need>>> needs;  // needs[p][i]: what version number i of package p needs

  int size() const { return static_cast<int>(names.size()); }
  int count(int package) const { return static_cast<int>(versions[at(package)].size()); }

  int newest() const {
    int best = 0;
    for (const std::vector<int>& listed : versions) best = std::max(best, listed[0]);
    return best;
  }

 private:
  int index(const std::string& name) const {
    for (int p = 0; p < size(); p++) {
      if (names[at(p)] == name) return p;
    }
    return -1;
  }
};

class Resolver {
 public:
  Resolver(const Registry& registry, bool learn, TracedGrid& table, TracedGrid* learned, Tracer& t)
      : registry_(&registry), learn_(learn), table_(&table), learned_(learned), t_(&t),
        chosen_(at(registry.size()), -1) {}

  int attempts() const { return attempts_; }
  const std::vector<int>& order() const { return order_; }
  int version(int package) const { return registry_->versions[at(package)][at(chosen_[at(package)])]; }

  // Choose versions until nothing more is needed. Return nothing on success. On failure return the
  // packages whose present choices are to blame: with those choices there is no solution.
  std::optional<std::vector<bool>> solve() {
    const std::pair<int, int> next = next_needed();
    const int p = next.first;
    if (p < 0) return std::nullopt;
    std::vector<bool> blame(at(registry_->size()), false);
    if (next.second >= 0) blame[at(next.second)] = true;
    for (int i = 0; i < registry_->count(p); i++) {
      const int q = clash(p, i);
      if (q >= 0) {
        blame[at(q)] = true;
        table_->mark(p, column(p, i), "target");
        continue;
      }
      const int known = learn_ ? ruled_out(p, i) : -1;
      if (known >= 0) {
        for (const Choice& choice : conflicts_[at(known)]) {
          if (choice.package != p) blame[at(choice.package)] = true;
        }
        table_->mark(p, column(p, i), "visited");
        used_[at(known)]++;
        if (learned_ != nullptr) learned_->set(known, 0, used_[at(known)]);
        continue;
      }
      chosen_[at(p)] = i;
      order_.push_back(p);
      attempts_++;
      t_->set("versions tried", attempts_);
      table_->mark(p, column(p, i), "done");
      const std::optional<std::vector<bool>> below = solve();
      if (!below) return std::nullopt;
      order_.pop_back();
      chosen_[at(p)] = -1;
      table_->mark(p, column(p, i), "frontier");
      if (learn_ && !(*below)[at(p)]) {
        forget(p);
        return below;  // the dead end did not depend on p at all: no other version of p can help
      }
      for (int other = 0; other < registry_->size(); other++) {
        if ((*below)[at(other)] && other != p) blame[at(other)] = true;
      }
    }
    forget(p);
    if (learn_) learn_conflict(blame, p);
    return blame;
  }

 private:
  // The column of the table that shows version number i of a package.
  int column(int package, int i) const { return registry_->newest() - registry_->versions[at(package)][at(i)]; }

  // The first package that a chosen version needs and that has no version chosen yet, and the package
  // that needs it; (-1, -1) when every need is met. The first package of all is the root.
  std::pair<int, int> next_needed() const {
    if (order_.empty()) return {0, -1};
    for (const int q : order_) {
      for (const Need& need : registry_->needs[at(q)][at(chosen_[at(q)])]) {
        if (chosen_[at(need.package)] < 0) return {need.package, q};
      }
    }
    return {-1, -1};
  }

  // A chosen package whose range version i of package p breaks, or that breaks a range of that version;
  // -1 if it fits with every choice made so far.
  int clash(int p, int i) const {
    const int v = registry_->versions[at(p)][at(i)];
    for (const int q : order_) {
      for (const Need& need : registry_->needs[at(q)][at(chosen_[at(q)])]) {
        if (need.package == p && (v < need.lowest || v > need.highest)) return q;
      }
      for (const Need& need : registry_->needs[at(p)][at(i)]) {
        if (need.package == q && (version(q) < need.lowest || version(q) > need.highest)) return q;
      }
    }
    return -1;
  }

  // A learned conflict that choosing version i of package p would complete, or -1.
  int ruled_out(int p, int i) const {
    for (std::size_t k = 0; k < conflicts_.size(); k++) {
      bool complete = true;
      for (const Choice& choice : conflicts_[k]) {
        const bool made = choice.package == p ? choice.place == i : chosen_[at(choice.package)] == choice.place;
        if (!made) complete = false;
      }
      if (complete) return static_cast<int>(k);
    }
    return -1;
  }

  // Record that the choices blamed leave package p without a version.
  void learn_conflict(const std::vector<bool>& blame, int p) {
    std::vector<Choice> conflict;
    std::string text;
    for (const int q : order_) {
      if (!blame[at(q)]) continue;
      conflict.push_back({q, chosen_[at(q)]});
      text += (text.empty() ? "" : " + ") + registry_->names[at(q)] + " " + std::to_string(version(q));
    }
    conflicts_.push_back(conflict);
    used_.push_back(0);
    if (learned_ != nullptr) {
      const int row = learned_->add_row((text.empty() ? "whatever is chosen" : text) + ": no " + registry_->names[at(p)]);
      learned_->set(row, 0, 0);
    }
  }

  // Going back past package p: what was found out about its versions held only for the choices made
  // before it.
  void forget(int p) {
    for (int i = 0; i < registry_->count(p); i++) table_->mark(p, column(p, i), "idle");
  }

  const Registry* registry_;
  bool learn_;
  TracedGrid* table_;
  TracedGrid* learned_;
  Tracer* t_;
  std::vector<int> chosen_;  // for each package the place of its chosen version, or -1
  std::vector<int> order_;  // the packages in the order they were chosen
  std::vector<std::vector<Choice>> conflicts_;  // learned: choices that cannot all be made together
  std::vector<int> used_;  // how often each learned conflict has ruled a version out
  int attempts_ = 0;
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "Chosen");
  t.legend("target", "Clashes with a choice already made");
  t.legend("frontier", "Tried: led to a dead end");
  t.legend("visited", "Skipped: a learned conflict rules it out");
  const Registry registry(input["packages"]);
  const bool learn = input["learn"].as_bool();
  const int newest = registry.newest();
  std::vector<std::string> columns;
  for (int c = 0; c < newest; c++) columns.push_back("v" + std::to_string(newest - c));
  TracedGrid table = t.table("versions", registry.names, columns);
  for (int p = 0; p < registry.size(); p++) {
    for (const int v : registry.versions[at(p)]) table.set(p, newest - v, v);
  }
  std::optional<TracedGrid> learned;
  if (learn) learned = t.table("learned conflicts", {}, {"times used"});
  Resolver resolver(registry, learn, table, learned ? &*learned : nullptr, t);
  t.set("versions tried", 0);
  const std::optional<std::vector<bool>> failed = resolver.solve();
  const std::string tried = std::to_string(resolver.attempts());
  if (!failed) {
    std::string picked;
    for (const int p : resolver.order()) {
      picked += (picked.empty() ? "" : ", ") + registry.names[at(p)] + " " + std::to_string(resolver.version(p));
    }
    t.note("Solved after trying " + tried + " versions: " + picked);
  } else if (learn) {
    t.note("There is no solution, found after trying " + tried + " versions. The learned conflicts, read from the " +
           "top, are the explanation: each follows from the ranges and the lines above it");
  } else {
    t.note("There is no solution, found after trying " + tried + " versions");
  }
}

ALGOVIZ_TOPIC("developer-tools/dependency-resolution", run)

}  // namespace
