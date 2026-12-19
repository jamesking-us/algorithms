// Hungarian algorithm: give each worker one job at the least total cost, by reducing a cost table until enough zeros line up.
#include "algoviz/topic.h"

// Take each row's smallest entry away from the whole row.
static void reduce_rows(AvGrid *table) {
  const int n = av_grid_rows(table);
  for (int r = 0; r < n; r++) {
    int smallest = av_grid_get(table, r, 0);
    for (int c = 1; c < n; c++) {
      int value = av_grid_get(table, r, c);
      if (value < smallest) smallest = value;
    }
    if (smallest > 0) {
      for (int c = 0; c < n; c++) {
        av_grid_set(table, r, c, av_grid_value(table, r, c) - smallest);
      }
    }
  }
}

// Take each column's smallest entry away from the whole column.
static void reduce_columns(AvGrid *table) {
  const int n = av_grid_rows(table);
  for (int c = 0; c < n; c++) {
    int smallest = av_grid_get(table, 0, c);
    for (int r = 1; r < n; r++) {
      int value = av_grid_get(table, r, c);
      if (value < smallest) smallest = value;
    }
    if (smallest > 0) {
      for (int r = 0; r < n; r++) {
        av_grid_set(table, r, c, av_grid_value(table, r, c) - smallest);
      }
    }
  }
}

typedef struct {
  const AvGrid *table;
  int n;
  int *col_of;
  int *row_of;
  bool *tried;
} Matching;

static bool place(Matching *m, int r) {
  for (int c = 0; c < m->n; c++) {
    if (av_grid_value(m->table, r, c) == 0 && !m->tried[c]) {
      m->tried[c] = true;
      if (m->row_of[c] == -1 || place(m, m->row_of[c])) {
        m->col_of[r] = c;
        m->row_of[c] = r;
        return true;
      }
    }
  }
  return false;
}

// As many zeros as possible with no two in the same row or column: a largest matching of rows to columns.
// Fills in the column matched to each row and the row matched to each column, -1 where there is none.
// Each row in turn looks for a free column, moving earlier rows to other zeros if it must.
static void match_zeros(const AvGrid *table, int *col_of, int *row_of) {
  const int n = av_grid_rows(table);
  for (int k = 0; k < n; k++) {
    col_of[k] = -1;
    row_of[k] = -1;
  }
  Matching m = {table, n, col_of, row_of, AV_NEW(bool, n)};
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) m.tried[c] = false;
    place(&m, r);
  }
}

// The fewest lines through rows and columns that cover every zero (König's construction).
// Start from the rows without a matched zero. From a reached row, every zero leads to its
// column; from a reached column, its matched zero leads back to a row. The lines are the
// rows not reached and the columns reached: one line through each matched zero.
static void cover_zeros(const AvGrid *table, const int *col_of, const int *row_of, bool *covered_row,
                        bool *covered_col) {
  const int n = av_grid_rows(table);
  bool *reached_row = AV_NEW(bool, n);
  bool *reached_col = covered_col;
  for (int c = 0; c < n; c++) reached_col[c] = false;
  AvInts work = {0};
  for (int r = 0; r < n; r++) {
    reached_row[r] = col_of[r] == -1;
    if (reached_row[r]) {
      av_push(&work, r);
    }
  }
  for (int next = 0; next < work.len; next++) {  // the list grows while it is being read
    int r = work.items[next];
    for (int c = 0; c < n; c++) {
      if (av_grid_value(table, r, c) == 0 && !reached_col[c]) {
        reached_col[c] = true;
        int back = row_of[c];  // never -1: a free column here would extend the matching
        reached_row[back] = true;
        av_push(&work, back);
      }
    }
  }
  for (int r = 0; r < n; r++) {
    covered_row[r] = !reached_row[r];
  }
}

// Return the job given to each worker in a cheapest assignment, and its total cost.
// `costs` holds what each worker (row) charges for each job (column). `table` starts as a
// copy of it and is reduced in place: an assignment that is cheapest for one is cheapest for the other.
static int *assign(AvGrid *costs, AvGrid *table, AvTracer *t, int *total_out) {
  const int n = av_grid_rows(table);
  reduce_rows(table);
  reduce_columns(table);

  int *col_of = AV_NEW(int, n);
  int *row_of = AV_NEW(int, n);
  bool *covered_row = AV_NEW(bool, n);
  bool *covered_col = AV_NEW(bool, n);
  while (true) {
    match_zeros(table, col_of, row_of);
    int matched = 0;
    for (int r = 0; r < n; r++) {
      if (col_of[r] != -1) {
        av_grid_mark(table, r, col_of[r], "frontier");
        matched++;
      }
    }
    av_set(t, "independent zeros", av_int(matched));
    if (matched == n) {
      break;
    }

    cover_zeros(table, col_of, row_of, covered_row, covered_col);
    av_notef(t, "%d lines cover every zero, fewer than %d: the zeros cannot yet give everyone a job", matched, n);
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if ((covered_row[r] || covered_col[c]) && col_of[r] != c) {
          av_grid_mark(table, r, c, "rejected");
        }
      }
    }

    int smallest = -1;
    int smallest_r = 0;
    int smallest_c = 0;
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if (!covered_row[r] && !covered_col[c]) {
          int value = av_grid_get(table, r, c);
          if (smallest == -1 || value < smallest) {
            smallest = value;
            smallest_r = r;
            smallest_c = c;
          }
        }
      }
    }
    av_grid_mark(table, smallest_r, smallest_c, "pivot");
    av_set(t, "smallest uncovered", av_int(smallest));

    // Take it from every uncovered entry and give it to every entry under two lines.
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if (!covered_row[r] && !covered_col[c]) {
          av_grid_set(table, r, c, av_grid_value(table, r, c) - smallest);
        } else if (covered_row[r] && covered_col[c]) {
          av_grid_set(table, r, c, av_grid_value(table, r, c) + smallest);
        }
      }
    }
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if (covered_row[r] || covered_col[c] || (r == smallest_r && c == smallest_c)) {
          av_grid_mark(table, r, c, "idle");
        }
      }
    }
  }

  int total = 0;
  for (int r = 0; r < n; r++) {
    av_grid_mark(table, r, col_of[r], "done");
    av_grid_mark(costs, r, col_of[r], "done");
    total += av_grid_get(costs, r, col_of[r]);
  }
  av_set(t, "total cost", av_int(total));
  *total_out = total;
  return col_of;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *costs = av_grid(t, "costs", av_get(input, "costs"));
  AvGrid *table = av_grid(t, "reduced", av_get(input, "costs"));
  int total;
  assign(costs, table, t, &total);
}

ALGOVIZ_TOPIC("graphs/hungarian-algorithm", run);
