// Smoothsort: heapsort over a row of Leonardo heaps; an input already in order takes only O(n).
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Leonardo numbers: L(0) = L(1) = 1, L(k) = L(k-1) + L(k-2) + 1. A heap of order k holds L(k) values.
std::vector<int> leonardo_numbers() {
  std::vector<int> l{1, 1};
  while (l.back() < (1 << 30)) {
    l.push_back(l[l.size() - 1] + l[l.size() - 2] + 1);
  }
  return l;
}

const std::vector<int> LEONARDO = leonardo_numbers();

// Let a[root] sink into its heap of order k until neither child is larger.
void sift_down(TracedArray& a, int root, int k) {
  while (k >= 2) {
    int right = root - 1;
    int left = right - LEONARDO[k - 2];
    int child = left;
    int child_order = k - 1;
    if (a.less(left, right)) {
      child = right;
      child_order = k - 2;
    }
    if (!a.less(root, child)) {
      break;
    }
    a.swap(root, child);
    root = child;
    k = child_order;
  }
}

// Heap h (root at `root`) has a new root. Move it left along the roots until the roots
// increase from left to right, then let it sink into the heap where it stops.
void rectify(TracedArray& a, const std::vector<int>& orders, int h, int root) {
  while (h > 0) {
    int previous = root - LEONARDO[orders[h]];  // the root of the heap to the left
    int k = orders[h];
    int largest = root;  // the largest of this root and its two children
    if (k >= 2) {
      int right = root - 1;
      int left = right - LEONARDO[k - 2];
      if (a.less(largest, left)) {
        largest = left;
      }
      if (a.less(largest, right)) {
        largest = right;
      }
    }
    if (!a.less(largest, previous)) {
      break;
    }
    a.swap(previous, root);
    root = previous;
    --h;
  }
  sift_down(a, root, orders[h]);
}

// The brackets under the array, one per heap, named by the heap's order: L3 holds 5 values.
class Ranges {
 public:
  // Show the heaps `orders` laid out so that the last one ends at `end`. Only changes are recorded.
  void update(TracedArray& a, const std::vector<int>& orders, int end) {
    std::vector<int> lo(LEONARDO.size(), -1);
    std::vector<int> hi(LEONARDO.size(), -1);
    int start = end + 1;
    for (auto k = orders.rbegin(); k != orders.rend(); ++k) {
      hi[*k] = start - 1;
      start -= LEONARDO[*k];
      lo[*k] = start;
    }
    for (std::size_t k = 0; k < LEONARDO.size(); ++k) {  // first remove the brackets of heaps that are gone
      if (hi_[k] >= 0 && hi[k] < 0) {
        a.range("L" + std::to_string(k), 0, -1);
      }
    }
    for (int k : orders) {  // then draw new or moved ones, left to right
      if (lo[k] != lo_[k] || hi[k] != hi_[k]) {
        a.range("L" + std::to_string(k), lo[k], hi[k]);
      }
    }
    lo_ = lo;
    hi_ = hi;
  }

 private:
  std::vector<int> lo_ = std::vector<int>(LEONARDO.size(), -1);
  std::vector<int> hi_ = std::vector<int>(LEONARDO.size(), -1);
};

void smoothsort(TracedArray& a, Tracer& t) {
  int n = a.size();
  // The array is a row of heaps, left to right, of strictly decreasing orders (except that the
  // last two may be orders 1 and 0). A heap of order k >= 2 is its root, at its right end, over a
  // heap of order k-1 (on the left) and a heap of order k-2 (just before the root).
  std::vector<int> orders;
  Ranges shown;
  t.note("Grow: add each value as a new heap, or as the root over the last two heaps");
  for (int end = 0; end < n; ++end) {
    std::size_t m = orders.size();
    if (m >= 2 && orders[m - 2] == orders[m - 1] + 1) {
      int k = orders.back();
      orders.pop_back();
      orders.back() = k + 2;  // the two last heaps and the new value make one heap
    } else if (m >= 1 && orders.back() == 1) {
      orders.push_back(0);
    } else {
      orders.push_back(1);
    }
    shown.update(a, orders, end);
    rectify(a, orders, static_cast<int>(orders.size()) - 1, end);
  }
  t.note("Shrink: the largest root is at the end; take it off and expose its two subheaps");
  for (int end = n - 1; end >= 0; --end) {
    int k = orders.back();
    orders.pop_back();
    a.mark(end, "done");
    if (k >= 2) {
      orders.push_back(k - 1);
      orders.push_back(k - 2);
      shown.update(a, orders, end - 1);
      int h = static_cast<int>(orders.size());
      rectify(a, orders, h - 2, end - 1 - LEONARDO[k - 2]);
      rectify(a, orders, h - 1, end - 1);
    } else {
      shown.update(a, orders, end - 1);
    }
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  smoothsort(a, t);
}

ALGOVIZ_TOPIC("sorting/smoothsort", run)

}  // namespace
