// Fast Fourier transform: multiply two polynomials by turning each into its values at the n-th roots of 1,
// multiplying value by value, and turning the products back into coefficients.
#include "algoviz/topic.h"

// Complex numbers, kept as real and imaginary parts and drawn as points of the complex plane.
typedef struct {
  const char *name;
  AvReals re;
  AvReals im;
  AvPlane *plane;
} Values;

static Values new_values(const char *name, int extent, AvTracer *t) {
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(-extent));
  av_json_put(spec, "x_max", av_int(extent));
  av_json_put(spec, "y_min", av_int(-extent));
  av_json_put(spec, "y_max", av_int(extent));
  av_json_put(spec, "x_label", av_str("real"));
  av_json_put(spec, "y_label", av_str("imaginary"));
  return (Values){.name = name, .plane = av_plane(t, name, spec)};
}

static void add_value(Values *values, double x, double y) {
  av_push(&values->re, x);
  av_push(&values->im, y);
  av_plane_add_labelled(values->plane, x, y, av_format("%s%d", values->name, values->re.len - 1), "dot");
}

static int values_size(const Values *values) { return values->re.len; }

static void set_value(Values *values, int k, double x, double y) {
  values->re.items[k] = x;
  values->im.items[k] = y;
  av_plane_move(values->plane, k, x, y);
}

static void swap_values(Values *values, int i, int j) {
  const double x = values->re.items[i];
  const double y = values->im.items[i];
  set_value(values, i, values->re.items[j], values->im.items[j]);
  set_value(values, j, x, y);
}

// No value of the polynomial on the unit circle is larger than the sum of its coefficients' sizes.
static int size_bound(const int *coefficients, int count) {
  int total = 0;
  for (int k = 0; k < count; k++) total += abs(coefficients[k]);
  return total;
}

// Half the width of a plane that holds values up to the bound, with a margin.
static int extent(int bound) { return bound + bound / 4 + 1; }

// A polynomial's coefficients, lowest power first, padded with zeros to n.
static Values coefficients(const char *name, const int *given, int count, int n, AvTracer *t) {
  Values values = new_values(name, extent(size_bound(given, count)), t);
  for (int k = 0; k < n; k++) {
    add_value(&values, k < count ? (double)given[k] : 0.0, 0.0);
  }
  return values;
}

// Move every element to the index whose binary digits are those of its own index, reversed.
static void reorder(Values *values) {
  const int n = values_size(values);
  int j = 0;  // i with its bits reversed: counts upwards from the high bit instead of the low one
  for (int i = 1; i < n; i++) {
    int bit = n / 2;
    while (j >= bit) {  // this bit of j is 1: clear it and carry into the next lower bit
      j -= bit;
      bit /= 2;
    }
    j += bit;
    if (i < j) swap_values(values, i, j);
  }
}

// The butterfly network: a column of n nodes before the first stage and after each one, and its wires.
static AvJson *network_drawing(int n) {
  int stages = 0;
  while ((1 << stages) < n) stages++;
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  for (int stage = 0; stage <= stages; stage++) {
    for (int row = 0; row < n; row++) {
      const double x = stages == 0 ? 0.5 : 0.08 + 0.84 * stage / stages;
      const double y = n == 1 ? 0.5 : 0.1 + 0.8 * row / (n - 1);
      AvJson *node = av_json_object();
      av_json_put(node, "label", av_str(av_format("%d", row)));
      av_json_put(node, "x", av_real(x));
      av_json_put(node, "y", av_real(y));
      av_json_push(nodes, av_json(node));
    }
  }
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  int half = 1;
  for (int stage = 0; stage < stages; stage++) {
    for (int row = 0; row < n; row++) {
      const int partner = row ^ half;  // the other end of its butterfly
      av_json_push(edges, av_int_list(((int[]){stage * n + row, (stage + 1) * n + row}), 2));
      av_json_push(edges, av_int_list(((int[]){stage * n + partner, (stage + 1) * n + row}), 2));
    }
    half *= 2;
  }
  return spec;
}

// Replace a polynomial's n coefficients by its values at the n-th roots of 1, in place. n must be a power of two.
//
// Entry k ends up holding the value at w^k, where w = cos(2π/n) + i·sin(2π/n). With invert, w turns the
// other way and every butterfly halves its results: that turns values back into coefficients.
static void transform(Values *values, bool invert, AvTracer *t, AvGraph *network) {
  const int n = values_size(values);
  reorder(values);
  int stage = 0;
  for (int size = 2; size <= n; size *= 2) {
    const int half = size / 2;
    for (int k = 0; k < half; k++) {
      // The k-th power of the size-th root of 1: k/size of a full turn round the unit circle.
      double angle = 2.0 * AV_PI * k / size;
      if (invert) angle = -angle;
      const double wr = av_cos(angle);
      const double wi = av_sin(angle);
      av_set(t, "w", av_str(av_format("e^(%s2πi·%d/%d)", invert ? "-" : "", k, size)));
      for (int start = 0; start < n; start += size) {
        const int i = start + k;
        const int j = i + half;
        av_plane_pair(values->plane, i, j);
        // i holds the value of the even-indexed half, j that of the odd-indexed half.
        const double ur = values->re.items[i];
        const double ui = values->im.items[i];
        const double vr = values->re.items[j] * wr - values->im.items[j] * wi;  // w times the value at j
        const double vi = values->re.items[j] * wi + values->im.items[j] * wr;
        if (invert) {
          set_value(values, i, (ur + vr) * 0.5, (ui + vi) * 0.5);
          set_value(values, j, (ur - vr) * 0.5, (ui - vi) * 0.5);
        } else {
          set_value(values, i, ur + vr, ui + vi);
          set_value(values, j, ur - vr, ui - vi);
        }
        if (network != NULL) {
          const int rows[] = {i, j};
          for (int r = 0; r < 2; r++) {
            av_graph_mark_edge(network, stage * n + i, (stage + 1) * n + rows[r], "tree");
            av_graph_mark_edge(network, stage * n + j, (stage + 1) * n + rows[r], "tree");
          }
        }
      }
    }
    stage++;
  }
  av_set(t, "w", av_null());
}

// Return the coefficients of the product of two polynomials, each given lowest power first.
static AvArray *multiply(const int *first, int first_count, const int *second, int second_count, AvTracer *t) {
  const int length = first_count + second_count - 1;
  int n = 1;
  while (n < length) n *= 2;
  Values a = coefficients("a", first, first_count, n, t);
  Values b = coefficients("b", second, second_count, n, t);
  av_notef(t, "The product has %d coefficients, so both are padded with zeros to %d, a power of two", length, n);

  av_note(t, "Transform a: reorder by reversed binary index, then combine pairs, stage by stage");
  transform(&a, false, t, NULL);
  av_note(t, "Transform b in the same way");
  transform(&b, false, t, NULL);

  av_note(t, "Multiply value by value: these are the values of the product at the same points");
  Values c = new_values("c", extent(size_bound(first, first_count) * size_bound(second, second_count)), t);  // no value of the product is larger
  for (int k = 0; k < n; k++) {
    add_value(&c, a.re.items[k] * b.re.items[k] - a.im.items[k] * b.im.items[k],
              a.re.items[k] * b.im.items[k] + a.im.items[k] * b.re.items[k]);
  }

  av_note(t, "Transform c back: w turns the other way, and every butterfly halves, which divides by n in the end");
  transform(&c, true, t, NULL);
  av_note(t, "Every value now lies on the real axis, up to rounding error: round each to a whole number");
  AvArray *product = av_array(t, "product", AV_NEW(int, length), length);
  for (int k = 0; k < length; k++) {
    av_array_set(product, k, (int)floor(c.re.items[k] + 0.5));
  }
  return product;
}

// The decimal digits of x, the units first.
static AvInts digits(int x) {
  AvInts result = {0};
  av_push(&result, x % 10);
  x /= 10;
  while (x > 0) {
    av_push(&result, x % 10);
    x /= 10;
  }
  return result;
}

// Return x times y, multiplying their digits as the coefficients of two polynomials in 10.
static int64_t multiply_numbers(int x, int y, AvTracer *t) {
  // One more digit, a zero, so that the last carry has a place to go.
  AvInts first = digits(x);
  av_push(&first, 0);
  AvInts second = digits(y);
  AvArray *product = multiply(first.items, first.len, second.items, second.len, t);
  av_note(t, "Each coefficient is a sum of digit products. Carry the tens upwards to get the digits");
  int carry = 0;
  for (int i = 0; i < av_array_size(product); i++) {
    const int total = av_array_get(product, i) + carry;
    av_array_set(product, i, total % 10);
    carry = total / 10;
    av_set(t, "carry", av_int(carry));
  }
  int64_t result = 0;
  for (int i = av_array_size(product) - 1; i >= 0; i--) {
    result = result * 10 + av_array_peek(product, i);
  }
  av_set(t, "product", av_int(result));
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  if (av_has(input, "x")) {
    const int x = (int)av_get_int(input, "x");
    const int y = (int)av_get_int(input, "y");
    multiply_numbers(x, y, t);
  } else if (av_has(input, "values")) {
    const AvJson *list = av_get(input, "values");
    const int n = av_len(list);
    Values values = coefficients("a", av_as_ints(list), n, n, t);
    AvGraph *network = av_graph(t, "network", network_drawing(n), NULL);
    av_note(t, "Each column of the network is the array after one more stage; each pair of crossing wires is a butterfly");
    transform(&values, false, t, network);
    av_notef(t, "Entry k now holds the value of the polynomial at the k-th of the %d roots of 1", n);
  } else {
    const AvJson *a = av_get(input, "a");
    const AvJson *b = av_get(input, "b");
    multiply(av_as_ints(a), av_len(a), av_as_ints(b), av_len(b), t);
  }
}

ALGOVIZ_TOPIC("mathematics/fast-fourier-transform", run);
