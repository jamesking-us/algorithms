// Sparse matrix in compressed sparse row (CSR) form: only the nonzero entries are stored, row by
// row, in two arrays, with a third saying where each row starts. Built from (row, column, value)
// triples in any order with a counting pass, it gives a row's entries and a matrix-vector product
// in time proportional to the entries, not to the size of the matrix.
#include "algoviz/topic.h"

typedef struct {
  int r;  // row
  int c;  // column
  int v;  // value
} Triple;

// One stored entry of a row.
typedef struct {
  int c;
  int v;
} Entry;

typedef AV_VEC(Entry) Entries;

// Row r's entries are values[row_start[r] .. row_start[r+1]-1], in the columns given by the same
// slots of `columns`. row_start has one slot more than there are rows; its last slot is the count.
typedef struct {
  AvTracer *t;
  int rows;
  AvGrid *matrix;  // the dense picture of the matrix, for showing which entry is touched
  AvArray *row_start;
  AvArray *columns;
  AvArray *values;
} CsrMatrix;

// A counting sort of the triples by row.
static void build(CsrMatrix *csr, const Triple *triples, int n) {
  // 1. Count the entries in each row, one slot to the right.
  av_note(csr->t, "Count the entries in each row");
  for (int k = 0; k < n; k++) {
    int count = av_array_get(csr->row_start, triples[k].r + 1);
    av_array_set(csr->row_start, triples[k].r + 1, count + 1);
  }
  // 2. Running totals: now row_start[r] is where row r begins.
  av_note(csr->t, "Add up the counts: each row starts where the rows above it end");
  for (int r = 1; r <= csr->rows; r++) {
    int before = av_array_get(csr->row_start, r - 1);
    int here = av_array_get(csr->row_start, r);
    av_array_set(csr->row_start, r, before + here);
  }
  // 3. Drop each triple into the next free slot of its row, using row_start[r] as the cursor.
  av_note(csr->t, "Place each entry in the next free slot of its row");
  for (int j = 0; j < n; j++) {
    const Triple triple = triples[j];
    av_grid_mark(csr->matrix, triple.r, triple.c, "active");
    int k = av_array_get(csr->row_start, triple.r);
    av_array_set(csr->columns, k, triple.c);
    av_array_set(csr->values, k, triple.v);
    av_array_set(csr->row_start, triple.r, k + 1);
    av_grid_mark(csr->matrix, triple.r, triple.c, "done");
  }
  // 4. Each cursor has moved to where the next row starts: shift them back by one row.
  av_note(csr->t, "Each cursor now points where the next row starts: shift them back by one");
  for (int r = csr->rows; r > 0; r--) {
    int start = av_array_get(csr->row_start, r - 1);
    av_array_set(csr->row_start, r, start);
  }
  av_array_set(csr->row_start, 0, 0);
}

static CsrMatrix csr_matrix(AvTracer *t, int rows, const Triple *triples, int n, AvGrid *matrix) {
  CsrMatrix csr = {t, rows, matrix, NULL, NULL, NULL};
  csr.row_start = av_array(t, "row start", AV_NEW(int, rows + 1), rows + 1);
  csr.columns = av_array(t, "columns", AV_NEW(int, n), n);
  csr.values = av_array(t, "values", AV_NEW(int, n), n);
  build(&csr, triples, n);
  return csr;
}

// The (column, value) entries of row r, read straight from its slots.
static Entries row(CsrMatrix *csr, int r) {
  int start = av_array_get(csr->row_start, r);
  int end = av_array_get(csr->row_start, r + 1);
  av_array_range(csr->columns, "row", start, end - 1);
  av_array_range(csr->values, "row", start, end - 1);
  Entries entries = {0};
  for (int k = start; k < end; k++) {
    int c = av_array_get(csr->columns, k);
    int v = av_array_get(csr->values, k);
    av_grid_mark(csr->matrix, r, c, "path");
    av_push(&entries, (Entry){c, v});
  }
  return entries;
}

// y = A x: each row's sum runs over that row's stored entries only.
static void multiply(CsrMatrix *csr, AvArray *x, AvArray *y) {
  for (int r = 0; r < csr->rows; r++) {
    int start = av_array_get(csr->row_start, r);
    int end = av_array_get(csr->row_start, r + 1);
    av_array_range(csr->columns, "row", start, end - 1);
    av_array_range(csr->values, "row", start, end - 1);
    int total = 0;
    av_set(csr->t, "sum", av_int(total));
    for (int k = start; k < end; k++) {
      int c = av_array_get(csr->columns, k);
      int v = av_array_get(csr->values, k);
      int xc = av_array_get(x, c);
      av_grid_mark(csr->matrix, r, c, "active");
      total += v * xc;
      av_set(csr->t, "sum", av_int(total));
      av_grid_mark(csr->matrix, r, c, "done");
    }
    av_array_set(y, r, total);
  }
  av_array_range(csr->columns, "row", 0, -1);
  av_array_range(csr->values, "row", 0, -1);
}

static void run(const AvJson *input, AvTracer *t) {
  int rows = (int)av_get_int(input, "rows");
  int cols = (int)av_get_int(input, "cols");
  const AvJson *list = av_get(input, "triples");
  int n = av_len(list);
  Triple *triples = AV_NEW(Triple, n);
  for (int k = 0; k < n; k++) {
    const AvJson *triple = av_at(list, k);
    triples[k] = (Triple){(int)av_at_int(triple, 0), (int)av_at_int(triple, 1), (int)av_at_int(triple, 2)};
  }
  // The dense picture: a cell holds its entry's value, or nothing.
  bool *has = AV_NEW(bool, rows * cols);
  int *dense = AV_NEW(int, rows * cols);
  for (int k = 0; k < n; k++) {
    has[triples[k].r * cols + triples[k].c] = true;
    dense[triples[k].r * cols + triples[k].c] = triples[k].v;
  }
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  const char **row_labels = AV_NEW(const char *, rows);
  const char **col_labels = AV_NEW(const char *, cols);
  for (int r = 0; r < rows; r++) {
    AvJson *cells = av_json_push(values, av_json(av_json_array()));
    for (int c = 0; c < cols; c++) {
      av_json_push(cells, has[r * cols + c] ? av_int(dense[r * cols + c]) : av_null());
    }
    row_labels[r] = av_format("%d", r);
  }
  for (int c = 0; c < cols; c++) col_labels[c] = av_format("%d", c);
  av_json_put(spec, "row_labels", av_str_list(row_labels, rows));
  av_json_put(spec, "col_labels", av_str_list(col_labels, cols));
  AvGrid *matrix = av_grid(t, "matrix", spec);
  av_set(t, "entries", av_int(n));
  CsrMatrix csr = csr_matrix(t, rows, triples, n, matrix);
  AvArray *x = NULL;
  AvArray *y = NULL;
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    if (strcmp(av_at_str(operation, 0), "row") == 0) {
      int r = (int)av_at_int(operation, 1);
      Entries entries = row(&csr, r);
      if (entries.len > 0) {
        const char *text = av_format("Row %d: ", r);
        for (int j = 0; j < entries.len; j++) {
          text = av_format("%s%s%d in column %d", text, j > 0 ? ", " : "", entries.items[j].v, entries.items[j].c);
        }
        av_note(t, text);
      } else {
        av_notef(t, "Row %d is empty: it starts where it ends", r);
      }
    } else {
      if (x == NULL || y == NULL) {
        x = av_array_json(t, "x", av_get(input, "vector"));
        y = av_array(t, "y", AV_NEW(int, rows), rows);
      }
      multiply(&csr, x, y);
    }
  }
}

ALGOVIZ_TOPIC("linear/sparse-matrix", run);
