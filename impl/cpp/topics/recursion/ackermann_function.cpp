// Ackermann function: a total, computable function that grows faster than any primitive recursive one.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Evaluates A(m, n) by the definition, counting calls and plotting how deep the stack is.
class Ackermann {
 public:
  Ackermann(TracedGrid& values, TracedPlot& depth, Tracer& t) : values_(values), depth_(depth), t_(t) {}

  int a(int m, int n, int level) {
    t_.enter("A", {{"m", m}, {"n", n}});
    calls_++;
    t_.set("calls", calls_);
    depth_.add("stack depth", calls_, level);
    int result = 0;
    if (m == 0) {
      result = n + 1;
    } else if (n == 0) {
      result = a(m - 1, 1, level + 1);
    } else {
      int inner = a(m, n - 1, level + 1);  // the inner call must finish before the outer can start
      result = a(m - 1, inner, level + 1);
    }
    values_.set(m, n, result);
    t_.exit();
    return result;
  }

 private:
  TracedGrid& values_;  // values[m][n] = A(m, n), written each time a call returns it
  TracedPlot& depth_;
  Tracer& t_;
  int calls_ = 0;
};

// A(m, n), untraced, keeping in widest the largest second argument of any call. It sizes the table.
int widest_n(int m, int n, int& widest) {
  widest = std::max(widest, n);
  if (m == 0) return n + 1;
  if (n == 0) return widest_n(m - 1, 1, widest);
  int inner = widest_n(m, n - 1, widest);
  return widest_n(m - 1, inner, widest);
}

void run(const Json& input, Tracer& t) {
  const int m = static_cast<int>(input["m"].as_int());
  const int n = static_cast<int>(input["n"].as_int());
  int widest = 0;
  widest_n(m, n, widest);
  std::vector<std::string> rows;
  std::vector<std::string> cols;
  for (int r = 0; r <= m; r++) rows.push_back("m=" + std::to_string(r));
  for (int c = 0; c <= widest; c++) cols.push_back(std::to_string(c));
  TracedGrid values = t.table("values", rows, cols);
  TracedPlot depth = t.plot("depth", {"stack depth"}, "call", "depth");
  Ackermann ackermann(values, depth, t);
  int result = ackermann.a(m, n, 1);
  values.mark(m, n, "done");
  t.set("A", result);
}

ALGOVIZ_TOPIC("recursion/ackermann-function", run)

}  // namespace
