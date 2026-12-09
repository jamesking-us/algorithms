// Strassen multiplication: multiply two matrices with seven half-size products instead of eight.
#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Matrix = std::vector<std::vector<int>>;

// The seven products, written with the quarters of the two matrices a call is given.
const std::array<std::string, 7> kProducts = {
    "(A11 + A22) × (B11 + B22)",
    "(A21 + A22) × B11",
    "A11 × (B12 − B22)",
    "A22 × (B21 − B11)",
    "(A11 + A12) × B22",
    "(A21 − A11) × (B11 + B12)",
    "(A12 − A22) × (B21 + B22)",
};
// The quarters of the result, in reading order: C11, C12, C21, C22.
const std::array<std::string, 4> kQuarters = {"M1 + M4 − M5 + M7", "M3 + M5", "M2 + M4", "M1 − M2 + M3 + M6"};

Matrix add(const Matrix& x, const Matrix& y) {
  Matrix sum = x;
  for (std::size_t r = 0; r < x.size(); r++) {
    for (std::size_t c = 0; c < x.size(); c++) {
      sum[r][c] += y[r][c];
    }
  }
  return sum;
}

Matrix subtract(const Matrix& x, const Matrix& y) {
  Matrix difference = x;
  for (std::size_t r = 0; r < x.size(); r++) {
    for (std::size_t c = 0; c < x.size(); c++) {
      difference[r][c] -= y[r][c];
    }
  }
  return difference;
}

// The quarter of x whose first cell is (top, left).
Matrix quarter(const Matrix& x, std::size_t top, std::size_t left) {
  const std::size_t half = x.size() / 2;
  Matrix part(half, std::vector<int>(half));
  for (std::size_t r = 0; r < half; r++) {
    for (std::size_t c = 0; c < half; c++) {
      part[r][c] = x[top + r][left + c];
    }
  }
  return part;
}

// Put four quarters back together.
Matrix join(const Matrix& c11, const Matrix& c12, const Matrix& c21, const Matrix& c22) {
  const std::size_t half = c11.size();
  Matrix whole(2 * half, std::vector<int>(2 * half));
  for (std::size_t r = 0; r < half; r++) {
    for (std::size_t c = 0; c < half; c++) {
      whole[r][c] = c11[r][c];
      whole[r][half + c] = c12[r][c];
      whole[half + r][c] = c21[r][c];
      whole[half + r][half + c] = c22[r][c];
    }
  }
  return whole;
}

// One multiplication, drawn as the tree of the calls it makes.
class Strassen {
 public:
  explicit Strassen(Tracer& t) : t_(t), calls_(t.nodes("calls", "tree")) {}

  TracedNodes& calls() { return calls_; }

  // Return a times b. Both are n by n, and n is a power of two.
  //
  // `node` is this call's node in the tree, or null if the call is not drawn.
  Matrix multiply(const Matrix& a, const Matrix& b, TracedNode* node) {
    const std::size_t n = a.size();
    if (n == 1) {
      multiplications_++;
      return {{a[0][0] * b[0][0]}};  // the base case: one multiplication of two numbers
    }
    const std::size_t half = n / 2;
    const Matrix a11 = quarter(a, 0, 0), a12 = quarter(a, 0, half), a21 = quarter(a, half, 0), a22 = quarter(a, half, half);
    const Matrix b11 = quarter(b, 0, 0), b12 = quarter(b, 0, half), b21 = quarter(b, half, 0), b22 = quarter(b, half, half);
    const Matrix m1 = product(1, add(a11, a22), add(b11, b22), node);
    const Matrix m2 = product(2, add(a21, a22), b11, node);
    const Matrix m3 = product(3, a11, subtract(b12, b22), node);
    const Matrix m4 = product(4, a22, subtract(b21, b11), node);
    const Matrix m5 = product(5, add(a11, a12), b22, node);
    const Matrix m6 = product(6, subtract(a21, a11), add(b11, b12), node);
    const Matrix m7 = product(7, subtract(a12, a22), add(b21, b22), node);
    const Matrix c11 = add(subtract(add(m1, m4), m5), m7);
    const Matrix c12 = add(m3, m5);
    const Matrix c21 = add(m2, m4);
    const Matrix c22 = add(add(subtract(m1, m2), m3), m6);
    return join(c11, c12, c21, c22);
  }

  // Run the call drawn at `node` and return x times y. Its own seven products are drawn only if `in_full`.
  Matrix call(TracedNode* node, const Matrix& x, const Matrix& y, bool in_full) {
    const std::size_t n = x.size();
    if (n == 1) {
      t_.enter("multiply", {{"a", x[0][0]}, {"b", y[0][0]}});
    } else {
      t_.enter("multiply", {{"n", static_cast<int>(n)}});
      if (!in_full && !explained_) {
        explained_ = true;
        t_.note("From here on a product of two matrices is a single node. It makes seven products "
                "of its own in the same way, and only the count of multiplications shows them");
      }
    }
    node->mark("active");
    Matrix result = multiply(x, y, in_full ? node : nullptr);
    if (n == 1) {
      node->note(std::to_string(result[0][0]));
    }
    node->mark("done");
    if (n == 1 || !in_full) {
      t_.set("multiplications", multiplications_);  // otherwise the calls below have shown it already
    }
    t_.exit();
    return result;
  }

 private:
  // Return x times y, which is product M`number` of the call drawn at `parent`.
  //
  // The first product of a drawn call is drawn in full. Each of the other six is a single
  // node: it is computed in the same way, without drawing the calls below it.
  Matrix product(int number, const Matrix& x, const Matrix& y, TracedNode* parent) {
    if (parent == nullptr) {
      return multiply(x, y, nullptr);
    }
    t_.set("M" + std::to_string(number), kProducts[static_cast<std::size_t>(number - 1)]);
    TracedNode* node = calls_.create(static_cast<int>(x.size()), "M" + std::to_string(number));
    parent->set_child(std::to_string(number), node);
    return call(node, x, y, number == 1);
  }

  Tracer& t_;
  TracedNodes calls_;
  int multiplications_ = 0;  // how many products of two numbers have been needed
  bool explained_ = false;   // whether the note about undrawn products has been given
};

// The numbers of a table in the standard input shape.
Matrix values_of(const Json& table) {
  const Json& rows = table["values"];
  Matrix values;
  for (int r = 0; r < static_cast<int>(rows.size()); r++) {
    std::vector<int> row;
    for (int c = 0; c < static_cast<int>(rows[r].size()); c++) {
      row.push_back(static_cast<int>(rows[r][c].as_int()));
    }
    values.push_back(row);
  }
  return values;
}

// Return the product of two n by n matrices of integers, where n is a power of two.
//
// `a` and `b` are tables in the standard input shape: `values` and the labels of the rows and columns.
Matrix strassen(const Json& a, const Json& b, Tracer& t) {
  const Matrix a_values = values_of(a), b_values = values_of(b);
  const int n = static_cast<int>(a_values.size());
  std::vector<std::string> labels;
  for (int k = 0; k < n; k++) {
    labels.push_back(std::to_string(k + 1));
  }
  t.grid("A", a);
  t.grid("B", b);
  TracedGrid c = t.table("C", labels, labels);
  t.set("schoolbook multiplications", n * n * n);

  Strassen work(t);
  TracedNode* root = work.calls().create(n, "A×B");
  Matrix product = work.call(root, a_values, b_values, true);

  if (n == 1) {
    c.set(0, 0, product[0][0]);
    return product;
  }
  const int half = n / 2;
  for (int k = 0; k < 4; k++) {
    const int top = half * (k / 2), left = half * (k % 2);
    t.set("C" + std::to_string(k / 2 + 1) + std::to_string(k % 2 + 1), kQuarters[static_cast<std::size_t>(k)]);
    for (int r = top; r < top + half; r++) {
      for (int col = left; col < left + half; col++) {
        c.set(r, col, product[static_cast<std::size_t>(r)][static_cast<std::size_t>(col)]);
      }
    }
  }
  return product;
}

void run(const Json& input, Tracer& t) {
  strassen(input["a"], input["b"], t);
}

ALGOVIZ_TOPIC("recursion/strassen-multiplication", run)

}  // namespace
