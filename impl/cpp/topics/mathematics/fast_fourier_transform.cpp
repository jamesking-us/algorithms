// Fast Fourier transform: multiply two polynomials by turning each into its values at the n-th roots of 1,
// multiplying value by value, and turning the products back into coefficients.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Complex numbers, kept as real and imaginary parts and drawn as points of the complex plane.
struct Values {
  std::string name;
  std::vector<double> re;
  std::vector<double> im;
  TracedPlane plane;

  Values(const std::string& name, int extent, Tracer& t)
      : name(name),
        plane(t.plane(name, Json(Json::Object{{"x_min", -extent},
                                              {"x_max", extent},
                                              {"y_min", -extent},
                                              {"y_max", extent},
                                              {"x_label", "real"},
                                              {"y_label", "imaginary"}}))) {}

  void add(double x, double y) {
    re.push_back(x);
    im.push_back(y);
    plane.add(x, y, name + std::to_string(re.size() - 1));
  }

  int size() const { return static_cast<int>(re.size()); }

  void set(int k, double x, double y) {
    re[k] = x;
    im[k] = y;
    plane.move(k, x, y);
  }

  void swap(int i, int j) {
    const double x = re[i];
    const double y = im[i];
    set(i, re[j], im[j]);
    set(j, x, y);
  }
};

// No value of the polynomial on the unit circle is larger than the sum of its coefficients' sizes.
int size_bound(const std::vector<int>& coefficients) {
  int total = 0;
  for (int c : coefficients) total += std::abs(c);
  return total;
}

// Half the width of a plane that holds values up to the bound, with a margin.
int extent(int bound) { return bound + bound / 4 + 1; }

// A polynomial's coefficients, lowest power first, padded with zeros to n.
Values coefficients(const std::string& name, const std::vector<int>& given, int n, Tracer& t) {
  Values values(name, extent(size_bound(given)), t);
  for (int k = 0; k < n; k++) {
    values.add(k < static_cast<int>(given.size()) ? static_cast<double>(given[k]) : 0.0, 0.0);
  }
  return values;
}

// Move every element to the index whose binary digits are those of its own index, reversed.
void reorder(Values& values) {
  const int n = values.size();
  int j = 0;  // i with its bits reversed: counts upwards from the high bit instead of the low one
  for (int i = 1; i < n; i++) {
    int bit = n / 2;
    while (j >= bit) {  // this bit of j is 1: clear it and carry into the next lower bit
      j -= bit;
      bit /= 2;
    }
    j += bit;
    if (i < j) values.swap(i, j);
  }
}

// The butterfly network: a column of n nodes before the first stage and after each one, and its wires.
Json network_drawing(int n) {
  int stages = 0;
  while ((1 << stages) < n) stages++;
  Json::Array nodes;
  for (int stage = 0; stage <= stages; stage++) {
    for (int row = 0; row < n; row++) {
      const double x = stages == 0 ? 0.5 : 0.08 + 0.84 * stage / stages;
      const double y = n == 1 ? 0.5 : 0.1 + 0.8 * row / (n - 1);
      nodes.push_back(Json(Json::Object{{"label", std::to_string(row)}, {"x", x}, {"y", y}}));
    }
  }
  Json::Array edges;
  int half = 1;
  for (int stage = 0; stage < stages; stage++) {
    for (int row = 0; row < n; row++) {
      const int partner = row ^ half;  // the other end of its butterfly
      edges.push_back(Json(Json::Array{stage * n + row, (stage + 1) * n + row}));
      edges.push_back(Json(Json::Array{stage * n + partner, (stage + 1) * n + row}));
    }
    half *= 2;
  }
  return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
}

// Replace a polynomial's n coefficients by its values at the n-th roots of 1, in place. n must be a power of two.
//
// Entry k ends up holding the value at w^k, where w = cos(2π/n) + i·sin(2π/n). With invert, w turns the
// other way and every butterfly halves its results: that turns values back into coefficients.
void transform(Values& values, bool invert, Tracer& t, TracedGraph* network = nullptr) {
  const int n = values.size();
  reorder(values);
  int stage = 0;
  for (int size = 2; size <= n; size *= 2) {
    const int half = size / 2;
    for (int k = 0; k < half; k++) {
      // The k-th power of the size-th root of 1: k/size of a full turn round the unit circle.
      double angle = 2.0 * fmath::PI * k / size;
      if (invert) angle = -angle;
      const double wr = fmath::cos(angle);
      const double wi = fmath::sin(angle);
      t.set("w", std::string("e^(") + (invert ? "-" : "") + "2πi·" + std::to_string(k) + "/" +
                     std::to_string(size) + ")");
      for (int start = 0; start < n; start += size) {
        const int i = start + k;
        const int j = i + half;
        values.plane.pair(i, j);
        // i holds the value of the even-indexed half, j that of the odd-indexed half.
        const double ur = values.re[i];
        const double ui = values.im[i];
        const double vr = values.re[j] * wr - values.im[j] * wi;  // w times the value at j
        const double vi = values.re[j] * wi + values.im[j] * wr;
        if (invert) {
          values.set(i, (ur + vr) * 0.5, (ui + vi) * 0.5);
          values.set(j, (ur - vr) * 0.5, (ui - vi) * 0.5);
        } else {
          values.set(i, ur + vr, ui + vi);
          values.set(j, ur - vr, ui - vi);
        }
        if (network != nullptr) {
          for (int row : {i, j}) {
            network->mark_edge(stage * n + i, (stage + 1) * n + row, "tree");
            network->mark_edge(stage * n + j, (stage + 1) * n + row, "tree");
          }
        }
      }
    }
    stage++;
  }
  t.set("w", Json());
}

// Return the coefficients of the product of two polynomials, each given lowest power first.
TracedArray multiply(const std::vector<int>& first, const std::vector<int>& second, Tracer& t) {
  const int length = static_cast<int>(first.size() + second.size()) - 1;
  int n = 1;
  while (n < length) n *= 2;
  Values a = coefficients("a", first, n, t);
  Values b = coefficients("b", second, n, t);
  t.note("The product has " + std::to_string(length) + " coefficients, so both are padded with zeros to " +
         std::to_string(n) + ", a power of two");

  t.note("Transform a: reorder by reversed binary index, then combine pairs, stage by stage");
  transform(a, false, t);
  t.note("Transform b in the same way");
  transform(b, false, t);

  t.note("Multiply value by value: these are the values of the product at the same points");
  Values c("c", extent(size_bound(first) * size_bound(second)), t);  // no value of the product is larger
  for (int k = 0; k < n; k++) {
    c.add(a.re[k] * b.re[k] - a.im[k] * b.im[k], a.re[k] * b.im[k] + a.im[k] * b.re[k]);
  }

  t.note("Transform c back: w turns the other way, and every butterfly halves, which divides by n in the end");
  transform(c, true, t);
  t.note("Every value now lies on the real axis, up to rounding error: round each to a whole number");
  TracedArray product = t.array("product", std::vector<int>(length, 0));
  for (int k = 0; k < length; k++) {
    product.set(k, static_cast<int>(std::floor(c.re[k] + 0.5)));
  }
  return product;
}

// The decimal digits of x, the units first.
std::vector<int> digits(int x) {
  std::vector<int> result{x % 10};
  x /= 10;
  while (x > 0) {
    result.push_back(x % 10);
    x /= 10;
  }
  return result;
}

// Return x times y, multiplying their digits as the coefficients of two polynomials in 10.
std::int64_t multiply_numbers(int x, int y, Tracer& t) {
  // One more digit, a zero, so that the last carry has a place to go.
  std::vector<int> first = digits(x);
  first.push_back(0);
  TracedArray product = multiply(first, digits(y), t);
  t.note("Each coefficient is a sum of digit products. Carry the tens upwards to get the digits");
  int carry = 0;
  for (int i = 0; i < product.size(); i++) {
    const int total = product.get(i) + carry;
    product.set(i, total % 10);
    carry = total / 10;
    t.set("carry", carry);
  }
  std::int64_t result = 0;
  for (int i = product.size() - 1; i >= 0; i--) {
    result = result * 10 + product.peek(i);
  }
  t.set("product", result);
  return result;
}

void run(const Json& input, Tracer& t) {
  if (input.contains("x")) {
    const int x = static_cast<int>(input["x"].as_int());
    const int y = static_cast<int>(input["y"].as_int());
    multiply_numbers(x, y, t);
  } else if (input.contains("values")) {
    const std::vector<int> given = input["values"].as_int_vector();
    const int n = static_cast<int>(given.size());
    Values values = coefficients("a", given, n, t);
    TracedGraph network = t.graph("network", network_drawing(n));
    t.note("Each column of the network is the array after one more stage; each pair of crossing wires is a butterfly");
    transform(values, false, t, &network);
    t.note("Entry k now holds the value of the polynomial at the k-th of the " + std::to_string(n) + " roots of 1");
  } else {
    multiply(input["a"].as_int_vector(), input["b"].as_int_vector(), t);
  }
}

ALGOVIZ_TOPIC("mathematics/fast-fourier-transform", run)

}  // namespace
