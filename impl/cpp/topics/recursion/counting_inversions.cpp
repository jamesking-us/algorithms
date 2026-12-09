// Counting inversions: merge sort that also counts the pairs it finds out of order.
#include <cstdint>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Sorts an array by merge sort, adding up the inversions each merge uncovers.
class InversionCounter {
 public:
  InversionCounter(TracedArray& a, Tracer& t) : a_(a), aux_(t.array("aux", a.to_vector())), t_(t) {}

  TracedArray& aux() { return aux_; }
  std::int64_t total() const { return total_; }

  // Sort a[lo..hi], counting the inversions inside it.
  void sort(int lo, int hi) {
    t_.enter("sort", {{"lo", lo}, {"hi", hi}});
    if (lo < hi) {
      const int mid = (lo + hi) / 2;
      sort(lo, mid);
      sort(mid + 1, hi);
      merge(lo, mid, hi);
    }
    t_.exit();
  }

 private:
  // Merge the sorted runs a[lo..mid] and a[mid+1..hi], counting the pairs split between them that are out of order.
  void merge(int lo, int mid, int hi) {
    a_.range("subarray", lo, hi);
    aux_.range("left run", lo, mid);
    aux_.range("right run", mid + 1, hi);
    for (int k = lo; k <= hi; k++) {
      aux_.set(k, a_.get(k));
    }
    int i = lo;
    int j = mid + 1;
    const std::int64_t before = total_;
    for (int k = lo; k <= hi; k++) {
      if (i > mid || (j <= hi && aux_.less(j, i))) {
        if (i <= mid) {
          // The right value is smaller than every value still waiting in the left run.
          // It stood behind each of them, so each one makes an inversion with it.
          aux_.range("greater and before it", i, mid);
          total_ += mid - i + 1;
          t_.set("inversions", total_);
        }
        a_.set(k, aux_.get(j));
        j++;
      } else {
        a_.set(k, aux_.get(i));
        i++;
      }
    }
    if (total_ > before) {
      aux_.range("greater and before it", 0, -1);
    }
  }

  TracedArray& a_;
  TracedArray aux_;  // scratch space: each merge overwrites the part it uses
  Tracer& t_;
  std::int64_t total_ = 0;  // inversions found so far
};

// Sort a and return the number of pairs i < j with a[i] > a[j] it had before.
std::int64_t count_inversions(TracedArray& a, Tracer& t) {
  InversionCounter counter(a, t);
  t.set("inversions", 0);
  counter.sort(0, a.size() - 1);
  a.range("subarray", 0, -1);
  counter.aux().range("left run", 0, -1);
  counter.aux().range("right run", 0, -1);
  return counter.total();
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("values", input["values"]);
  count_inversions(a, t);
}

ALGOVIZ_TOPIC("recursion/counting-inversions", run)

}  // namespace
