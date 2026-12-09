// Adaptive replacement cache (ARC): a cache of c pages split between T1, pages seen once lately,
// and T2, pages seen at least twice. Two ghost lists, B1 and B2, remember the pages recently evicted
// from each. A miss that finds its page in a ghost list shows which side was evicted too soon, and
// moves the target size p of T1 towards that side.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Outcome { kHit, kGhost, kMiss };

// One of ARC's four lists, least recently used first, drawn as a linked list.
class PageList {
 public:
  PageList(Tracer& t, const std::string& name) : nodes_(t.nodes(name, "list")) {
    // The first node only carries the list's name; the pages hang off it.
    label_ = nodes_.create(0, name);
    nodes_.pointer("head", label_);
  }

  int size() const { return static_cast<int>(items_.size()); }

  // Where the page is in the list, or -1. A cache finds it with a hash table, so this is not traced.
  int find(int page) const {
    for (int i = 0; i < size(); i++) {
      if (items_[static_cast<std::size_t>(i)]->peek() == page) return i;
    }
    return -1;
  }

  // Add a page at the most recently used end.
  void push(int page) {
    TracedNode* node = nodes_.create(page);
    TracedNode* last = items_.empty() ? label_ : items_.back();
    last->set_next(node);
    items_.push_back(node);
  }

  // Take out the page at position i (0 is the least recently used) and return it.
  int remove(int i) {
    TracedNode* node = items_[static_cast<std::size_t>(i)];
    items_.erase(items_.begin() + i);
    int page = node->peek();
    TracedNode* before = i > 0 ? items_[static_cast<std::size_t>(i - 1)] : label_;
    before->set_next(node->next());
    nodes_.free(node);
    return page;
  }

 private:
  TracedNodes nodes_;
  TracedNode* label_ = nullptr;
  std::vector<TracedNode*> items_;
};

class Arc {
 public:
  Arc(Tracer& t, int capacity) : t_(&t), c_(capacity), t1_(t, "T1"), t2_(t, "T2"), b1_(t, "B1"), b2_(t, "B2") {
    t.set("p", p_);
  }

  int p() const { return p_; }
  int t1_size() const { return t1_.size(); }

  // Serve one reference. Return kHit, kGhost (a miss remembered by a ghost list) or kMiss.
  Outcome request(int page) {
    int i = t1_.find(page);
    if (i >= 0) {
      t1_.remove(i);  // seen twice now: it moves to T2
      t2_.push(page);
      return kHit;
    }
    i = t2_.find(page);
    if (i >= 0) {
      t2_.remove(i);
      t2_.push(page);
      return kHit;
    }

    i = b1_.find(page);
    if (i >= 0) {
      // Evicted from T1 too soon: T1 should be bigger.
      int delta = b1_.size() >= b2_.size() ? 1 : b2_.size() / b1_.size();
      p_ = std::min(c_, p_ + delta);
      t_->set("p", p_);
      replace(false);
      b1_.remove(i);
      t2_.push(page);
      return kGhost;
    }
    i = b2_.find(page);
    if (i >= 0) {
      // Evicted from T2 too soon: T2 should be bigger, so T1 smaller.
      int delta = b2_.size() >= b1_.size() ? 1 : b1_.size() / b2_.size();
      p_ = std::max(0, p_ - delta);
      t_->set("p", p_);
      replace(true);
      b2_.remove(i);
      t2_.push(page);
      return kGhost;
    }

    // A page not seen lately. Make room, and keep the ghost lists within their bounds.
    if (t1_.size() + b1_.size() == c_) {
      if (t1_.size() < c_) {
        b1_.remove(0);
        replace(false);
      } else {
        t1_.remove(0);  // B1 is empty and T1 fills the cache: its oldest page is forgotten
      }
    } else {
      int total = t1_.size() + t2_.size() + b1_.size() + b2_.size();
      if (total >= c_) {
        if (total == 2 * c_) b2_.remove(0);
        replace(false);
      }
    }
    t1_.push(page);
    return kMiss;
  }

 private:
  // Evict from the cache: from T1 if it is over its target p, otherwise from T2. The page
  // is remembered at the recent end of the matching ghost list.
  void replace(bool in_b2) {
    int size = t1_.size();
    if (size > 0 && (size > p_ || (in_b2 && size == p_))) {
      b1_.push(t1_.remove(0));
    } else {
      b2_.push(t2_.remove(0));
    }
  }

  Tracer* t_;
  int c_;
  int p_ = 0;  // the target size of T1
  PageList t1_;
  PageList t2_;
  PageList b1_;
  PageList b2_;
};

// One reference to a plain LRU cache, least recently used first. Untraced. Return whether it hit.
bool lru_step(std::vector<int>& recent, int page, int capacity) {
  auto found = std::find(recent.begin(), recent.end(), page);
  bool hit = found != recent.end();
  if (hit) {
    recent.erase(found);
  } else if (static_cast<int>(recent.size()) == capacity) {
    recent.erase(recent.begin());
  }
  recent.push_back(page);
  return hit;
}

// Serve the references with ARC and with LRU, side by side. Return the hits of each.
std::vector<int> compare(const std::vector<int>& references, int capacity, Tracer& t) {
  std::vector<std::string> columns;
  for (int page : references) columns.push_back(std::to_string(page));
  TracedGrid table = t.table("hits", {"ARC", "LRU"}, columns);
  TracedPlot chart = t.plot("target", {"p", "T1 size"}, "reference", "pages");
  Arc cache(t, capacity);
  std::vector<int> recent;
  std::vector<int> hits = {0, 0};
  for (int now = 0; now < static_cast<int>(references.size()); now++) {
    int page = references[static_cast<std::size_t>(now)];
    Outcome outcome = cache.request(page);
    table.set(0, now, page);
    if (outcome == kHit) {
      hits[0]++;
      t.set("ARC hits", hits[0]);
      table.mark(0, now, "target");
    } else {
      table.mark(0, now, outcome == kGhost ? "pivot" : "frontier");
    }
    table.set(1, now, page);
    if (lru_step(recent, page, capacity)) {
      hits[1]++;
      t.set("LRU hits", hits[1]);
      table.mark(1, now, "target");
    } else {
      table.mark(1, now, "frontier");
    }
    chart.add("p", now, cache.p());
    chart.add("T1 size", now, cache.t1_size());
  }
  return hits;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Hit");
  t.legend("frontier", "Miss");
  t.legend("pivot", "Ghost hit");
  compare(input["references"].as_int_vector(), static_cast<int>(input["capacity"].as_int()), t);
}

ALGOVIZ_TOPIC("systems/arc-cache", run)

}  // namespace
