// Git object store: every object is kept under the hash of its own content. A blob is the content of
// one file, a tree is a directory listing (names and the hashes of blobs), and a commit names one tree, its
// parent commits and a message. Writing content that is already there finds the same hash and stores
// nothing, so a commit that changes one file adds one blob, one tree and one commit, and shares the rest.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::size_t at(int i) { return static_cast<std::size_t>(i); }

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (const char ch : text) {
    h ^= static_cast<unsigned char>(ch);
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
int fold16(std::uint32_t h) { return static_cast<int>((h >> 16) ^ (h % 65536)); }

// A 16-bit hash as four hexadecimal digits.
std::string hex4(int h) {
  const std::string digits = "0123456789abcdef";
  std::string out;
  for (int shift = 12; shift >= 0; shift -= 4) out += digits[at((h >> shift) % 16)];
  return out;
}

// One object names another: the object, the object it names, and under which name.
struct Link {
  int source;
  int target;
  std::string name;
};

// A file of a snapshot: its name and its content.
struct File {
  std::string name;
  std::string content;
};

// One step of the history: a commit to make.
struct Step {
  std::string name;
  std::string branch;
  std::vector<std::string> parents;
  std::vector<File> files;
};

// The objects, each found by the hash of its content. With a picture, every write is shown on it.
class Store {
 public:
  Store(TracedGraph* picture, Tracer& t) : picture_(picture), t_(&t) {}

  std::vector<int> hashes;
  std::vector<std::string> contents;
  std::vector<Link> links;
  int found = 0;  // how many writes found their object already stored

  int size() const { return static_cast<int>(hashes.size()); }

  // Store this content under its hash, unless an object with that hash is already there. Return the
  // object's number.
  int put(const std::string& content) {
    const int h = fold16(fnv1a(content));
    t_->set("content", content);
    t_->set("hash", hex4(h));
    for (int k = 0; k < size(); k++) {
      if (hashes[at(k)] == h) {
        found++;
        show(k, "path");
        return k;
      }
    }
    hashes.push_back(h);
    contents.push_back(content);
    show(size() - 1, "done");
    return size() - 1;
  }

  // Record that object `source` names object `target`. This is already said by the content of `source`;
  // the list is kept for the picture.
  void link(int source, int target, const std::string& name) {
    links.push_back({source, target, name});
    if (picture_ != nullptr) {
      picture_->mark_edge(source, target, "visited");
      picture_->label_edge(source, target, name);
    }
  }

  // The commit is made: what it wrote or found is now simply in the store.
  void settle() {
    if (picture_ != nullptr) {
      for (const int k : touched_) picture_->mark_node(k, "visited");
    }
    touched_.clear();
  }

 private:
  void show(int k, const std::string& state) {
    touched_.push_back(k);
    if (picture_ != nullptr) picture_->mark_node(k, state);
  }

  std::vector<int> touched_;  // the objects the commit being made has written or found
  TracedGraph* picture_;
  Tracer* t_;
};

// The files in order of name (an insertion sort), so that one directory always gives one listing.
std::vector<File> by_name(const std::vector<File>& files) {
  std::vector<File> ordered = files;
  for (std::size_t i = 1; i < ordered.size(); i++) {
    std::size_t j = i;
    while (j > 0 && ordered[j].name < ordered[j - 1].name) {
      std::swap(ordered[j], ordered[j - 1]);
      j--;
    }
  }
  return ordered;
}

int index_of(const std::vector<int>& list, int value) {
  for (std::size_t k = 0; k < list.size(); k++) {
    if (list[k] == value) return static_cast<int>(k);
  }
  return -1;
}

// Write a snapshot: a blob for each file, a tree that lists them, and a commit that names the tree and
// the parent commits. Return the commit object's number.
int commit(Store& store, const std::string& message, const std::vector<File>& files, const std::vector<int>& parents) {
  std::string listing = "tree";
  std::vector<std::string> names;  // for each different blob in the tree, the file names it is listed under
  std::vector<int> blobs;
  for (const File& file : by_name(files)) {
    const int blob = store.put("blob " + file.content);
    listing += " " + file.name + "=" + hex4(store.hashes[at(blob)]);
    const int seen = index_of(blobs, blob);
    if (seen >= 0) {
      names[at(seen)] += ", " + file.name;  // two files with the same content are one blob
    } else {
      blobs.push_back(blob);
      names.push_back(file.name);
    }
  }
  int stored = store.size();
  const int tree = store.put(listing);
  if (tree == stored) {  // a new tree
    for (std::size_t k = 0; k < blobs.size(); k++) store.link(tree, blobs[k], names[k]);
  }
  std::string text = "commit " + message + " tree=" + hex4(store.hashes[at(tree)]);
  for (const int parent : parents) text += " parent=" + hex4(store.hashes[at(parent)]);
  stored = store.size();
  const int made = store.put(text);
  if (made == stored) {
    store.link(made, tree, "tree");
    for (const int parent : parents) store.link(made, parent, "parent");
  }
  return made;
}

// Make every commit of the history, in order. Return the object number of each commit.
std::vector<int> play(const std::vector<Step>& history, Store& store, Tracer& t) {
  std::vector<int> made;
  for (const Step& step : history) {
    std::vector<int> parents;
    for (const std::string& parent : step.parents) {
      for (std::size_t k = 0; k < made.size(); k++) {
        if (history[k].name == parent) parents.push_back(made[k]);
      }
    }
    const int before = store.size();
    const int found = store.found;
    t.set("commit", step.name);
    made.push_back(commit(store, step.name, step.files, parents));
    t.set("objects stored", store.size());
    const int wrote = store.size() - before;
    if (store.found > found) {
      t.note(step.name + " wrote " + std::to_string(wrote) + " new object" + (wrote != 1 ? "s" : "") + " and found " +
             std::to_string(store.found - found) + " already stored");
    } else {
      t.note(step.name + " wrote " + std::to_string(wrote) + " new objects: nothing it needed was stored yet");
    }
    store.settle();
  }
  return made;
}

// Where each object goes in the picture: commits in a row at the top, the tree of each under its first
// commit, blobs along the bottom.
Json drawing(const std::vector<Step>& history, const Store& plan, const std::vector<int>& commits) {
  const std::size_t count = plan.hashes.size();
  std::vector<double> x(count, 0.0);
  std::vector<double> y(count, 0.0);
  std::vector<bool> is_commit(count, false);
  std::vector<bool> is_tree(count, false);
  for (std::size_t i = 0; i < commits.size(); i++) {
    is_commit[at(commits[i])] = true;
    x[at(commits[i])] = (2.0 * static_cast<double>(i) + 1) / (2.0 * static_cast<double>(commits.size()));
    y[at(commits[i])] = history[i].branch == "main" ? 0.08 : 0.3;
  }
  int trees = 0;
  for (const Link& link : plan.links) {
    if (link.name == "tree" && !is_tree[at(link.target)]) {
      is_tree[at(link.target)] = true;
      trees++;
      x[at(link.target)] = x[at(link.source)];
      y[at(link.target)] = 0.62;
    }
  }
  const int blobs = static_cast<int>(count) - static_cast<int>(commits.size()) - trees;
  int seen = 0;
  Json::Array nodes;
  for (std::size_t k = 0; k < count; k++) {
    if (!is_commit[k] && !is_tree[k]) {
      x[k] = (2.0 * seen + 1) / (2.0 * blobs);
      y[k] = 0.94;
      seen++;
    }
    nodes.push_back(Json(Json::Object{{"label", hex4(plan.hashes[k])}, {"x", x[k]}, {"y", y[k]}}));
  }
  Json::Array edges;
  for (const Link& link : plan.links) edges.push_back(Json(Json::Array{link.source, link.target}));
  return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
}

std::vector<Step> read(const Json& input) {
  std::vector<Step> history;
  for (const Json& entry : input["commits"].as_array()) {
    Step step;
    step.name = entry["name"].as_string();
    step.branch = entry["branch"].as_string();
    for (const Json& parent : entry["parents"].as_array()) step.parents.push_back(parent.as_string());
    for (const Json& file : entry["files"].as_array()) {
      step.files.push_back({file[0].as_string(), file[1].as_string()});
    }
    history.push_back(step);
  }
  return history;
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Not written yet");
  t.legend("done", "Written by this commit");
  t.legend("path", "Already stored: found by its hash, not written again");
  t.legend("visited", "In the store");
  const std::vector<Step> history = read(input);
  // A first run, not shown, finds out which objects there will be, so that the picture has a place for each.
  Tracer quiet = Tracer::none();
  Store plan(nullptr, quiet);
  const std::vector<int> commits = play(history, plan, quiet);
  TracedGraph picture = t.graph("objects", drawing(history, plan, commits));
  for (int k = 0; k < picture.size(); k++) picture.mark_node(k, "rejected");
  Store store(&picture, t);
  play(history, store, t);
  int whole = 0;
  for (const Step& step : history) whole += 2 + static_cast<int>(step.files.size());
  t.note(std::to_string(history.size()) + " snapshot" + (history.size() != 1 ? "s" : "") + " stored whole would be " +
         std::to_string(whole) + " objects. Stored by content they are " + std::to_string(store.size()));
}

ALGOVIZ_TOPIC("developer-tools/git-object-store", run)

}  // namespace
