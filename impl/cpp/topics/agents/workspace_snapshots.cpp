// Snapshots and rewind: an agent's workspace of files is kept as a tree whose nodes are never changed
// once made. Writing a file makes a new leaf and new copies of the directories on the path up to the
// root, and everything else is shared with the tree before. A snapshot is then just a pointer to a root:
// taking one before each step costs nothing, rewinding is moving a pointer back, and two attempts can
// branch from the same snapshot. What a step does outside the workspace, such as sending a message, is
// not in the tree and no rewind brings it back. The steps are scripted; no agent runs here.
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int FILES = 0, COPIED = 1, FULL = 2;  // the columns of the cost table

// A file or a directory in one or more versions of the workspace. Never changed once the step that
// made it is over.
struct Entry {
  std::string name;
  int version;                   // of a file's content; 0 for a directory
  bool is_file;
  std::vector<Entry*> children;  // empty for a file
  int made_in;                   // the step that made this entry
  TracedNode* node;              // its picture
};

struct FileVersion {
  std::string path;
  int version;
};

bool holds(const std::vector<Entry*>& entries, const Entry* entry) {
  return std::find(entries.begin(), entries.end(), entry) != entries.end();
}

std::vector<std::string> split_path(const std::string& path) {
  std::vector<std::string> parts;
  std::string part;
  for (const char ch : path) {
    if (ch == '/') {
      parts.push_back(part);
      part.clear();
    } else {
      part += ch;
    }
  }
  parts.push_back(part);
  return parts;
}

class Workspace {
 public:
  Workspace(Tracer& t, const Json& spec) : nodes_(t.nodes("workspace", "tree")) {
    current_ = build(spec);
    nodes_.pointer("head", current_->node);
  }

  int step() const { return step_; }
  Entry* current() const { return current_; }
  const std::vector<Entry*>& snapshots() const { return snapshots_; }
  int entries() const { return static_cast<int>(all_.size()); }
  int made_this_step() const { return static_cast<int>(fresh_.size()); }

  // The number of entries in the tree under `entry`: what a full copy would have to make.
  int count(const Entry* entry) const {
    int total = 1;
    for (const Entry* child : entry->children) total += count(child);
    return total;
  }

  // Remember the current tree. Nothing is copied: a snapshot is its root. Returns its number; if
  // nothing has changed since the last snapshot, that one is returned.
  int snapshot() {
    for (std::size_t k = 0; k < snapshots_.size(); k++) {
      if (snapshots_[k] == current_) return static_cast<int>(k);
    }
    snapshots_.push_back(current_);
    const int number = static_cast<int>(snapshots_.size()) - 1;
    current_->node->note("s" + std::to_string(number));
    return number;
  }

  void begin_step() {
    for (Entry* entry : fresh_) entry->node->mark("idle");
    fresh_.clear();
    step_++;
  }

  // Give the file at `path` new content, in a new version of the tree.
  void write(const std::vector<std::string>& path) {
    Entry* root = write(current_, path, 0);
    if (root != current_) {
      current_ = root;
      nodes_.pointer("head", root->node);
    }
  }

  // Go back to a snapshot: move the pointer. Entries that no snapshot and no current tree reaches any
  // more are released. Returns how many were.
  int rewind(int snapshot) {
    current_ = snapshots_[static_cast<std::size_t>(snapshot)];
    nodes_.pointer("head", current_->node);
    std::vector<Entry*> reached;
    for (Entry* root : snapshots_) reach(root, reached);
    std::vector<Entry*> kept;
    int released = 0;
    for (Entry* entry : all_) {
      if (holds(reached, entry)) {
        kept.push_back(entry);
      } else {
        nodes_.free(entry->node);
        released++;
      }
    }
    all_ = kept;
    std::vector<Entry*> still_fresh;
    for (Entry* entry : fresh_) {
      if (holds(kept, entry)) still_fresh.push_back(entry);
    }
    fresh_ = still_fresh;
    return released;
  }

  // Every file under `entry` with the version of its content, untraced.
  void files(const Entry* entry, const std::string& path, std::vector<FileVersion>& found) const {
    if (entry->is_file) {
      found.push_back({path, entry->version});
      return;
    }
    for (const Entry* child : entry->children) files(child, path.empty() ? child->name : path + "/" + child->name, found);
  }

 private:
  Entry* make(const std::string& name, int version, bool is_file, const std::vector<Entry*>& children) {
    TracedNode* node = nodes_.create(version, name);
    storage_.push_back(std::make_unique<Entry>(Entry{name, version, is_file, children, step_, node}));
    Entry* entry = storage_.back().get();
    if (!is_file) entry->node->set_children(pictures(children));
    all_.push_back(entry);
    return entry;
  }

  static std::vector<TracedNode*> pictures(const std::vector<Entry*>& children) {
    std::vector<TracedNode*> nodes;
    for (const Entry* child : children) nodes.push_back(child->node);
    return nodes;
  }

  Entry* build(const Json& spec) {
    if (!spec.contains("children")) return make(spec["name"].as_string(), 1, true, {});
    std::vector<Entry*> children;
    for (const Json& child : spec["children"].as_array()) children.push_back(build(child));
    return make(spec["name"].as_string(), 0, false, children);
  }

  // A version of `entry` in which the file at path[depth:] is new. Entries this step has already made
  // are its own to change; anything older is copied, sharing all its other children.
  Entry* write(Entry* entry, const std::vector<std::string>& path, std::size_t depth) {
    if (depth == path.size()) {
      Entry* leaf = make(entry->name, entry->version + 1, true, {});
      leaf->node->note("v" + std::to_string(leaf->version));
      mark_fresh(leaf);
      return leaf;
    }
    std::size_t k = 0;
    while (entry->children[k]->name != path[depth]) k++;
    Entry* changed = write(entry->children[k], path, depth + 1);
    if (entry->made_in == step_) {
      if (changed != entry->children[k]) {
        entry->children[k] = changed;
        entry->node->set_children(pictures(entry->children));
      }
      return entry;
    }
    std::vector<Entry*> children = entry->children;
    children[k] = changed;
    Entry* copy = make(entry->name, 0, false, children);
    mark_fresh(copy);
    return copy;
  }

  void mark_fresh(Entry* entry) {
    entry->node->mark("frontier");
    fresh_.push_back(entry);
  }

  void reach(Entry* entry, std::vector<Entry*>& reached) const {
    if (holds(reached, entry)) return;
    reached.push_back(entry);
    for (Entry* child : entry->children) reach(child, reached);
  }

  TracedNodes nodes_;
  std::vector<std::unique_ptr<Entry>> storage_;  // owns every entry ever made
  std::vector<Entry*> all_;                      // every entry that still exists, in the order made
  int step_ = 0;
  std::vector<Entry*> fresh_;  // the entries the last step made
  Entry* current_ = nullptr;
  std::vector<Entry*> snapshots_;
};

struct Totals {
  int copied;  // entries copied in all
  int full;    // what full copies would have cost
};

// Carry out the scripted steps.
Totals run_steps(Workspace& workspace, const Json& steps, TracedGrid& cost, TracedGrid* outbox, Tracer& t) {
  int copied_total = 0;
  int full_total = 0;
  std::vector<int> sent_rows;   // rows of the outbox
  std::vector<int> sent_after;  // the snapshot each message was sent after
  int shown = 0;                // the number of snapshots last shown
  for (const Json& step : steps.as_array()) {
    const std::string& kind = step["do"].as_string();
    if (kind == "rewind") {
      const int to = static_cast<int>(step["to"].as_int());
      const bool keep = step["keep"].as_bool();
      if (keep) {
        const int kept = workspace.snapshot();
        t.note("Keep this attempt as snapshot s" + std::to_string(kept) + ", then go back to s" + std::to_string(to) +
               " to try another way");
        shown = static_cast<int>(workspace.snapshots().size());
        t.set("snapshots", shown);
      }
      const int released = workspace.rewind(to);
      if (!keep) {
        t.note("Rewind to s" + std::to_string(to) + ": the pointer moves back, and the " + std::to_string(released) +
               " entries only the abandoned step made are released");
      }
      int still_sent = 0;
      for (std::size_t k = 0; k < sent_rows.size(); k++) {
        if (sent_after[k] >= to && outbox != nullptr) {
          outbox->mark(sent_rows[k], 0, "target");
          still_sent++;
        }
      }
      if (still_sent > 0) {
        t.note("What was sent after that snapshot is not in the tree: the rewind restores every file and "
               "leaves the message sent");
      }
      continue;
    }
    const int before = workspace.snapshot();
    if (static_cast<int>(workspace.snapshots().size()) != shown) {
      shown = static_cast<int>(workspace.snapshots().size());
      t.set("snapshots", shown);
    }
    workspace.begin_step();
    if (kind == "send" && outbox != nullptr) {
      const int row = outbox->add_row(step["text"].as_string());
      outbox->set(row, 0, workspace.step());
      sent_rows.push_back(row);
      sent_after.push_back(before);
      continue;
    }
    const int full = workspace.count(workspace.current());
    const Json& paths = step["paths"];
    for (const Json& path : paths.as_array()) workspace.write(split_path(path.as_string()));
    const int copied = workspace.made_this_step();
    const int row = cost.add_row("step " + std::to_string(workspace.step()) + ": " + step["what"].as_string());
    cost.set(row, FILES, static_cast<int>(paths.size()));
    cost.set(row, COPIED, copied);
    cost.set(row, FULL, full);
    copied_total += copied;
    full_total += full;
    if (copied == full) {
      t.note("Every file changed, so every directory above them is copied too: " + std::to_string(copied) +
             " new entries, the same as a full copy. Nothing is shared with the snapshot");
    }
  }
  return {copied_total, full_total};
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "New in this step");
  t.legend("target", "Outside the workspace: a rewind cannot undo it");
  Workspace workspace(t, input["workspace"]);
  TracedGrid cost = t.table("cost", {}, {"files written", "entries copied", "full copy"});
  bool sends = false;
  for (const Json& step : input["steps"].as_array()) sends = sends || step["do"].as_string() == "send";
  std::optional<TracedGrid> outbox;
  if (sends) outbox.emplace(t.table("sent messages", {}, {"step"}));
  const Totals totals = run_steps(workspace, input["steps"], cost, outbox ? &*outbox : nullptr, t);
  t.set("entries copied in all", totals.copied);
  t.set("full copies would be", totals.full);
  std::vector<FileVersion> files;
  workspace.files(workspace.current(), "", files);
  std::string changed;
  for (const FileVersion& file : files) {
    if (file.version > 1) changed += (changed.empty() ? "" : ", ") + file.path + " v" + std::to_string(file.version);
  }
  std::vector<Entry*> versions = workspace.snapshots();
  if (!holds(versions, workspace.current())) versions.push_back(workspace.current());
  int held = 0;
  for (const Entry* root : versions) held += workspace.count(root);
  t.note("The workspace ends with " + (changed.empty() ? std::string("every file as it began") : changed) + ". The " +
         std::to_string(versions.size()) +
         " versions still kept (the snapshots and the workspace as it is now) are held in " +
         std::to_string(workspace.entries()) + " entries; as separate copies they would take " + std::to_string(held));
}

ALGOVIZ_TOPIC("agents/workspace-snapshots", run)

}  // namespace
