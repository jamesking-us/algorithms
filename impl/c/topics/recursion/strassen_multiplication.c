// Strassen multiplication: multiply two matrices with seven half-size products instead of eight.
#include "algoviz/topic.h"

// An n by n matrix, row by row.
typedef struct {
  int n;
  int *v;
} Matrix;

// The seven products, written with the quarters of the two matrices a call is given.
static const char *const PRODUCTS[7] = {
    "(A11 + A22) × (B11 + B22)",
    "(A21 + A22) × B11",
    "A11 × (B12 − B22)",
    "A22 × (B21 − B11)",
    "(A11 + A12) × B22",
    "(A21 − A11) × (B11 + B12)",
    "(A12 − A22) × (B21 + B22)",
};
// The quarters of the result, in reading order: C11, C12, C21, C22.
static const char *const QUARTERS[4] = {"M1 + M4 − M5 + M7", "M3 + M5", "M2 + M4", "M1 − M2 + M3 + M6"};

static Matrix new_matrix(int n) { return (Matrix){n, AV_NEW(int, n * n)}; }
static int *cell(const Matrix *x, int r, int c) { return &x->v[r * x->n + c]; }

static Matrix add(Matrix x, Matrix y) {
  Matrix sum = new_matrix(x.n);
  for (int r = 0; r < x.n; r++) {
    for (int c = 0; c < x.n; c++) {
      *cell(&sum, r, c) = *cell(&x, r, c) + *cell(&y, r, c);
    }
  }
  return sum;
}

static Matrix subtract(Matrix x, Matrix y) {
  Matrix difference = new_matrix(x.n);
  for (int r = 0; r < x.n; r++) {
    for (int c = 0; c < x.n; c++) {
      *cell(&difference, r, c) = *cell(&x, r, c) - *cell(&y, r, c);
    }
  }
  return difference;
}

// The quarter of x whose first cell is (top, left).
static Matrix quarter(Matrix x, int top, int left) {
  const int half = x.n / 2;
  Matrix part = new_matrix(half);
  for (int r = 0; r < half; r++) {
    for (int c = 0; c < half; c++) {
      *cell(&part, r, c) = *cell(&x, top + r, left + c);
    }
  }
  return part;
}

// Put four quarters back together.
static Matrix join(Matrix c11, Matrix c12, Matrix c21, Matrix c22) {
  const int half = c11.n;
  Matrix whole = new_matrix(2 * half);
  for (int r = 0; r < half; r++) {
    for (int c = 0; c < half; c++) {
      *cell(&whole, r, c) = *cell(&c11, r, c);
      *cell(&whole, r, half + c) = *cell(&c12, r, c);
      *cell(&whole, half + r, c) = *cell(&c21, r, c);
      *cell(&whole, half + r, half + c) = *cell(&c22, r, c);
    }
  }
  return whole;
}

// One multiplication, drawn as the tree of the calls it makes.
typedef struct {
  AvTracer *t;
  AvNodes *calls;
  int multiplications;  // how many products of two numbers have been needed
  bool explained;       // whether the note about undrawn products has been given
} Strassen;

static Matrix product(Strassen *s, int number, Matrix x, Matrix y, AvNode *parent);

// Return a times b. Both are n by n, and n is a power of two.
//
// `node` is this call's node in the tree, or NULL if the call is not drawn.
static Matrix multiply(Strassen *s, Matrix a, Matrix b, AvNode *node) {
  const int n = a.n;
  if (n == 1) {
    s->multiplications++;
    Matrix one = new_matrix(1);
    one.v[0] = a.v[0] * b.v[0];  // the base case: one multiplication of two numbers
    return one;
  }
  const int half = n / 2;
  const Matrix a11 = quarter(a, 0, 0), a12 = quarter(a, 0, half), a21 = quarter(a, half, 0), a22 = quarter(a, half, half);
  const Matrix b11 = quarter(b, 0, 0), b12 = quarter(b, 0, half), b21 = quarter(b, half, 0), b22 = quarter(b, half, half);
  const Matrix m1 = product(s, 1, add(a11, a22), add(b11, b22), node);
  const Matrix m2 = product(s, 2, add(a21, a22), b11, node);
  const Matrix m3 = product(s, 3, a11, subtract(b12, b22), node);
  const Matrix m4 = product(s, 4, a22, subtract(b21, b11), node);
  const Matrix m5 = product(s, 5, add(a11, a12), b22, node);
  const Matrix m6 = product(s, 6, subtract(a21, a11), add(b11, b12), node);
  const Matrix m7 = product(s, 7, subtract(a12, a22), add(b21, b22), node);
  const Matrix c11 = add(subtract(add(m1, m4), m5), m7);
  const Matrix c12 = add(m3, m5);
  const Matrix c21 = add(m2, m4);
  const Matrix c22 = add(add(subtract(m1, m2), m3), m6);
  return join(c11, c12, c21, c22);
}

// Run the call drawn at `node` and return x times y. Its own seven products are drawn only if `in_full`.
static Matrix call(Strassen *s, AvNode *node, Matrix x, Matrix y, bool in_full) {
  const int n = x.n;
  if (n == 1) {
    av_enter_with(s->t, "multiply", {"a", av_int(x.v[0])}, {"b", av_int(y.v[0])});
  } else {
    av_enter_with(s->t, "multiply", {"n", av_int(n)});
    if (!in_full && !s->explained) {
      s->explained = true;
      av_note(s->t,
              "From here on a product of two matrices is a single node. It makes seven products "
              "of its own in the same way, and only the count of multiplications shows them");
    }
  }
  av_node_mark(node, "active");
  Matrix result = multiply(s, x, y, in_full ? node : NULL);
  if (n == 1) {
    av_node_note(node, av_format("%d", result.v[0]));
  }
  av_node_mark(node, "done");
  if (n == 1 || !in_full) {
    av_set(s->t, "multiplications", av_int(s->multiplications));  // otherwise the calls below have shown it already
  }
  av_exit(s->t);
  return result;
}

// Return x times y, which is product M`number` of the call drawn at `parent`.
//
// The first product of a drawn call is drawn in full. Each of the other six is a single
// node: it is computed in the same way, without drawing the calls below it.
static Matrix product(Strassen *s, int number, Matrix x, Matrix y, AvNode *parent) {
  if (parent == NULL) {
    return multiply(s, x, y, NULL);
  }
  av_set(s->t, av_format("M%d", number), av_str(PRODUCTS[number - 1]));
  AvNode *node = av_nodes_create_label(s->calls, x.n, av_format("M%d", number));
  av_node_set_child(parent, av_format("%d", number), node);
  return call(s, node, x, y, number == 1);
}

// The numbers of a table in the standard input shape.
static Matrix values_of(const AvJson *table) {
  const AvJson *rows = av_get(table, "values");
  Matrix values = new_matrix(av_len(rows));
  for (int r = 0; r < av_len(rows); r++) {
    const AvJson *row = av_at(rows, r);
    for (int c = 0; c < av_len(row); c++) {
      *cell(&values, r, c) = (int)av_at_int(row, c);
    }
  }
  return values;
}

// Return the product of two n by n matrices of integers, where n is a power of two.
//
// `a` and `b` are tables in the standard input shape: `values` and the labels of the rows and columns.
static Matrix strassen(const AvJson *a, const AvJson *b, AvTracer *t) {
  const Matrix a_values = values_of(a), b_values = values_of(b);
  const int n = a_values.n;
  const char **labels = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    labels[k] = av_format("%d", k + 1);
  }
  av_grid(t, "A", a);
  av_grid(t, "B", b);
  AvGrid *c = av_table(t, "C", labels, n, labels, n);
  av_set(t, "schoolbook multiplications", av_int(n * n * n));

  Strassen work = {t, av_nodes(t, "calls", "tree"), 0, false};
  AvNode *root = av_nodes_create_label(work.calls, n, "A×B");
  Matrix result = call(&work, root, a_values, b_values, true);

  if (n == 1) {
    av_grid_set(c, 0, 0, result.v[0]);
    return result;
  }
  const int half = n / 2;
  for (int k = 0; k < 4; k++) {
    const int top = half * (k / 2), left = half * (k % 2);
    av_set(t, av_format("C%d%d", k / 2 + 1, k % 2 + 1), av_str(QUARTERS[k]));
    for (int r = top; r < top + half; r++) {
      for (int col = left; col < left + half; col++) {
        av_grid_set(c, r, col, *cell(&result, r, col));
      }
    }
  }
  return result;
}

static void run(const AvJson *input, AvTracer *t) { strassen(av_get(input, "a"), av_get(input, "b"), t); }

ALGOVIZ_TOPIC("recursion/strassen-multiplication", run);
