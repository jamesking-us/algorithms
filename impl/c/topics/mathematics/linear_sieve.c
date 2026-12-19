// Linear sieve (Euler's sieve): find every prime up to n, crossing out each composite exactly once.
//
// Every composite c is p·i for exactly one pair in which p is the smallest prime factor of c. The sieve
// visits each i in turn and crosses out p·i for the primes p found so far, stopping at the first p that
// divides i: beyond it, p·i would have a smaller prime factor than p, and some other i will cross it out.
// Each number's smallest prime factor is recorded on the way.
#include <stdbool.h>

#include "algoviz/topic.h"

// Return the primes up to n. Both tables show 1..n in reading order, with 1 left blank; factors
// receives the smallest prime factor of every number, and primes fills from the left.
static AvInts linear_sieve(AvGrid *numbers, AvGrid *factors, AvArray *primes, AvTracer *t, int n) {
  int *smallest = AV_NEW(int, n + 1);  // 0: not crossed out yet
  int found = 0;
  int crossings = 0;
  for (int i = 2; i <= n; i++) {
    if (smallest[i] == 0) {  // nothing crossed i out: it is prime
      smallest[i] = i;
      av_grid_mark_cell(numbers, i - 1, "done");
      av_grid_set_cell(factors, i - 1, i);
      av_array_set(primes, found, i);
      found++;
    }
    av_grid_mark_cell(numbers, i - 1, "active");
    int stopped_at = -1;
    for (int k = 0; k < found; k++) {
      const int p = av_array_get(primes, k);
      if (p * i > n) {
        break;  // every later product is larger still
      }
      smallest[p * i] = p;  // p is no larger than the smallest prime factor of i, so it is that of p·i
      crossings++;
      av_grid_mark_cell(numbers, p * i - 1, "rejected");
      av_grid_set_cell(factors, p * i - 1, p);
      if (i % p == 0) {
        stopped_at = k;
        av_array_mark(primes, k, "pivot");
        break;  // a larger prime q would give q·i, whose smallest factor is p, not q
      }
    }
    if (stopped_at >= 0) {
      av_array_mark(primes, stopped_at, "idle");
    }
    av_grid_mark_cell(numbers, i - 1, smallest[i] == i ? "done" : "rejected");
  }
  av_notef(t, "%d primes, and %d crossings for the %d composites: each crossed out once", found, crossings,
           n - 1 - found);
  AvInts result = {0};
  for (int k = 0; k < found; k++) {
    av_push(&result, av_array_peek(primes, k));
  }
  return result;
}

// For comparison: run the sieve of Eratosthenes, counting in times how often each number is crossed out.
static int eratosthenes_crossings(AvGrid *times, AvTracer *t, int n) {
  int *crossed = AV_NEW(int, n + 1);
  int total = 0;
  for (int p = 2; p <= n; p++) {
    if (crossed[p] > 0) {
      continue;
    }
    av_set(t, "p", av_int(p));
    for (int multiple = p * p; multiple <= n; multiple += p) {  // every prime crosses out all its multiples
      crossed[multiple]++;
      total++;
      av_grid_set_cell(times, multiple - 1, crossed[multiple]);
      if (crossed[multiple] > 1) {
        av_grid_mark_cell(times, multiple - 1, "frontier");  // crossed out again
      }
    }
  }
  av_notef(t, "Eratosthenes crosses out %d times: numbers with several prime factors are hit once by each", total);
  return total;
}

// How many primes there are up to n, so that the primes array has a slot for each.
static int prime_count(int n) {
  bool *composite = AV_NEW(bool, n + 1);
  int count = 0;
  for (int i = 2; i <= n; i++) {
    if (!composite[i]) {
      count++;
      for (int multiple = i * i; multiple <= n; multiple += i) {
        composite[multiple] = true;
      }
    }
  }
  return count;
}

// 1..n in rows of the given width, with 1 left blank.
static AvJson *layout(int n, int columns) {
  AvJson *rows = av_json_array();
  for (int start = 1; start <= n; start += columns) {
    AvJson *row = av_json_push(rows, av_json(av_json_array()));
    for (int value = start; value < start + columns; value++) {
      if (value > 1 && value <= n) {
        av_json_push(row, av_int(value));
      } else {
        av_json_push(row, av_null());  // 1, and the cells after n, are left blank
      }
    }
  }
  return rows;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Divides i");
  const int n = (int)av_get_int(input, "n");
  const int columns = (int)av_get_int(input, "columns");
  AvJson *spec = av_json_object();
  av_json_put(spec, "values", av_json(layout(n, columns)));
  AvGrid *numbers = av_grid(t, "numbers", spec);
  AvStrs row_labels = {0};
  for (int r = 0; r < (n + columns - 1) / columns; r++) {
    av_push(&row_labels, av_format("%d", r * columns));
  }
  AvStrs col_labels = {0};
  for (int c = 0; c < columns; c++) {
    av_push(&col_labels, av_format("%d", c + 1));  // the number in a cell is its row label plus its column label
  }
  AvGrid *factors = av_table(t, "smallest factor", row_labels.items, row_labels.len, col_labels.items, col_labels.len);
  const int count = prime_count(n);
  AvArray *primes = av_array(t, "primes", AV_NEW(int, count), count);
  av_array_extent(primes, 0, av_array_size(primes));
  linear_sieve(numbers, factors, primes, t, n);
  if (av_has(input, "compare") && av_get_bool(input, "compare")) {
    av_legend(t, "frontier", "Crossed again");
    AvGrid *times =
        av_table(t, "Eratosthenes crossings", row_labels.items, row_labels.len, col_labels.items, col_labels.len);
    eratosthenes_crossings(times, t, n);
  }
}

ALGOVIZ_TOPIC("mathematics/linear-sieve", run);
