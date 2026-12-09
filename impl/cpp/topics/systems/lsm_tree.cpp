// Log-structured merge tree: writes go to a small table in memory (the memtable). When it is full
// it is written out, sorted, as a new run (an SSTable) in level 0. When a level has too much in it,
// its runs are merged into the level below, keeping only the newest version of each key. A lookup
// searches the memtable, then the runs from newest to oldest, and stops at the first match.
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kFiles = 5;   // slots for sorted runs: enough for two runs in level 0, the levels below, and a merge's output
constexpr int kLevels = 3;  // level 2 is the bottom

// A key and its value; no value is a tombstone, which records that the key was deleted.
struct Entry {
  int key;
  std::optional<int> value;
};

std::vector<std::string> table_names() {
  std::vector<std::string> names = {"mem"};
  for (int k = 1; k <= kFiles; k++) {
    names.push_back("sst " + std::to_string(k));
  }
  return names;
}

class LsmTree {
 public:
  LsmTree(Tracer& t, int capacity, int l0_runs, int l1_size)
      : t_(&t),
        capacity_(capacity),
        l0_runs_(l0_runs),
        l1_size_(l1_size),
        tables_(t.buckets("tables", 1 + kFiles, table_names())),
        entries_(1 + kFiles),
        levels_(kLevels) {
    for (int k = 1; k <= kFiles; k++) {
      unused_.push_back(k);
    }
  }

  // Put a key, or with no value delete it, by writing to the memtable.
  void write(int key, std::optional<int> value) {
    std::vector<Entry>& memtable = entries_[0];
    for (int i = 0; i < static_cast<int>(memtable.size()); i++) {
      if (tables_.key(0, i) == key) {
        if (value && memtable[i].value) {
          tables_.set_value(0, i, *value);
          memtable[i].value = value;
          return;
        }
        tables_.remove(0, i);  // a tombstone replaces a value, or a value a tombstone
        memtable.erase(memtable.begin() + i);
        break;
      }
    }
    add(0, {key, value});
    if (static_cast<int>(memtable.size()) == capacity_) {
      flush();
    }
  }

  // The newest value of a key, or nothing if it was deleted or never written.
  std::optional<int> get(int key) {
    t_->set("looking up", key);
    t_->set("runs searched", 0);
    const std::vector<Entry>& memtable = entries_[0];
    for (int i = 0; i < static_cast<int>(memtable.size()); i++) {
      if (tables_.key(0, i) == key) {
        return answer(key, memtable[i].value, "memtable");
      }
    }
    int searched = 0;
    for (int level = 0; level < kLevels; level++) {
      for (int run : levels_[level]) {
        tables_.probe(run);
        searched++;
        t_->set("runs searched", searched);
        int lo = 0;
        int hi = static_cast<int>(entries_[run].size()) - 1;
        while (lo <= hi) {
          int mid = (lo + hi) / 2;
          int found = tables_.key(run, mid);
          if (found == key) {
            return answer(key, entries_[run][mid].value, "sst " + std::to_string(run));
          }
          if (found < key) {
            lo = mid + 1;
          } else {
            hi = mid - 1;
          }
        }
      }
    }
    t_->set("result", "not found");
    return std::nullopt;
  }

  // Which tables make up each level, newest first: what a lookup reads to know where to search.
  void show_levels() {
    std::string shown;
    for (int level = 0; level < kLevels; level++) {
      std::string runs;
      for (int run : levels_[level]) {
        runs += (runs.empty() ? "" : ", ") + std::string("sst ") + std::to_string(run);
      }
      shown += (level == 0 ? "" : "  ") + std::string("L") + std::to_string(level) + ": " + (runs.empty() ? "-" : runs);
    }
    t_->set("levels", shown);
  }

 private:
  void add(int table, Entry entry) {
    if (entry.value) {
      tables_.put(table, entry.key, *entry.value);
    } else {
      tables_.put(table, entry.key, std::to_string(entry.key) + ": del");
    }
    entries_[table].push_back(entry);
  }

  Entry take(int table, int i) {
    tables_.remove(table, i);
    Entry entry = entries_[table][i];
    entries_[table].erase(entries_[table].begin() + i);
    return entry;
  }

  // Write the full memtable out, in key order, as the newest run of level 0.
  void flush() {
    t_->note("The memtable is full: write it out in key order as a new run in level 0");
    if (static_cast<int>(levels_[0].size()) == l0_runs_) {
      t_->note("Level 0 already holds " + std::to_string(l0_runs_) + " runs: first merge them into level 1");
      compact(0);
    }
    int run = unused_.front();
    unused_.erase(unused_.begin());
    std::vector<Entry>& memtable = entries_[0];
    while (!memtable.empty()) {
      int smallest = 0;
      for (int i = 1; i < static_cast<int>(memtable.size()); i++) {
        if (memtable[i].key < memtable[smallest].key) {
          smallest = i;
        }
      }
      Entry entry = take(0, smallest);
      add(run, entry);
    }
    levels_[0].insert(levels_[0].begin(), run);
    show_levels();
  }

  // Merge every run of `level` with the run of the level below into one new run there.
  void compact(int level) {
    std::vector<int> inputs = levels_[level];  // newest first
    inputs.insert(inputs.end(), levels_[level + 1].begin(), levels_[level + 1].end());
    bool bottom = true;
    for (int deeper = level + 2; deeper < kLevels; deeper++) {
      bottom = bottom && levels_[deeper].empty();
    }
    int out = unused_.front();
    unused_.erase(unused_.begin());
    t_->enter("compact", {{"level", level}});
    merge(inputs, out, bottom);
    t_->exit();
    unused_.insert(unused_.end(), inputs.begin(), inputs.end());
    std::sort(unused_.begin(), unused_.end());
    levels_[level].clear();
    levels_[level + 1] = {out};
    show_levels();
    int size = static_cast<int>(entries_[out].size());
    if (level + 1 == 1 && size > l1_size_) {
      t_->note("Level 1 holds " + std::to_string(size) + " entries, more than " + std::to_string(l1_size_) +
               ": merge it into level 2");
      compact(1);
    }
  }

  // A k-way merge of sorted runs, newest first. For a key in several runs only the newest
  // version is kept. At the bottom level nothing older remains, so tombstones go too.
  void merge(const std::vector<int>& inputs, int out, bool bottom) {
    auto any_left = [&] {
      return std::any_of(inputs.begin(), inputs.end(), [&](int run) { return !entries_[run].empty(); });
    };
    while (any_left()) {
      std::vector<std::optional<int>> heads;
      int best = -1;
      for (int j = 0; j < static_cast<int>(inputs.size()); j++) {
        int run = inputs[j];
        if (entries_[run].empty()) {
          heads.push_back(std::nullopt);
          continue;
        }
        int key = tables_.key(run, 0);
        heads.push_back(key);
        if (best < 0 || key < *heads[best]) {
          best = j;  // on a tie the earlier, newer run wins
        }
      }
      Entry entry = take(inputs[best], 0);
      for (int j = best + 1; j < static_cast<int>(inputs.size()); j++) {
        if (heads[j] == entry.key) {
          take(inputs[j], 0);  // an older version of the same key: superseded
        }
      }
      if (entry.value || !bottom) {
        add(out, entry);
      } else {
        t_->note("The tombstone for " + std::to_string(entry.key) + " has nothing older below it left to hide: drop it");
      }
    }
  }

  // The first match is the newest version: report it and search no further.
  std::optional<int> answer(int key, std::optional<int> value, const std::string& where) {
    if (!value) {
      t_->set("result", "deleted, in " + where);
      t_->note("A tombstone for " + std::to_string(key) + " in " + where + ": the key is deleted, whatever older runs hold");
    } else {
      t_->set("result", std::to_string(*value) + ", in " + where);
    }
    return value;
  }

  Tracer* t_;
  int capacity_;  // entries the memtable holds before it is flushed
  int l0_runs_;   // runs level 0 may hold before it is merged into level 1
  int l1_size_;   // entries level 1 may hold before it is merged into level 2
  TracedBuckets tables_;
  std::vector<std::vector<Entry>> entries_;  // what each table holds, in the order shown
  std::vector<std::vector<int>> levels_;  // the tables of each level, newest first
  std::vector<int> unused_;
};

void run(const Json& input, Tracer& t) {
  LsmTree tree(t, static_cast<int>(input["memtable"].as_int()), static_cast<int>(input["level0_runs"].as_int()),
               static_cast<int>(input["level1_size"].as_int()));
  tree.show_levels();
  for (const Json& step : input["operations"].as_array()) {
    const std::string& kind = step[0].as_string();
    int key = static_cast<int>(step[1].as_int());
    if (kind == "put") {
      tree.write(key, static_cast<int>(step[2].as_int()));
    } else if (kind == "delete") {
      tree.write(key, std::nullopt);
    } else if (kind == "get") {
      tree.get(key);
    }
  }
}

ALGOVIZ_TOPIC("systems/lsm-tree", run)

}  // namespace
