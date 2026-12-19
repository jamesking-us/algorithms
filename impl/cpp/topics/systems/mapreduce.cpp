// MapReduce, counting words. Each map task reads one split of the input and emits a pair (word, 1)
// for every word; a combiner, if used, adds up the pairs of one task before they leave it. A partition
// function, hash(word) mod R, sends every pair for a word to the same one of R reducers. Each reducer
// sorts the pairs it received by word, so equal words sit together, and adds up each word's counts. The
// job ends when the slowest reducer does. Near the end of the map phase the master starts a backup copy
// of a task that is still running, and takes whichever copy finishes first.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int INPUT = 0, PER_ITEM = 1, START = 2, FINISH = 3;  // the columns of the tasks table

// The 32-bit FNV-1a hash of an ASCII string.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (char ch : text) {
    h ^= static_cast<std::uint32_t>(static_cast<unsigned char>(ch));
    h *= 16777619u;
  }
  return h;
}

int partition(const std::string& word, int reducers) {
  return static_cast<int>(fnv1a(word) % static_cast<std::uint32_t>(reducers));
}

std::vector<std::string> split_words(const std::string& document) {
  std::vector<std::string> words;
  std::size_t start = 0;
  while (true) {
    std::size_t space = document.find(' ', start);
    if (space == std::string::npos) {
      words.push_back(document.substr(start));
      return words;
    }
    words.push_back(document.substr(start, space - start));
    start = space + 1;
  }
}

std::vector<std::string> bucket_labels(int reducers) {
  std::vector<std::string> out;
  for (int r = 0; r < reducers; r++) out.push_back("reducer " + std::to_string(r));
  return out;
}

std::vector<std::string> task_labels(int maps, int reducers) {
  std::vector<std::string> out;
  for (int m = 0; m < maps; m++) out.push_back("M" + std::to_string(m + 1));
  for (int r = 0; r < reducers; r++) out.push_back("R" + std::to_string(r));
  return out;
}

class Job {
 public:
  Job(const std::vector<std::string>& documents, int reducers, Tracer& t)
      : t_(t),
        documents_(documents),
        maps_(static_cast<int>(documents.size())),
        split_(t.text("split", "")),
        shuffle_(t.buckets("shuffle", reducers, bucket_labels(reducers))),
        received_(static_cast<std::size_t>(reducers)),
        tasks_(t.table("tasks", task_labels(maps_, reducers), {"input", "per item", "start", "finish"})),
        counts_(t.table("counts", std::vector<std::string>{}, {"reducer", "count"})) {}

  int maps() const { return maps_; }
  TracedGrid& tasks() { return tasks_; }
  int received(int r) const { return static_cast<int>(received_[static_cast<std::size_t>(r)].size()); }
  const std::vector<std::pair<std::string, int>>& output() const { return output_; }

  // Read one split and emit its pairs. Return how many pairs left the task.
  int map_task(int m, bool combiner) {
    const std::string& document = documents_[static_cast<std::size_t>(m)];
    split_.clear();
    split_.append(document);
    std::vector<std::string> words = split_words(document);
    std::vector<std::string> local_words;  // with a combiner: each word once, in order of first appearance
    std::vector<int> local_counts;
    int start = 0;
    for (const std::string& word : words) {
      int length = static_cast<int>(word.size());
      split_.range("word", start, start + length - 1);
      start += length + 1;
      if (!combiner) {
        emit(m, word, 1);
        continue;
      }
      auto found = std::find(local_words.begin(), local_words.end(), word);
      if (found != local_words.end()) {
        local_counts[static_cast<std::size_t>(found - local_words.begin())]++;
      } else {
        local_words.push_back(word);
        local_counts.push_back(1);
      }
    }
    split_.range("word", 1, 0);
    if (!combiner) return static_cast<int>(words.size());
    for (std::size_t k = 0; k < local_words.size(); k++) emit(m, local_words[k], local_counts[k]);
    return static_cast<int>(local_words.size());
  }

  // Each map task runs on its own worker for words[m] * speeds[m] ticks. With backup tasks, once only
  // one task is still running, the worker that finished first runs a second copy of it. Return the time
  // the map phase ends.
  int schedule_maps(const std::vector<int>& words, const std::vector<int>& speeds, bool backup) {
    std::vector<int> finish;
    for (int m = 0; m < maps_; m++) finish.push_back(words[static_cast<std::size_t>(m)] * speeds[static_cast<std::size_t>(m)]);
    for (int m = 0; m < maps_; m++) tasks_.set(m, FINISH, finish[static_cast<std::size_t>(m)]);
    int end = *std::max_element(finish.begin(), finish.end());
    if (!backup || maps_ < 2) return end;
    int last = static_cast<int>(std::find(finish.begin(), finish.end(), end) - finish.begin());
    int launch = 0;  // when every task but the last has finished
    int idle = 0;    // the worker that has been idle longest
    for (int m = 0; m < maps_; m++) {
      std::size_t k = static_cast<std::size_t>(m);
      if (m != last) launch = std::max(launch, finish[k]);
      if (finish[k] < finish[static_cast<std::size_t>(idle)]) idle = m;
    }
    int copy = launch + words[static_cast<std::size_t>(last)] * speeds[static_cast<std::size_t>(idle)];
    int row = tasks_.add_row("backup of M" + std::to_string(last + 1));
    tasks_.set(row, INPUT, words[static_cast<std::size_t>(last)]);
    tasks_.set(row, PER_ITEM, speeds[static_cast<std::size_t>(idle)]);
    tasks_.set(row, START, launch);
    tasks_.set(row, FINISH, copy);
    if (copy < end) {
      tasks_.mark(last, FINISH, "rejected");
      tasks_.mark(row, FINISH, "done");
      t_.note("At tick " + std::to_string(launch) + " only M" + std::to_string(last + 1) +
              " is still running: a backup copy on the worker that ran M" + std::to_string(idle + 1) +
              " finishes at " + std::to_string(copy) + ", before the original would at " + std::to_string(end) +
              ", so the original is killed");
      return copy;
    }
    tasks_.mark(row, FINISH, "rejected");
    t_.note("The backup copy of M" + std::to_string(last + 1) + " would finish at " + std::to_string(copy) +
            ", no sooner than the original: it is wasted work");
    return end;
  }

  // Sort reducer r's pairs by word and add up each word's counts, one tick per pair. Return when the
  // reducer finishes.
  int reduce(int r, int start) {
    const auto& pairs = received_[static_cast<std::size_t>(r)];
    int n = static_cast<int>(pairs.size());
    int row = maps_ + r;
    shuffle_.probe(r);
    tasks_.set(row, START, start);
    tasks_.set(row, FINISH, start + n);
    std::vector<int> order;
    for (int i = 0; i < n; i++) order.push_back(i);
    auto word_at = [&](int k) -> const std::string& { return pairs[static_cast<std::size_t>(order[static_cast<std::size_t>(k)])].first; };
    for (int i = 1; i < n; i++) {  // insertion sort by word: stable, so equal words keep their order
      int j = i;
      while (j > 0 && word_at(j - 1) > word_at(j)) {
        std::swap(order[static_cast<std::size_t>(j - 1)], order[static_cast<std::size_t>(j)]);
        j--;
      }
    }
    int k = 0;
    while (k < n) {
      std::string word = word_at(k);
      int total = 0;
      while (k < n && word_at(k) == word) {
        int i = order[static_cast<std::size_t>(k)];
        shuffle_.key(r, i);
        total += pairs[static_cast<std::size_t>(i)].second;
        k++;
      }
      int out = counts_.add_row(word);
      counts_.set(out, 0, r);
      counts_.set(out, 1, total);
      output_.emplace_back(word, total);
    }
    shuffle_.mark(r, "done");
    return start + n;
  }

 private:
  // Send a pair to the reducer its word belongs to. Its entry is keyed by the map task.
  void emit(int m, const std::string& word, int count) {
    int r = partition(word, shuffle_.count());
    shuffle_.put(r, m + 1, count, word);
    received_[static_cast<std::size_t>(r)].emplace_back(word, count);
  }

  Tracer& t_;
  std::vector<std::string> documents_;
  int maps_;
  TracedText split_;
  TracedBuckets shuffle_;
  std::vector<std::vector<std::pair<std::string, int>>> received_;  // each bucket's pairs
  TracedGrid tasks_;
  TracedGrid counts_;
  std::vector<std::pair<std::string, int>> output_;
};

// Count the words of the documents. Return (word, count) for every word, reducer by reducer, each
// reducer's words in sorted order.
std::vector<std::pair<std::string, int>> mapreduce(const std::vector<std::string>& documents, int reducers,
                                                   bool combiner, const std::vector<int>& speeds, bool backup,
                                                   Tracer& t) {
  Job job(documents, reducers, t);
  std::vector<int> words;
  int all_words = 0;
  for (const std::string& document : documents) {
    words.push_back(static_cast<int>(split_words(document).size()));
    all_words += words.back();
  }
  int shuffled = 0;
  for (int m = 0; m < job.maps(); m++) {
    std::size_t k = static_cast<std::size_t>(m);
    t.set("task", "M" + std::to_string(m + 1));
    job.tasks().set(m, INPUT, words[k]);
    job.tasks().set(m, PER_ITEM, speeds[k]);
    job.tasks().set(m, START, 0);
    shuffled += job.map_task(m, combiner);
    t.set("pairs shuffled", shuffled);
  }
  t.set("task", Json());
  if (combiner) {
    t.note("With the combiner " + std::to_string(shuffled) + " pairs cross the network; without it there would be " +
           std::to_string(all_words));
  }
  int map_end = job.schedule_maps(words, speeds, backup);
  t.set("map phase ends", map_end);
  int heaviest = 0;
  for (int r = 0; r < reducers; r++) {
    job.tasks().set(job.maps() + r, INPUT, job.received(r));
    job.tasks().set(job.maps() + r, PER_ITEM, 1);
    if (job.received(r) > job.received(heaviest)) heaviest = r;
  }
  if (2 * job.received(heaviest) * reducers > 3 * shuffled) {  // more than half as much again as its fair share
    t.note("Reducer " + std::to_string(heaviest) + " receives " + std::to_string(job.received(heaviest)) + " of the " +
           std::to_string(shuffled) + " pairs: the job must wait for it");
  }
  int job_end = map_end;
  for (int r = 0; r < reducers; r++) job_end = std::max(job_end, job.reduce(r, map_end));
  t.set("job ends", job_end);
  return job.output();
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Reduced");
  t.legend("rejected", "Killed");
  std::vector<std::string> documents;
  for (const Json& d : input["documents"].as_array()) documents.push_back(d.as_string());
  mapreduce(documents, static_cast<int>(input["reducers"].as_int()), input["combiner"].as_bool(),
            input["speeds"].as_int_vector(), input["backup"].as_bool(), t);
}

ALGOVIZ_TOPIC("systems/mapreduce", run)

}  // namespace
