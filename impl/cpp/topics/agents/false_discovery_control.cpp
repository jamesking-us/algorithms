// False discovery control: a new version is compared with the old one on many metrics at once, and each
// comparison gives a p-value. Testing every one at 0.05 finds differences that are not there; Bonferroni
// divides the threshold by the number of tests and misses real ones; Benjamini-Hochberg sorts the
// p-values and compares the k-th smallest with k times the Bonferroni threshold, which bounds the share
// of false discoveries among what it declares. The pass and fail results are illustrative, made by a
// stated rule from the shared Prng, and which metrics really changed is known only because of that.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string NAMES = "ABCDEFGHIJKLMNOPQRST";
// The rows of the table.
const int REAL = 0, OLD_ONLY = 1, NEW_ONLY = 2, P_VALUE = 3, RANK = 4, PLAIN = 5, BONFERRONI = 6, HOCHBERG = 7;

struct Disagreements {
  int old_only;  // tasks only the old version passed
  int new_only;
};

// Illustrative data, not measurements: run both versions on `tasks` tasks for one metric. A task has
// a difficulty from 0 to 99, and a version passes when its skill, moved up or down by as much as
// `luck`, is above it; the new version's skill is higher by `lift`.
Disagreements disagreements(int tasks, int skill, int lift, int luck, Prng& prng) {
  int old_only = 0;
  int new_only = 0;
  for (int task = 0; task < tasks; task++) {
    const int difficulty = prng.next_int(100);
    const int luck_old = prng.next_int(2 * luck + 1) - luck;
    const int luck_new = prng.next_int(2 * luck + 1) - luck;
    const bool old_passes = skill + luck_old > difficulty;
    const bool new_passes = skill + lift + luck_new > difficulty;
    if (old_passes && !new_passes) {
      old_only++;
    } else if (new_passes && !old_passes) {
      new_only++;
    }
  }
  return {old_only, new_only};
}

// The exact two-sided sign test on the tasks where the versions disagree: if neither were better,
// each disagreement would go either way like a fair coin. The p-value is the chance that a fair coin
// splits them at least this unevenly.
double sign_test(int old_only, int new_only) {
  const int n = old_only + new_only;
  const int larger = std::max(old_only, new_only);
  double term = 1.0;
  for (int i = 0; i < n; i++) term *= 0.5;  // the chance of all n going one way
  double tail = 0.0;
  for (int j = n; j >= larger; j--) {
    tail += term;
    term = term * j / (n - j + 1);  // from "j go one way" to "j - 1 go one way"
  }
  return std::min(2.0 * tail, 1.0);
}

// The metrics in order of p-value, smallest first; of two equal ones the earlier metric first.
std::vector<int> by_p_value(const std::vector<double>& p) {
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(p.size()); i++) {
    std::size_t place = order.size();
    while (place > 0 && p[static_cast<std::size_t>(order[place - 1])] > p[static_cast<std::size_t>(i)]) place--;
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(place), i);
  }
  return order;
}

// Is p at most k times the Bonferroni threshold alpha / m? Written without the division.
bool within(double p, int k, int m, double alpha) { return p * m <= k * alpha; }

// The Benjamini-Hochberg step-up: the largest rank k whose p-value is within k times the Bonferroni
// threshold. Every metric up to that rank is declared, including any that are above their own line.
// Returns 0 when no rank qualifies.
int hochberg_cutoff(const std::vector<double>& p, const std::vector<int>& order, double alpha, TracedPlane& plane,
                    const std::vector<int>& points) {
  const int m = static_cast<int>(p.size());
  for (int k = m; k > 0; k--) {
    const std::size_t i = static_cast<std::size_t>(order[static_cast<std::size_t>(k - 1)]);
    plane.probe(points[i]);
    if (within(p[i], k, m, alpha)) return k;
  }
  return 0;
}

struct Verdicts {
  int found;   // metrics declared
  int wrong;   // of those, the ones that did not really change
  int missed;  // real changes not declared
};

// Show one method's verdicts.
Verdicts declare(TracedGrid& table, int row, const std::vector<bool>& declared, const std::vector<int>& real) {
  Verdicts v = {0, 0, 0};
  for (int i = 0; i < static_cast<int>(declared.size()); i++) {
    const std::size_t at = static_cast<std::size_t>(i);
    if (declared[at]) {
      v.found++;
      table.set_text(row, i, "yes");
      if (real[at] == 1) {
        table.mark(row, i, "done");
      } else {
        v.wrong++;
        table.mark(row, i, "target");
      }
    } else if (real[at] == 1) {
      v.missed++;
      table.set_text(row, i, "miss");
      table.mark(row, i, "frontier");
    }
  }
  return v;
}

std::string summary(const Verdicts& v) {
  return std::to_string(v.found) + " declared, " + std::to_string(v.wrong) + " false, " + std::to_string(v.missed) +
         " missed";
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Really changed");
  t.legend("done", "Declared, and real");
  t.legend("target", "Declared, but nothing changed: a false discovery");
  t.legend("frontier", "A real change that was missed");
  t.legend("visited", "Uncorrected line");
  t.legend("tree", "Bonferroni line");
  t.legend("pivot", "Benjamini-Hochberg line");
  const std::vector<int> real = input["real"].as_int_vector();
  const std::vector<int> given = input["given"].as_int_vector();
  const int m = static_cast<int>(real.size());
  const double alpha = static_cast<double>(input["alpha"].as_int()) / 100.0;
  std::vector<std::string> names;
  for (int i = 0; i < m; i++) names.push_back(std::string(1, NAMES[static_cast<std::size_t>(i)]));
  TracedGrid table = t.table("metrics",
                             {"really changed", "only old passes", "only new passes", "p-value (%)", "rank",
                              "uncorrected", "Bonferroni", "Benjamini-Hochberg"},
                             names);
  TracedPlane plane = t.plane("sorted p-values", input["plane"]);
  const double top = plane.y_max();

  // One p-value per metric.
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  std::vector<double> p;
  for (int i = 0; i < m; i++) {
    const std::size_t at = static_cast<std::size_t>(i);
    if (real[at] == 1) {
      table.set_text(REAL, i, "yes");
      table.mark(REAL, i, "path");
    }
    if (!given.empty()) {
      p.push_back(given[at] / 10000.0);
    } else {
      const Disagreements d =
          disagreements(static_cast<int>(input["tasks"].as_int()), static_cast<int>(input["skill"].as_int()),
                        real[at] == 1 ? static_cast<int>(input["lift"].as_int()) : 0,
                        static_cast<int>(input["luck"].as_int()), prng);
      table.set(OLD_ONLY, i, d.old_only);
      table.set(NEW_ONLY, i, d.new_only);
      p.push_back(sign_test(d.old_only, d.new_only));
    }
    const double percent = 100.0 * p[at];
    if (percent < 0.01) {
      table.set_text(P_VALUE, i, "<.01");
    } else if (percent < 10.0) {
      table.set_real(P_VALUE, i, static_cast<int>(percent * 100.0 + 0.5) / 100.0);  // two decimal places
    } else {
      table.set(P_VALUE, i, static_cast<int>(percent + 0.5));
    }
  }

  // Sort them, and draw each against its rank with the three lines it may be held to.
  const std::vector<int> order = by_p_value(p);
  plane.path("uncorrected line", {{0.0, 100.0 * alpha}, {m + 1.0, 100.0 * alpha}}, false, "visited");
  plane.path("Bonferroni line", {{0.0, 100.0 * alpha / m}, {m + 1.0, 100.0 * alpha / m}}, false, "tree");
  plane.path("Benjamini-Hochberg line", {{0.0, 0.0}, {static_cast<double>(m), 100.0 * alpha}}, false, "pivot");
  std::vector<int> points(static_cast<std::size_t>(m), 0);
  int above = 0;
  for (int k = 1; k <= m; k++) {
    const int i = order[static_cast<std::size_t>(k - 1)];
    const std::size_t at = static_cast<std::size_t>(i);
    table.set(RANK, i, k);
    double height = 100.0 * p[at];
    if (height > top) {
      height = top;
      above++;
    }
    points[at] = plane.add(static_cast<double>(k), height, names[at]);
    if (real[at] == 1) plane.mark(points[at], "path");
  }
  if (above > 0) {
    t.note("The " + std::to_string(above) +
           " largest p-values are above the top of the chart and sit on its upper edge");
  }

  std::vector<bool> plain;
  for (int i = 0; i < m; i++) plain.push_back(within(p[static_cast<std::size_t>(i)], m, m, alpha));
  t.set("uncorrected", summary(declare(table, PLAIN, plain, real)));

  std::vector<bool> bonferroni;
  for (int i = 0; i < m; i++) bonferroni.push_back(within(p[static_cast<std::size_t>(i)], 1, m, alpha));
  t.set("Bonferroni", summary(declare(table, BONFERRONI, bonferroni, real)));

  const int cutoff = hochberg_cutoff(p, order, alpha, plane, points);
  t.set("Benjamini-Hochberg cutoff rank", cutoff);
  std::vector<bool> hochberg(static_cast<std::size_t>(m), false);
  int rescued = 0;
  for (int k = 1; k <= cutoff; k++) {
    const std::size_t i = static_cast<std::size_t>(order[static_cast<std::size_t>(k - 1)]);
    hochberg[i] = true;
    if (!within(p[i], k, m, alpha)) rescued++;
  }
  t.set("Benjamini-Hochberg", summary(declare(table, HOCHBERG, hochberg, real)));
  if (cutoff == 0) {
    t.note("Walking down from the largest p-value, none is under the sloping line at its own rank: "
           "Benjamini-Hochberg declares nothing");
  } else if (rescued > 0) {
    t.note("The p-value at rank " + std::to_string(cutoff) +
           " is the largest one under the sloping line, so everything up to rank " + std::to_string(cutoff) +
           " is declared, including " + std::to_string(rescued) + " above the line at " +
           (rescued == 1 ? "its" : "their") + " own rank");
  } else {
    t.note("The p-value at rank " + std::to_string(cutoff) + " is the largest one under the sloping line, so the " +
           std::to_string(cutoff) + " smallest are declared");
  }
}

ALGOVIZ_TOPIC("agents/false-discovery-control", run)

}  // namespace
