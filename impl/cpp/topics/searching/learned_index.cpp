// Learned index: a model of "where in the sorted array is this key?" in place of a search tree.
//
// Fit a straight line of position against key by least squares and record the largest error it makes on
// the stored keys. A lookup predicts a position and binary-searches only the window of that many slots
// either side. The two-stage version uses the first line to choose one of a few second-stage lines, each
// fitted to its own stretch of keys and each with its own, smaller, error bound.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Column { kKeys, kError };  // columns of the models table

// position = slope * key + intercept, fitted to `count` keys, and wrong by at most `error` slots on them.
struct Line {
  double slope = 0.0;
  double intercept = 0.0;
  int count = 0;
  int error = 0;
};

// The slot the line predicts for a key, rounded and kept inside an array of `size` slots.
int predict(const Line& line, int key, int size) {
  const double p = line.slope * key + line.intercept;
  if (p <= 0.0) return 0;
  if (p >= size - 1) return size - 1;
  return static_cast<int>(p + 0.5);
}

// The least-squares line through the points (keys[i], i) for the `count` slots from `first` on.
Line fit(const std::vector<int>& keys, int first, int count, int size) {
  if (count == 0) return Line{};
  double mean_key = 0.0;
  double mean_slot = 0.0;
  for (int i = first; i < first + count; i++) {
    mean_key += keys[static_cast<std::size_t>(i)];
    mean_slot += i;
  }
  mean_key /= count;
  mean_slot /= count;
  double spread = 0.0;    // the sum of (key - mean)^2
  double together = 0.0;  // the sum of (key - mean) * (slot - mean)
  for (int i = first; i < first + count; i++) {
    const int key = keys[static_cast<std::size_t>(i)];
    spread += (key - mean_key) * (key - mean_key);
    together += (key - mean_key) * (i - mean_slot);
  }
  const double slope = spread > 0.0 ? together / spread : 0.0;
  Line line{slope, mean_slot - slope * mean_key, count, 0};
  for (int i = first; i < first + count; i++) {
    const int guess = predict(line, keys[static_cast<std::size_t>(i)], size);
    const int miss = i > guess ? i - guess : guess - i;
    if (miss > line.error) line.error = miss;
  }
  return line;
}

std::vector<int> padded(const std::vector<int>& keys, int capacity) {
  std::vector<int> slots = keys;
  slots.resize(static_cast<std::size_t>(capacity), 0);
  return slots;
}

std::vector<std::string> model_names(int stages, int leaves) {
  if (stages != 2) return {"line"};
  std::vector<std::string> rows = {"one line"};
  for (int leaf = 0; leaf < leaves; leaf++) rows.push_back("leaf " + std::to_string(leaf));
  return rows;
}

class LearnedIndex {
 public:
  LearnedIndex(const std::vector<int>& keys, int capacity, int stages, int leaves, TracedPlane& plane, Tracer& t)
      : t_(&t),
        plane_(&plane),
        stages_(stages),
        leaves_(leaves),
        size_(static_cast<int>(keys.size())),
        keys_(t.array("keys", padded(keys, capacity))),
        models_(make_models(t, keys, capacity, stages, leaves)) {
    for (int i = 0; i < size_; i++) {
      points_.push_back(plane.add(keys[static_cast<std::size_t>(i)], i));
    }
    train();
  }

  int stale() const { return stale_; }

  // Fit the line to the keys as they are now and, with two stages, a line for each leaf.
  void train() {
    const std::vector<int> keys = stored();
    trained_size_ = size_;
    stale_ = 0;
    slack_ = 0;
    root_ = fit(keys, 0, size_, size_);
    show_root();
    leaf_lines_.clear();
    if (stages_ == 2) {
      // The first line is never steeper downhill than flat, so the keys of one leaf are next to each other.
      int start = 0;
      for (int leaf = 0; leaf < leaves_; leaf++) {
        int end = start;
        while (end < size_ && leaf_of(keys[static_cast<std::size_t>(end)]) == leaf) end++;
        const Line line = fit(keys, start, end - start, size_);
        leaf_lines_.push_back(line);
        models_.set(1 + leaf, kKeys, line.count);
        models_.set(1 + leaf, kError, line.error);
        for (int i = start; i < end; i++) {
          plane_->group(points_[static_cast<std::size_t>(i)], leaf);
        }
        const std::string name = "leaf " + std::to_string(leaf);
        if (end > start) {
          plane_->path(name, segment(line, keys[static_cast<std::size_t>(start)], keys[static_cast<std::size_t>(end - 1)], 0),
                       false, "path");
        } else {
          plane_->path(name, {});
        }
        start = end;
      }
    }
  }

  // Look the key up by binary search, by the one line and, with two stages, by a leaf's line.
  // Returns the slot each of them found, -1 for none.
  std::vector<int> lookup(int key) {
    t_->set("looking for", key);
    std::pair<int, int> result = search("binary search", key, 0, size_ - 1);
    std::vector<int> answers = {result.first};
    probes_[0] += result.second;
    t_->set("probes: binary search", probes_[0]);
    result = window("one line", key, root_, root_.error + slack_);
    answers.push_back(result.first);
    probes_[1] += result.second;
    t_->set("probes: one line", probes_[1]);
    if (stages_ == 2) {
      const Line& line = leaf_lines_[static_cast<std::size_t>(leaf_of(key))];
      if (line.count == 0) {
        result = {-1, 0};  // no stored key is sent to this leaf, so this one is not stored
      } else {
        result = window("two stages", key, line, line.error);
      }
      answers.push_back(result.first);
      probes_[2] += result.second;
      t_->set("probes: two stages", probes_[2]);
    }
    if (answers.back() >= 0) {
      keys_.mark(answers.back(), "done");
      marked_.push_back(answers.back());
    } else if (answers[0] >= 0) {
      keys_.mark(answers[0], "target");
      marked_.push_back(answers[0]);
      t_->note(std::to_string(key) + " is stored in slot " + std::to_string(answers[0]) +
               ", but the model looked only where its old error bound allowed: the key is missed");
    }
    return answers;
  }

  // Put a new key in its sorted place. Every later key moves up one slot, and the models know nothing of it.
  void insert(int key) {
    for (int i : marked_) {
      keys_.mark(i, "idle");  // the marks would stay behind while the keys move on
    }
    marked_.clear();
    int at = 0;
    while (at < size_ && keys_.peek(at) < key) at++;
    for (int i = size_; i > at; i--) {
      keys_.set(i, keys_.peek(i - 1));
    }
    keys_.set(at, key);
    size_++;
    for (int i = at; i < static_cast<int>(points_.size()); i++) {
      const int point = points_[static_cast<std::size_t>(i)];
      plane_->move(point, plane_->x(point), i + 1);
    }
    const int added = plane_->add(key, at);
    points_.insert(points_.begin() + at, added);
    stale_++;
    if (stages_ == 2) {
      t_->note("A leaf's bound says nothing about a new key at its edge, so the two-stage model is fitted again");
      train();
    }
  }

  // Allow for the inserts since training: each moved a stored key by at most one slot.
  void widen() {
    slack_ = stale_;
    show_root();
  }

 private:
  // The table of models, made after the array has been given its extent.
  TracedGrid make_models(Tracer& t, const std::vector<int>& keys, int capacity, int stages, int leaves) {
    if (capacity > static_cast<int>(keys.size())) {
      keys_.extent(static_cast<int>(keys.size()), capacity);
    }
    return t.table("models", model_names(stages, leaves), {"keys", "max error"});
  }

  std::vector<int> stored() const {
    std::vector<int> keys;
    for (int i = 0; i < size_; i++) keys.push_back(keys_.peek(i));
    return keys;
  }

  // The line between two keys, moved up by `shift` slots, for drawing.
  static std::vector<std::pair<double, double>> segment(const Line& line, int low, int high, int shift) {
    std::vector<std::pair<double, double>> ends;
    ends.emplace_back(low, line.slope * low + line.intercept + shift);
    ends.emplace_back(high, line.slope * high + line.intercept + shift);
    return ends;
  }

  void show_root() {
    const std::vector<int> keys = stored();
    const int bound = root_.error + slack_;
    models_.set(0, kKeys, root_.count);
    models_.set(0, kError, bound);
    plane_->path("line", segment(root_, keys.front(), keys.back(), 0), false, "active");
    plane_->path("upper bound", segment(root_, keys.front(), keys.back(), bound), false, "frontier");
    plane_->path("lower bound", segment(root_, keys.front(), keys.back(), -bound), false, "frontier");
  }

  // The second-stage line the first line sends a key to.
  int leaf_of(int key) const { return predict(root_, key, trained_size_) * leaves_ / trained_size_; }

  // Binary search for the key in slots lo..hi. Returns its slot, or -1, and the number of keys looked at.
  std::pair<int, int> search(const std::string& name, int key, int lo, int hi) {
    int probes = 0;
    int found = -1;
    keys_.range(name, lo, hi);
    while (lo <= hi && found < 0) {
      const int mid = (lo + hi) / 2;
      probes++;
      const int value = keys_.get(mid);
      if (value == key) {
        found = mid;
      } else if (value < key) {
        lo = mid + 1;
        keys_.range(name, lo, hi);
      } else {
        hi = mid - 1;
        keys_.range(name, lo, hi);
      }
    }
    keys_.range(name, 0, -1);
    return {found, probes};
  }

  // Predict a slot for the key and search only within `bound` slots of it.
  std::pair<int, int> window(const std::string& name, int key, const Line& line, int bound) {
    const int guess = predict(line, key, size_);
    keys_.pointer("predicted", guess);
    const int lo = guess - bound > 0 ? guess - bound : 0;
    const int hi = guess + bound < size_ - 1 ? guess + bound : size_ - 1;
    const std::pair<int, int> result = search(name, key, lo, hi);
    keys_.pointer("predicted", -1);
    return result;
  }

  Tracer* t_;
  TracedPlane* plane_;
  int stages_;
  int leaves_;
  int size_;
  TracedArray keys_;
  TracedGrid models_;
  std::vector<int> points_;
  Line root_;
  std::vector<Line> leaf_lines_;
  int trained_size_ = 0;
  int stale_ = 0;                  // inserts since the models were fitted
  int slack_ = 0;                  // how many of those the error bounds have been widened for
  int probes_[3] = {0, 0, 0};      // by binary search, by the one line, by the two stages
  std::vector<int> marked_;        // slots marked as found or missed
};

void run(const Json& input, Tracer& t) {
  t.legend("active", "Fitted line");
  t.legend("frontier", "Error bound");
  t.legend("path", "Second-stage line");
  t.legend("done", "Found");
  t.legend("target", "Stored, but missed");
  const Json& operations = input["operations"];
  int inserts = 0;
  for (const Json& operation : operations.as_array()) {
    if (operation[0].as_string() == "insert") inserts++;
  }
  TracedPlane plane = t.plane("positions", input["plane"]);
  const std::vector<int> keys = input["keys"].as_int_vector();
  LearnedIndex index(keys, static_cast<int>(keys.size()) + inserts, static_cast<int>(input["stages"].as_int()),
                     static_cast<int>(input["leaves"].as_int()), plane, t);
  for (const Json& operation : operations.as_array()) {
    const std::string& kind = operation[0].as_string();
    if (kind == "lookup") {
      index.lookup(static_cast<int>(operation[1].as_int()));
    } else if (kind == "insert") {
      const int key = static_cast<int>(operation[1].as_int());
      t.note("Insert " + std::to_string(key) + ": the keys after it each move up one slot");
      index.insert(key);
    } else if (kind == "widen") {
      t.note("Widen the error bound by " + std::to_string(index.stale()) +
             ", the number of inserts since the line was fitted");
      index.widen();
    } else if (kind == "retrain") {
      t.note("Fit the model again to the keys as they are now");
      index.train();
    }
  }
}

ALGOVIZ_TOPIC("searching/learned-index", run)

}  // namespace
