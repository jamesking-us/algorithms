// Linear sieve (Euler's sieve): find every prime up to n, crossing out each composite exactly once.
//
// Every composite c is p·i for exactly one pair in which p is the smallest prime factor of c. The sieve
// visits each i in turn and crosses out p·i for the primes p found so far, stopping at the first p that
// divides i: beyond it, p·i would have a smaller prime factor than p, and some other i will cross it out.
// Each number's smallest prime factor is recorded on the way.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the primes up to n. Both tables show 1..n in reading order, with 1 left blank; factors
// receives the smallest prime factor of every number, and primes fills from the left.
std::vector<int> linear_sieve(TracedGrid& numbers, TracedGrid& factors, TracedArray& primes, Tracer& t, int n) {
  std::vector<int> smallest(static_cast<std::size_t>(n) + 1, 0);  // 0: not crossed out yet
  int found = 0;
  int crossings = 0;
  for (int i = 2; i <= n; i++) {
    if (smallest[i] == 0) {  // nothing crossed i out: it is prime
      smallest[i] = i;
      numbers.mark_cell(i - 1, "done");
      factors.set_cell(i - 1, i);
      primes.set(found, i);
      found++;
    }
    numbers.mark_cell(i - 1, "active");
    int stopped_at = -1;
    for (int k = 0; k < found; k++) {
      const int p = primes.get(k);
      if (p * i > n) {
        break;  // every later product is larger still
      }
      smallest[p * i] = p;  // p is no larger than the smallest prime factor of i, so it is that of p·i
      crossings++;
      numbers.mark_cell(p * i - 1, "rejected");
      factors.set_cell(p * i - 1, p);
      if (i % p == 0) {
        stopped_at = k;
        primes.mark(k, "pivot");
        break;  // a larger prime q would give q·i, whose smallest factor is p, not q
      }
    }
    if (stopped_at >= 0) {
      primes.mark(stopped_at, "idle");
    }
    numbers.mark_cell(i - 1, smallest[i] == i ? "done" : "rejected");
  }
  t.note(std::to_string(found) + " primes, and " + std::to_string(crossings) + " crossings for the " +
         std::to_string(n - 1 - found) + " composites: each crossed out once");
  std::vector<int> result;
  for (int k = 0; k < found; k++) {
    result.push_back(primes.peek(k));
  }
  return result;
}

// For comparison: run the sieve of Eratosthenes, counting in times how often each number is crossed out.
int eratosthenes_crossings(TracedGrid& times, Tracer& t, int n) {
  std::vector<int> crossed(static_cast<std::size_t>(n) + 1, 0);
  int total = 0;
  for (int p = 2; p <= n; p++) {
    if (crossed[p] > 0) {
      continue;
    }
    t.set("p", p);
    for (int multiple = p * p; multiple <= n; multiple += p) {  // every prime crosses out all its multiples
      crossed[multiple]++;
      total++;
      times.set_cell(multiple - 1, crossed[multiple]);
      if (crossed[multiple] > 1) {
        times.mark_cell(multiple - 1, "frontier");  // crossed out again
      }
    }
  }
  t.note("Eratosthenes crosses out " + std::to_string(total) +
         " times: numbers with several prime factors are hit once by each");
  return total;
}

// How many primes there are up to n, so that the primes array has a slot for each.
int prime_count(int n) {
  std::vector<bool> composite(static_cast<std::size_t>(n) + 1, false);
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
Json layout(int n, int columns) {
  Json::Array rows;
  for (int start = 1; start <= n; start += columns) {
    Json::Array row;
    for (int value = start; value < start + columns; value++) {
      if (value > 1 && value <= n) {
        row.emplace_back(value);
      } else {
        row.emplace_back(nullptr);  // 1, and the cells after n, are left blank
      }
    }
    rows.push_back(Json(row));
  }
  return Json(rows);
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Divides i");
  const int n = static_cast<int>(input["n"].as_int());
  const int columns = static_cast<int>(input["columns"].as_int());
  TracedGrid numbers = t.grid("numbers", Json(Json::Object{{"values", layout(n, columns)}}));
  std::vector<std::string> row_labels;
  for (int r = 0; r < (n + columns - 1) / columns; r++) {
    row_labels.push_back(std::to_string(r * columns));
  }
  std::vector<std::string> col_labels;
  for (int c = 0; c < columns; c++) {
    col_labels.push_back(std::to_string(c + 1));  // the number in a cell is its row label plus its column label
  }
  TracedGrid factors = t.table("smallest factor", row_labels, col_labels);
  TracedArray primes = t.array("primes", std::vector<int>(static_cast<std::size_t>(prime_count(n)), 0));
  primes.extent(0, primes.size());
  linear_sieve(numbers, factors, primes, t, n);
  if (input.contains("compare") && input["compare"].as_bool()) {
    t.legend("frontier", "Crossed again");
    TracedGrid times = t.table("Eratosthenes crossings", row_labels, col_labels);
    eratosthenes_crossings(times, t, n);
  }
}

ALGOVIZ_TOPIC("mathematics/linear-sieve", run)

}  // namespace
