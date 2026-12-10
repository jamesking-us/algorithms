// Slab allocator: memory for small objects of a few fixed sizes. Each size has a cache, and a
// cache takes whole pages, called slabs, each cut into equal slots for its objects. A cache keeps its
// slabs on three lists: full, partial and empty. An allocation uses a partial slab first, then an
// empty one, and only then takes a new page; a free can move a slab from full to partial or from
// partial to empty. Empty slabs stay with their cache, ready for reuse, until a reclaim gives their
// pages back.
#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Kind { kFull, kPartial, kEmpty };  // the lists of each cache
constexpr int kSize = 0;                // column 0 of the pages table shows which cache owns the page

struct Slab {
  Slab(int page, int slots) : page(page), objects(static_cast<std::size_t>(slots)) {}
  int page;
  std::vector<std::string> objects;  // the object in each slot, "" if it is free

  int in_use() const {
    return static_cast<int>(std::count_if(objects.begin(), objects.end(), [](const std::string& name) { return !name.empty(); }));
  }
  bool full() const { return std::find(objects.begin(), objects.end(), "") == objects.end(); }
};

// One row of buckets per kind of list, with a bucket for each cache.
std::vector<TracedBuckets> list_views(Tracer& t, const std::vector<int>& sizes) {
  std::vector<std::string> sizes_shown;
  for (int size : sizes) sizes_shown.push_back(std::to_string(size));
  std::vector<TracedBuckets> views;
  for (const char* kind : {"full", "partial", "empty"}) {
    views.push_back(t.buckets(std::string(kind) + " slabs", static_cast<int>(sizes.size()), sizes_shown));
  }
  return views;
}

std::vector<std::string> page_labels(int pages) {
  std::vector<std::string> labels;
  for (int p = 0; p < pages; p++) labels.push_back("page " + std::to_string(p));
  return labels;
}

std::vector<std::string> slot_labels(int most) {
  std::vector<std::string> labels{"size"};
  for (int s = 0; s < most; s++) labels.push_back(std::to_string(s));
  return labels;
}

class SlabAllocator {
 public:
  SlabAllocator(std::vector<int> sizes, int page_size, int pages, Tracer& t)
      : sizes_(std::move(sizes)),
        page_size_(page_size),
        t_(&t),
        views_(list_views(t, sizes_)),
        pages_(t.table("pages", page_labels(pages), slot_labels(page_size / sizes_[0]))),
        lists_(sizes_.size()),
        owner_(static_cast<std::size_t>(pages), -1) {}

  // Place an object of `size` bytes in the smallest cache that fits it.
  bool alloc(const std::string& name, int size) {
    int cache = 0;
    while (cache < static_cast<int>(sizes_.size()) && sizes_[at(cache)] < size) cache++;
    if (cache == static_cast<int>(sizes_.size())) {
      t_->note("No cache holds objects of " + std::to_string(size) + " bytes: " + name + " fails");
      return false;
    }
    t_->set("cache", sizes_[at(cache)]);
    views_[kPartial].probe(cache);
    Slab* slab = nullptr;
    if (!list(cache, kPartial).empty()) {
      slab = list(cache, kPartial).front();
    } else {
      views_[kEmpty].probe(cache);
      if (list(cache, kEmpty).empty() && new_slab(cache) == nullptr) {
        t_->note("Every page belongs to a slab and the " + std::to_string(sizes_[at(cache)]) +
                 "-byte cache has no free slot: " + name + " fails");
        return false;
      }
      slab = list(cache, kEmpty).front();
      move(slab, cache, kEmpty, kPartial);
    }
    const int slot = static_cast<int>(std::find(slab->objects.begin(), slab->objects.end(), "") - slab->objects.begin());
    slab->objects[at(slot)] = name;
    pages_.set_text(slab->page, slot + 1, name);
    pages_.mark(slab->page, slot + 1, "done");
    where_[name] = {slab, slot, cache};
    if (slab->full()) {
      move(slab, cache, kPartial, kFull);
    } else {
      show_count(slab, cache, kPartial);
    }
    return true;
  }

  // Give an object's slot back to its slab. A name that holds no object is ignored.
  void free(const std::string& name) {
    auto found = where_.find(name);
    if (found == where_.end()) return;
    auto [slab, slot, cache] = found->second;
    where_.erase(found);
    const bool was_full = slab->full();
    slab->objects[at(slot)] = "";
    pages_.clear(slab->page, slot + 1);
    pages_.mark(slab->page, slot + 1, "frontier");
    if (was_full) move(slab, cache, kFull, kPartial);
    if (slab->in_use() == 0) {
      move(slab, cache, kPartial, kEmpty);
    } else if (!was_full) {
      show_count(slab, cache, kPartial);
    }
  }

  // Give the pages of every empty slab back. Return how many were freed.
  int reclaim() {
    int freed = 0;
    for (int cache = 0; cache < static_cast<int>(sizes_.size()); cache++) {
      views_[kEmpty].probe(cache);
      while (!list(cache, kEmpty).empty()) {
        Slab* slab = list(cache, kEmpty).front();
        list(cache, kEmpty).erase(list(cache, kEmpty).begin());
        views_[kEmpty].remove(cache, 0);
        pages_.clear(slab->page, kSize);
        for (int slot = 0; slot < static_cast<int>(slab->objects.size()); slot++) pages_.mark(slab->page, slot + 1, "idle");
        owner_[at(slab->page)] = -1;
        freed++;
      }
    }
    t_->note("Reclaim: " + std::to_string(freed) + " empty slabs give their pages back");
    return freed;
  }

 private:
  struct Place {
    Slab* slab;
    int slot;
    int cache;
  };

  static std::size_t at(int i) { return static_cast<std::size_t>(i); }
  std::vector<Slab*>& list(int cache, Kind kind) { return lists_[at(cache)][kind]; }

  int index_of(const Slab* slab, int cache, Kind kind) {
    auto& slabs = list(cache, kind);
    return static_cast<int>(std::find(slabs.begin(), slabs.end(), slab) - slabs.begin());
  }

  // Move a slab from one of its cache's lists to the end of another.
  void move(Slab* slab, int cache, Kind source, Kind target) {
    const int index = index_of(slab, cache, source);
    list(cache, source).erase(list(cache, source).begin() + index);
    views_[source].remove(cache, index);
    list(cache, target).push_back(slab);
    views_[target].put(cache, slab->page, slab->in_use(), "p" + std::to_string(slab->page));
  }

  // Update the count of objects in use shown beside a slab on its list.
  void show_count(const Slab* slab, int cache, Kind kind) {
    views_[kind].set_value(cache, index_of(slab, cache, kind), slab->in_use());
  }

  // Take the lowest free page and cut it into slots for the cache's objects.
  Slab* new_slab(int cache) {
    int page = -1;
    for (int p = 0; p < static_cast<int>(owner_.size()); p++) {
      if (owner_[at(p)] < 0) {
        page = p;
        break;
      }
    }
    if (page < 0) return nullptr;
    owner_[at(page)] = cache;
    slabs_.push_back(std::make_unique<Slab>(page, page_size_ / sizes_[at(cache)]));
    Slab* slab = slabs_.back().get();
    pages_.set(page, kSize, sizes_[at(cache)]);
    for (int slot = 0; slot < static_cast<int>(slab->objects.size()); slot++) {
      pages_.mark(page, slot + 1, "frontier");  // a free slot
    }
    list(cache, kEmpty).push_back(slab);
    views_[kEmpty].put(cache, page, 0, "p" + std::to_string(page));
    return slab;
  }

  std::vector<int> sizes_;
  int page_size_;
  Tracer* t_;
  std::vector<TracedBuckets> views_;  // full, partial and empty slabs
  TracedGrid pages_;
  std::vector<std::array<std::vector<Slab*>, 3>> lists_;  // cache -> list -> slabs, as on screen
  std::vector<int> owner_;                                // the cache that owns each page, -1 if it is free
  std::vector<std::unique_ptr<Slab>> slabs_;
  std::map<std::string, Place> where_;  // object -> its slab, slot and cache
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Free slot");
  t.legend("done", "In use");
  SlabAllocator allocator(input["sizes"].as_int_vector(), static_cast<int>(input["page_size"].as_int()),
                          static_cast<int>(input["pages"].as_int()), t);
  for (const Json& op : input["ops"].as_array()) {
    const std::string& kind = op[0].as_string();
    if (kind == "alloc") {
      allocator.alloc(op[1].as_string(), static_cast<int>(op[2].as_int()));
    } else if (kind == "free") {
      allocator.free(op[1].as_string());
    } else {
      allocator.reclaim();
    }
  }
}

ALGOVIZ_TOPIC("systems/slab-allocator", run)

}  // namespace
