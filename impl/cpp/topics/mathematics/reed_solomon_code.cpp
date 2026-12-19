// Reed-Solomon code over a small prime field. The k data symbols are the values of a polynomial of
// degree below k at x = 0, 1, ..., k - 1; the sender adds its values at more points, n in all. Any k
// of the n symbols fix the polynomial, so the receiver rebuilds the lost ones by Lagrange
// interpolation. All arithmetic is modulo the prime, where dividing means multiplying by an inverse.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Row { kSent, kReceived, kDecoded };                                  // rows of the symbols table
enum Column { kX, kY, kNumerator, kDenominator, kInverse, kTerm };        // columns of the interpolation table
enum class Status { kOk, kTooFew, kInconsistent };

// The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. `a` is not a multiple of p.
int inverse(int a, int p) {
  int r_old = a, r = p;
  int s_old = 1, s = 0;  // r_old = s_old * a (mod p) and r = s * a (mod p) throughout
  while (r != 0) {
    const int q = r_old / r;
    const int r_next = r_old - q * r;
    r_old = r;
    r = r_next;
    const int s_next = s_old - q * s;
    s_old = s;
    s = s_next;
  }
  return (s_old % p + p) % p;
}

bool contains(const std::vector<int>& values, int x) {
  return std::find(values.begin(), values.end(), x) != values.end();
}

std::vector<std::string> numbered(const std::string& prefix, int from, int count) {
  std::vector<std::string> labels;
  for (int i = 0; i < count; i++) labels.push_back(prefix + std::to_string(from + i));
  return labels;
}

// One block of n symbols modulo p, of which the first k are the data.
class ReedSolomon {
 public:
  ReedSolomon(int p, int k, int n, Tracer& t)
      : p_(p),
        k_(k),
        n_(n),
        t_(&t),
        symbols_(t.table("symbols", {"sent", "received", "decoded"}, numbered("x=", 0, n))),
        work_(t.table("interpolation", numbered("point ", 1, k),
                      {"x", "y", "numerator", "denominator", "inverse", "term"})) {}

  // The n symbols to send: the data, then the polynomial's values at x = k, ..., n - 1.
  std::vector<int> encode(const std::vector<int>& data) {
    for (int x = 0; x < k_; x++) {
      symbols_.set(kSent, x, data[static_cast<std::size_t>(x)]);
    }
    std::vector<int> first;
    for (int x = 0; x < k_; x++) first.push_back(x);
    use_points(kSent, first);
    for (int x = k_; x < n_; x++) {
      const int value = evaluate(x);
      symbols_.set(kSent, x, value);
    }
    std::vector<int> sent;
    for (int x = 0; x < n_; x++) sent.push_back(symbols_.value(kSent, x));
    return sent;
  }

  // Copy the block to the receiver. Erased symbols arrive as gaps; corrupted ones arrive changed, unannounced.
  void transmit(const std::vector<int>& erased, const std::vector<std::pair<int, int>>& corrupted) {
    for (int x = 0; x < n_; x++) {
      if (contains(erased, x)) {
        symbols_.set_text(kReceived, x, "?");
        symbols_.mark(kReceived, x, "frontier");
      } else {
        symbols_.set(kReceived, x, symbols_.value(kSent, x));
      }
    }
    for (const auto& [x, value] : corrupted) {
      symbols_.set(kReceived, x, value);
      symbols_.mark(kReceived, x, "target");
    }
  }

  // Rebuild the data from the symbols that arrived. The data is empty when too few symbols arrived, and not to
  // be trusted when the symbols are inconsistent.
  std::pair<Status, std::vector<int>> decode(const std::vector<int>& erased) {
    std::vector<int> survivors;
    for (int x = 0; x < n_; x++) {
      if (!contains(erased, x)) survivors.push_back(x);
    }
    const int arrived = static_cast<int>(survivors.size());
    if (arrived < k_) {
      t_->note("Only " + std::to_string(arrived) + " symbols arrived, and " + std::to_string(k_) +
               " are needed. Through " + std::to_string(arrived) + " points there are many polynomials of degree below " +
               std::to_string(k_) + ": the data cannot be recovered");
      return {Status::kTooFew, {}};
    }
    const std::vector<int> used(survivors.begin(), survivors.begin() + k_);
    const std::vector<int> spare(survivors.begin() + k_, survivors.end());
    use_points(kReceived, used);
    for (int x = 0; x < k_; x++) {
      const auto at = std::find(used.begin(), used.end(), x);
      if (at != used.end()) {
        symbols_.set(kDecoded, x, ys_[static_cast<std::size_t>(at - used.begin())]);
      } else {
        const int value = evaluate(x);
        symbols_.set(kDecoded, x, value);
        symbols_.mark(kDecoded, x, "done");
      }
    }
    // Every further symbol that arrived must lie on the same polynomial.
    bool consistent = true;
    for (int x : spare) {
      const int value = evaluate(x);
      symbols_.set(kDecoded, x, value);
      const int received = symbols_.get(kReceived, x);
      if (value == received) {
        symbols_.mark(kDecoded, x, "visited");
      } else {
        symbols_.mark(kDecoded, x, "path");
        consistent = false;
      }
    }
    std::vector<int> data;
    for (int x = 0; x < k_; x++) data.push_back(symbols_.value(kDecoded, x));
    if (!consistent) {
      t_->note("The symbols that arrived do not lie on one polynomial of degree below " + std::to_string(k_) +
               ": at least one is wrong. Finding which one takes more machinery than interpolation");
      return {Status::kInconsistent, data};
    }
    return {Status::kOk, data};
  }

 private:
  // Take the symbols of `row` at the k positions `xs` as the points that fix the polynomial.
  void use_points(int row, const std::vector<int>& xs) {
    xs_ = xs;
    ys_.clear();
    for (std::size_t j = 0; j < xs.size(); j++) {
      const int x = xs[j];
      const int y = symbols_.get(row, x);
      ys_.push_back(y);
      work_.set(static_cast<int>(j), kX, x);
      work_.set(static_cast<int>(j), kY, y);
    }
  }

  // The value at x of the one polynomial of degree below k through the k points, by Lagrange's formula:
  // the sum over the points j of y_j times the product of (x - x_m) / (x_j - x_m) over the other points m.
  int evaluate(int x) {
    const int p = p_;
    int total = 0;
    for (int j = 0; j < k_; j++) {
      int numerator = 1;
      int denominator = 1;
      for (int m = 0; m < k_; m++) {
        if (m != j) {
          numerator = numerator * ((x - xs_[static_cast<std::size_t>(m)] + p) % p) % p;
          denominator =
              denominator * ((xs_[static_cast<std::size_t>(j)] - xs_[static_cast<std::size_t>(m)] + p) % p) % p;
        }
      }
      const int inv = inverse(denominator, p);
      const int term = ys_[static_cast<std::size_t>(j)] * numerator % p * inv % p;
      work_.set(j, kNumerator, numerator);
      work_.set(j, kDenominator, denominator);
      work_.set(j, kInverse, inv);
      work_.set(j, kTerm, term);
      total = (total + term) % p;
    }
    return total;
  }

  int p_;
  int k_;
  int n_;
  Tracer* t_;
  TracedGrid symbols_;
  TracedGrid work_;
  std::vector<int> xs_;  // the k points the polynomial is being drawn through
  std::vector<int> ys_;
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Erased");
  t.legend("target", "Corrupted in transit");
  t.legend("done", "Recovered");
  t.legend("visited", "Spare symbol agrees");
  t.legend("path", "Spare symbol disagrees");
  const std::vector<int> data = input["data"].as_int_vector();
  const std::vector<int> erased = input["erased"].as_int_vector();
  std::vector<std::pair<int, int>> corrupted;
  for (const Json& pair : input["corrupted"].as_array()) {
    corrupted.emplace_back(static_cast<int>(pair[0].as_int()), static_cast<int>(pair[1].as_int()));
  }
  const int p = static_cast<int>(input["prime"].as_int());
  const int n = static_cast<int>(input["n"].as_int());
  const int k = static_cast<int>(data.size());
  ReedSolomon code(p, k, n, t);
  t.set("modulus", p);
  t.note("The " + std::to_string(k) + " data symbols are the polynomial's values at x = 0 to " + std::to_string(k - 1) +
         ". Interpolate to get its values at x = " + std::to_string(k) + " to " + std::to_string(n - 1));
  code.encode(data);
  code.transmit(erased, corrupted);
  if (static_cast<int>(erased.size()) <= n - k) {
    t.note("Draw the polynomial through the first " + std::to_string(k) + " symbols that arrived, and read off the rest");
  }
  const auto [status, decoded] = code.decode(erased);
  if (status == Status::kOk) {
    if (decoded != data) {
      t.note("Nothing disagrees, but the data is wrong: too many symbols were corrupted for the spares to notice");
    } else if (static_cast<int>(erased.size()) == n - k) {
      t.note("The data is recovered. No spare symbol is left, so a corrupted one would have gone unnoticed");
    } else {
      t.note("The data is recovered, and every spare symbol agrees with the polynomial");
    }
  }
}

ALGOVIZ_TOPIC("mathematics/reed-solomon-code", run)

}  // namespace
