// Sparse matrix in compressed sparse row (CSR) form: only the nonzero entries are stored, row by
// row, in two arrays, with a third saying where each row starts. Built from (row, column, value)
// triples in any order with a counting pass, it gives a row's entries and a matrix-vector product
// in time proportional to the entries, not to the size of the matrix.
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Triple = std::array<int, 3>;  // row, column, value

// Row r's entries are values[row_start[r] .. row_start[r+1]-1], in the columns given by the same
// slots of `columns`. row_start has one slot more than there are rows; its last slot is the count.
class CsrMatrix {
 public:
  CsrMatrix(Tracer& t, int rows, const std::vector<Triple>& triples, TracedGrid& matrix)
      : t_(&t),
        rows_(rows),
        matrix_(&matrix),
        row_start_(t.array("row start", std::vector<int>(static_cast<std::size_t>(rows + 1), 0))),
        columns_(t.array("columns", std::vector<int>(triples.size(), 0))),
        values_(t.array("values", std::vector<int>(triples.size(), 0))) {
    build(triples);
  }

  // The (column, value) entries of row r, read straight from its slots.
  std::vector<std::pair<int, int>> row(int r) {
    int start = row_start_.get(r);
    int end = row_start_.get(r + 1);
    columns_.range("row", start, end - 1);
    values_.range("row", start, end - 1);
    std::vector<std::pair<int, int>> entries;
    for (int k = start; k < end; k++) {
      int c = columns_.get(k);
      int v = values_.get(k);
      matrix_->mark(r, c, "path");
      entries.emplace_back(c, v);
    }
    return entries;
  }

  // y = A x: each row's sum runs over that row's stored entries only.
  void multiply(TracedArray& x, TracedArray& y) {
    for (int r = 0; r < rows_; r++) {
      int start = row_start_.get(r);
      int end = row_start_.get(r + 1);
      columns_.range("row", start, end - 1);
      values_.range("row", start, end - 1);
      int total = 0;
      t_->set("sum", total);
      for (int k = start; k < end; k++) {
        int c = columns_.get(k);
        int v = values_.get(k);
        int xc = x.get(c);
        matrix_->mark(r, c, "active");
        total += v * xc;
        t_->set("sum", total);
        matrix_->mark(r, c, "done");
      }
      y.set(r, total);
    }
    columns_.range("row", 0, -1);
    values_.range("row", 0, -1);
  }

 private:
  // A counting sort of the triples by row.
  void build(const std::vector<Triple>& triples) {
    // 1. Count the entries in each row, one slot to the right.
    t_->note("Count the entries in each row");
    for (const Triple& triple : triples) {
      int n = row_start_.get(triple[0] + 1);
      row_start_.set(triple[0] + 1, n + 1);
    }
    // 2. Running totals: now row_start[r] is where row r begins.
    t_->note("Add up the counts: each row starts where the rows above it end");
    for (int r = 1; r <= rows_; r++) {
      int before = row_start_.get(r - 1);
      int here = row_start_.get(r);
      row_start_.set(r, before + here);
    }
    // 3. Drop each triple into the next free slot of its row, using row_start[r] as the cursor.
    t_->note("Place each entry in the next free slot of its row");
    for (const auto& [r, c, v] : triples) {
      matrix_->mark(r, c, "active");
      int k = row_start_.get(r);
      columns_.set(k, c);
      values_.set(k, v);
      row_start_.set(r, k + 1);
      matrix_->mark(r, c, "done");
    }
    // 4. Each cursor has moved to where the next row starts: shift them back by one row.
    t_->note("Each cursor now points where the next row starts: shift them back by one");
    for (int r = rows_; r > 0; r--) {
      int start = row_start_.get(r - 1);
      row_start_.set(r, start);
    }
    row_start_.set(0, 0);
  }

  Tracer* t_;
  int rows_;
  TracedGrid* matrix_;  // the dense picture of the matrix, for showing which entry is touched
  TracedArray row_start_;
  TracedArray columns_;
  TracedArray values_;
};

void run(const Json& input, Tracer& t) {
  int rows = static_cast<int>(input["rows"].as_int());
  int cols = static_cast<int>(input["cols"].as_int());
  std::vector<Triple> triples;
  for (const Json& triple : input["triples"].as_array()) {
    triples.push_back({static_cast<int>(triple[0].as_int()), static_cast<int>(triple[1].as_int()),
                       static_cast<int>(triple[2].as_int())});
  }
  std::vector<Json::Array> dense(static_cast<std::size_t>(rows), Json::Array(static_cast<std::size_t>(cols)));
  for (const auto& [r, c, v] : triples) {
    dense[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = Json(v);
  }
  Json::Array values;
  std::vector<std::string> row_labels;
  std::vector<std::string> col_labels;
  for (int r = 0; r < rows; r++) {
    values.push_back(Json(std::move(dense[static_cast<std::size_t>(r)])));
    row_labels.push_back(std::to_string(r));
  }
  for (int c = 0; c < cols; c++) col_labels.push_back(std::to_string(c));
  TracedGrid matrix = t.grid("matrix", Json(Json::Object{{"values", Json(std::move(values))},
                                                        {"row_labels", Json(row_labels)},
                                                        {"col_labels", Json(col_labels)}}));
  t.set("entries", static_cast<int>(triples.size()));
  CsrMatrix csr(t, rows, triples, matrix);
  std::optional<TracedArray> x;
  std::optional<TracedArray> y;
  for (const Json& operation : input["operations"].as_array()) {
    if (operation[0].as_string() == "row") {
      int r = static_cast<int>(operation[1].as_int());
      std::vector<std::pair<int, int>> entries = csr.row(r);
      if (!entries.empty()) {
        std::string text = "Row " + std::to_string(r) + ": ";
        for (std::size_t k = 0; k < entries.size(); k++) {
          if (k > 0) text += ", ";
          text += std::to_string(entries[k].second) + " in column " + std::to_string(entries[k].first);
        }
        t.note(text);
      } else {
        t.note("Row " + std::to_string(r) + " is empty: it starts where it ends");
      }
    } else {
      if (!x || !y) {
        x.emplace(t.array("x", input["vector"]));
        y.emplace(t.array("y", std::vector<int>(static_cast<std::size_t>(rows), 0)));
      }
      csr.multiply(*x, *y);
    }
  }
}

ALGOVIZ_TOPIC("linear/sparse-matrix", run)

}  // namespace
