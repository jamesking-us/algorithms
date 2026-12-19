// MapReduce, counting words. Each map task reads one split of the input and emits a pair (word, 1)
// for every word; a combiner, if used, adds up the pairs of one task before they leave it. A partition
// function, hash(word) mod R, sends every pair for a word to the same one of R reducers. Each reducer
// sorts the pairs it received by word, so equal words sit together, and adds up each word's counts. The
// job ends when the slowest reducer does. Near the end of the map phase the master starts a backup copy
// of a task that is still running, and takes whichever copy finishes first.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "algoviz/topic.h"

enum { INPUT = 0, PER_ITEM = 1, START = 2, FINISH = 3 };  // the columns of the tasks table

typedef struct {
  const char *first;
  int second;
} Pair;
typedef AV_VEC(Pair) Pairs;

// The 32-bit FNV-1a hash of an ASCII string.
static uint32_t fnv1a(const char *text) {
  uint32_t h = 2166136261u;
  for (const char *p = text; *p != '\0'; p++) {
    h ^= (uint32_t)(unsigned char)*p;
    h *= 16777619u;
  }
  return h;
}

static int partition(const char *word, int reducers) { return (int)(fnv1a(word) % (uint32_t)reducers); }

static AvStrs split_words(const char *document) {
  AvStrs words = {0};
  const char *start = document;
  while (true) {
    const char *space = strchr(start, ' ');
    if (space == NULL) {
      av_push(&words, av_format("%s", start));
      return words;
    }
    av_push(&words, av_format("%.*s", (int)(space - start), start));
    start = space + 1;
  }
}

static const char **bucket_labels(int reducers) {
  const char **out = AV_NEW(const char *, reducers > 0 ? reducers : 1);
  for (int r = 0; r < reducers; r++) out[r] = av_format("reducer %d", r);
  return out;
}

static const char **task_labels(int maps, int reducers) {
  const char **out = AV_NEW(const char *, maps + reducers > 0 ? maps + reducers : 1);
  for (int m = 0; m < maps; m++) out[m] = av_format("M%d", m + 1);
  for (int r = 0; r < reducers; r++) out[maps + r] = av_format("R%d", r);
  return out;
}

typedef struct {
  AvTracer *t;
  const char *const *documents;
  int maps;
  AvText *split;
  AvBuckets *shuffle;
  Pairs *received;  // each bucket's pairs
  AvGrid *tasks;
  AvGrid *counts;
  Pairs output;
} Job;

static Job *new_job(const char *const *documents, int ndocuments, int reducers, AvTracer *t) {
  Job *job = AV_NEW(Job, 1);
  job->t = t;
  job->documents = documents;
  job->maps = ndocuments;
  job->split = av_text(t, "split", "");
  job->shuffle = av_labelled_buckets(t, "shuffle", reducers, bucket_labels(reducers));
  job->received = AV_NEW(Pairs, reducers > 0 ? reducers : 1);
  static const char *const task_cols[] = {"input", "per item", "start", "finish"};
  job->tasks = av_table(t, "tasks", task_labels(job->maps, reducers), job->maps + reducers, task_cols, 4);
  static const char *const no_rows[] = {""};
  static const char *const count_cols[] = {"reducer", "count"};
  job->counts = av_table(t, "counts", no_rows, 0, count_cols, 2);
  return job;
}

static int received(const Job *job, int r) { return job->received[r].len; }

// Send a pair to the reducer its word belongs to. Its entry is keyed by the map task.
static void emit(Job *job, int m, const char *word, int count) {
  const int r = partition(word, av_buckets_count(job->shuffle));
  av_buckets_put_value_label(job->shuffle, r, m + 1, count, word);
  av_push(&job->received[r], ((Pair){word, count}));
}

// Read one split and emit its pairs. Return how many pairs left the task.
static int map_task(Job *job, int m, bool combiner) {
  const char *document = job->documents[m];
  av_text_clear(job->split);
  av_text_append(job->split, document);
  AvStrs words = split_words(document);
  AvStrs local_words = {0};  // with a combiner: each word once, in order of first appearance
  AvInts local_counts = {0};
  int start = 0;
  for (int w = 0; w < words.len; w++) {
    const char *word = words.items[w];
    const int length = (int)strlen(word);
    av_text_range(job->split, "word", start, start + length - 1);
    start += length + 1;
    if (!combiner) {
      emit(job, m, word, 1);
      continue;
    }
    int found = -1;
    for (int k = 0; k < local_words.len; k++) {
      if (strcmp(local_words.items[k], word) == 0) {
        found = k;
        break;
      }
    }
    if (found >= 0) {
      local_counts.items[found]++;
    } else {
      av_push(&local_words, word);
      av_push(&local_counts, 1);
    }
  }
  av_text_range(job->split, "word", 1, 0);
  if (!combiner) return words.len;
  for (int k = 0; k < local_words.len; k++) emit(job, m, local_words.items[k], local_counts.items[k]);
  return local_words.len;
}

// Each map task runs on its own worker for words[m] * speeds[m] ticks. With backup tasks, once only
// one task is still running, the worker that finished first runs a second copy of it. Return the time
// the map phase ends.
static int schedule_maps(Job *job, const int *words, const int *speeds, bool backup) {
  const int maps = job->maps;
  int *finish = AV_NEW(int, maps > 0 ? maps : 1);
  for (int m = 0; m < maps; m++) finish[m] = words[m] * speeds[m];
  for (int m = 0; m < maps; m++) av_grid_set(job->tasks, m, FINISH, finish[m]);
  if (maps == 0) av_fail("no map tasks");
  int end = finish[0];
  for (int m = 1; m < maps; m++) {
    if (end < finish[m]) end = finish[m];
  }
  if (!backup || maps < 2) return end;
  int last = 0;
  while (finish[last] != end) last++;
  int launch = 0;  // when every task but the last has finished
  int idle = 0;    // the worker that has been idle longest
  for (int m = 0; m < maps; m++) {
    if (m != last && launch < finish[m]) launch = finish[m];
    if (finish[m] < finish[idle]) idle = m;
  }
  const int copy = launch + words[last] * speeds[idle];
  const int row = av_grid_add_row(job->tasks, av_format("backup of M%d", last + 1));
  av_grid_set(job->tasks, row, INPUT, words[last]);
  av_grid_set(job->tasks, row, PER_ITEM, speeds[idle]);
  av_grid_set(job->tasks, row, START, launch);
  av_grid_set(job->tasks, row, FINISH, copy);
  if (copy < end) {
    av_grid_mark(job->tasks, last, FINISH, "rejected");
    av_grid_mark(job->tasks, row, FINISH, "done");
    av_notef(job->t,
             "At tick %d only M%d is still running: a backup copy on the worker that ran M%d finishes at %d, before "
             "the original would at %d, so the original is killed",
             launch, last + 1, idle + 1, copy, end);
    return copy;
  }
  av_grid_mark(job->tasks, row, FINISH, "rejected");
  av_notef(job->t, "The backup copy of M%d would finish at %d, no sooner than the original: it is wasted work",
           last + 1, copy);
  return end;
}

// Sort reducer r's pairs by word and add up each word's counts, one tick per pair. Return when the
// reducer finishes.
static int reduce(Job *job, int r, int start) {
  const Pairs *pairs = &job->received[r];
  const int n = pairs->len;
  const int row = job->maps + r;
  av_buckets_probe(job->shuffle, r);
  av_grid_set(job->tasks, row, START, start);
  av_grid_set(job->tasks, row, FINISH, start + n);
  int *order = AV_NEW(int, n > 0 ? n : 1);
  for (int i = 0; i < n; i++) order[i] = i;
#define WORD_AT(k) (pairs->items[order[(k)]].first)
  for (int i = 1; i < n; i++) {  // insertion sort by word: stable, so equal words keep their order
    int j = i;
    while (j > 0 && strcmp(WORD_AT(j - 1), WORD_AT(j)) > 0) {
      const int swap = order[j - 1];
      order[j - 1] = order[j];
      order[j] = swap;
      j--;
    }
  }
  int k = 0;
  while (k < n) {
    const char *word = WORD_AT(k);
    int total = 0;
    while (k < n && strcmp(WORD_AT(k), word) == 0) {
      const int i = order[k];
      av_buckets_key(job->shuffle, r, i);
      total += pairs->items[i].second;
      k++;
    }
    const int out = av_grid_add_row(job->counts, word);
    av_grid_set(job->counts, out, 0, r);
    av_grid_set(job->counts, out, 1, total);
    av_push(&job->output, ((Pair){word, total}));
  }
#undef WORD_AT
  av_buckets_mark(job->shuffle, r, "done");
  return start + n;
}

// Count the words of the documents. Return (word, count) for every word, reducer by reducer, each
// reducer's words in sorted order.
static Pairs mapreduce(const char *const *documents, int ndocuments, int reducers, bool combiner, const int *speeds,
                       bool backup, AvTracer *t) {
  Job *job = new_job(documents, ndocuments, reducers, t);
  int *words = AV_NEW(int, ndocuments > 0 ? ndocuments : 1);
  int all_words = 0;
  for (int d = 0; d < ndocuments; d++) {
    words[d] = split_words(documents[d]).len;
    all_words += words[d];
  }
  int shuffled = 0;
  for (int m = 0; m < job->maps; m++) {
    av_set(t, "task", av_str(av_format("M%d", m + 1)));
    av_grid_set(job->tasks, m, INPUT, words[m]);
    av_grid_set(job->tasks, m, PER_ITEM, speeds[m]);
    av_grid_set(job->tasks, m, START, 0);
    shuffled += map_task(job, m, combiner);
    av_set(t, "pairs shuffled", av_int(shuffled));
  }
  av_set(t, "task", av_null());
  if (combiner) {
    av_notef(t, "With the combiner %d pairs cross the network; without it there would be %d", shuffled, all_words);
  }
  const int map_end = schedule_maps(job, words, speeds, backup);
  av_set(t, "map phase ends", av_int(map_end));
  int heaviest = 0;
  for (int r = 0; r < reducers; r++) {
    av_grid_set(job->tasks, job->maps + r, INPUT, received(job, r));
    av_grid_set(job->tasks, job->maps + r, PER_ITEM, 1);
    if (received(job, r) > received(job, heaviest)) heaviest = r;
  }
  if (2 * received(job, heaviest) * reducers > 3 * shuffled) {  // more than half as much again as its fair share
    av_notef(t, "Reducer %d receives %d of the %d pairs: the job must wait for it", heaviest,
             received(job, heaviest), shuffled);
  }
  int job_end = map_end;
  for (int r = 0; r < reducers; r++) {
    const int end = reduce(job, r, map_end);
    if (job_end < end) job_end = end;
  }
  av_set(t, "job ends", av_int(job_end));
  return job->output;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Reduced");
  av_legend(t, "rejected", "Killed");
  const AvJson *documents = av_get(input, "documents");
  const AvJson *speeds = av_get(input, "speeds");
  if (av_len(speeds) < av_len(documents)) av_fail("fewer speeds than documents");
  mapreduce(av_as_strs(documents), av_len(documents), (int)av_get_int(input, "reducers"),
            av_get_bool(input, "combiner"), av_as_ints(speeds), av_get_bool(input, "backup"), t);
}

ALGOVIZ_TOPIC("systems/mapreduce", run);
