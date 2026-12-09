// External merge sort: sort data that does not fit in memory by sorting memory-sized chunks, then merging them.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The first and last position of a sorted run on a disk.
struct Run {
  int first;
  int last;
};

// What a run is called on screen: "1st run" is the leftmost on its disk.
std::string run_name(int index) {
  static const char* const suffixes[] = {"st", "nd", "rd"};
  return std::to_string(index + 1) + (index < 3 ? suffixes[index] : "th") + " run";
}

// Sort a[0..n-1] in memory. Any in-memory sort will do here.
void insertion_sort(TracedArray& a, int n) {
  for (int i = 1; i < n; ++i) {
    int j = i;
    while (j > 0 && a.less(j, j - 1)) {
      a.swap(j - 1, j);
      --j;
    }
  }
}

// The data is on a disk and only `memory_size` values fit in memory at once.
//
// A merge takes up to `fan_in` runs at a time. It keeps the front value of each in memory and
// uses the slots that are left as an output buffer, so it needs 2 <= fan_in < memory_size.
class ExternalMergeSort {
 public:
  // The data starts on disk A. Each merge pass reads one disk and writes the other.
  ExternalMergeSort(Tracer& t, const std::vector<int>& values, int memory_size, int fan_in)
      : t_(&t),
        n_(static_cast<int>(values.size())),
        disk_a_(t.array("disk A", values)),
        disk_b_(t.array("disk B", std::vector<int>(values.size(), 0))),
        memory_(t.array("memory", std::vector<int>(static_cast<std::size_t>(memory_size), 0))),
        memory_size_(memory_size),
        fan_in_(fan_in) {
    disk_b_.extent(0, n_);
    memory_.extent(0, memory_size);
  }

  // Sort the data and return which disk it ends up on: 0 for A, 1 for B.
  int sort() {
    std::vector<Run> runs = make_runs();
    int source = 0;
    while (runs.size() > 1) {
      runs = merge_pass(source, runs);
      source = 1 - source;
    }
    TracedArray& result = disk(source);
    if (n_ > 0) {
      result.range(run_name(0), 0, -1);
    }
    for (int i = 0; i < n_; ++i) {
      result.mark(i, "done");
    }
    return source;
  }

 private:
  TracedArray& disk(int which) { return which == 0 ? disk_a_ : disk_b_; }

  // Pass 1: read a memory-load at a time, sort it in memory and write it back as a run.
  std::vector<Run> make_runs() {
    start_pass("read the input one memory-load at a time, sort it, and write it back as a run");
    std::vector<Run> runs;
    for (int lo = 0; lo < n_; lo += memory_size_) {
      int hi = std::min(lo + memory_size_, n_) - 1;
      disk_a_.range("chunk", lo, hi);
      for (int i = lo; i <= hi; ++i) {
        memory_.set(i - lo, disk_a_.get(i));
      }
      reads_ += hi - lo + 1;
      show_io();
      insertion_sort(memory_, hi - lo + 1);
      for (int i = lo; i <= hi; ++i) {
        disk_a_.set(i, memory_.peek(i - lo));
      }
      writes_ += hi - lo + 1;
      show_io();
      memory_.extent(0, memory_size_);
      disk_a_.range(run_name(static_cast<int>(runs.size())), lo, hi);
      runs.push_back({lo, hi});
    }
    if (n_ > 0) {
      disk_a_.range("chunk", 0, -1);
    }
    return runs;
  }

  // Merge the runs on one disk, fan_in at a time, into longer runs on the other. Return the new runs.
  std::vector<Run> merge_pass(int source, const std::vector<Run>& runs) {
    start_pass("merge the runs " + std::to_string(fan_in_) + " at a time onto " +
               (source == 0 ? "disk B" : "disk A"));
    TracedArray& target = disk(1 - source);
    std::vector<Run> merged;
    int total = static_cast<int>(runs.size());
    for (int first = 0; first < total; first += fan_in_) {
      int count = std::min(fan_in_, total - first);
      merged.push_back(merge(disk(source), runs, first, count, target, static_cast<int>(merged.size())));
    }
    disk(source).extent(0, n_);  // the old runs are no longer needed: their space is free again
    return merged;
  }

  // Merge runs[first .. first+count-1] of the source into one run at the same positions of the target.
  Run merge(TracedArray& source, const std::vector<Run>& runs, int first, int count, TracedArray& target,
            int index) {
    int start = runs[first].first;
    int end = runs[first + count - 1].last;
    int capacity = memory_size_ - count;  // the output buffer is whatever the run fronts leave free
    target.range(run_name(index), start, end);  // where the merged run will be
    memory_.range("fronts", 0, count - 1);
    memory_.range("output buffer", count, memory_size_ - 1);
    std::vector<int> next_unread;
    for (int r = 0; r < count; ++r) {
      next_unread.push_back(runs[first + r].first);
    }
    for (int r = 0; r < count; ++r) {  // slot r of memory holds the front value of the r-th of these runs
      read_front(source, r, first + r, next_unread[r], runs[first + r].last);
      ++next_unread[r];
    }
    std::vector<int> live;  // the runs that still have a front value in memory
    for (int r = 0; r < count; ++r) {
      live.push_back(r);
    }
    int written = start;  // where on the target the next value goes
    int buffered = 0;
    while (!live.empty()) {
      int best = live[0];
      for (std::size_t k = 1; k < live.size(); ++k) {
        if (memory_.less(live[k], best)) {  // strictly smaller, so equal values leave in the order of their runs
          best = live[k];
        }
      }
      memory_.set(count + buffered, memory_.peek(best));
      ++buffered;
      if (next_unread[best] <= runs[first + best].last) {
        read_front(source, best, first + best, next_unread[best], runs[first + best].last);
        ++next_unread[best];
      } else {
        memory_.mark(best, "rejected");  // this run is used up
        live.erase(std::find(live.begin(), live.end(), best));
      }
      if (buffered == capacity || live.empty()) {  // the buffer is full, or nothing more is coming: write it out
        for (int i = 0; i < buffered; ++i) {
          target.set(written + i, memory_.peek(count + i));
        }
        memory_.extent(count, memory_size_);
        writes_ += buffered;
        show_io();
        written += buffered;
        buffered = 0;
      }
    }
    for (int r = 0; r < count; ++r) {
      memory_.mark(r, "idle");
    }
    memory_.range("fronts", 0, -1);
    memory_.range("output buffer", 0, -1);
    memory_.extent(0, memory_size_);
    return {start, end};
  }

  // Read the value at `position` of a run into its slot in memory. The run now starts one further on.
  void read_front(TracedArray& source, int slot, int run, int position, int last) {
    memory_.set(slot, source.get(position));
    ++reads_;
    source.range(run_name(run), position + 1, last);
  }

  void start_pass(const std::string& what) {
    ++passes_;
    t_->set("passes", passes_);
    t_->note("Pass " + std::to_string(passes_) + ": " + what);
  }

  void show_io() {
    t_->set("disk I/O", std::to_string(reads_) + " read, " + std::to_string(writes_) + " written");
  }

  Tracer* t_;
  int n_;
  TracedArray disk_a_;
  TracedArray disk_b_;
  TracedArray memory_;
  int memory_size_;
  int fan_in_;
  int passes_ = 0;
  int reads_ = 0;   // values read from a disk
  int writes_ = 0;  // values written to a disk
};

void run(const Json& input, Tracer& t) {
  ExternalMergeSort sorter(t, input["values"].as_int_vector(), static_cast<int>(input["memory"].as_int()),
                           static_cast<int>(input["fan_in"].as_int()));
  sorter.sort();
}

ALGOVIZ_TOPIC("sorting/external-merge-sort", run)

}  // namespace
