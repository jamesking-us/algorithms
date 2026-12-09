// Hungarian algorithm: give each worker one job at the least total cost, by reducing a cost table until enough zeros line up.
#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Take each row's smallest entry away from the whole row.
void reduce_rows(TracedGrid& table) {
  const int n = table.rows();
  for (int r = 0; r < n; r++) {
    int smallest = table.get(r, 0);
    for (int c = 1; c < n; c++) {
      int value = table.get(r, c);
      smallest = std::min(smallest, value);
    }
    if (smallest > 0) {
      for (int c = 0; c < n; c++) {
        table.set(r, c, table.value(r, c) - smallest);
      }
    }
  }
}

// Take each column's smallest entry away from the whole column.
void reduce_columns(TracedGrid& table) {
  const int n = table.rows();
  for (int c = 0; c < n; c++) {
    int smallest = table.get(0, c);
    for (int r = 1; r < n; r++) {
      int value = table.get(r, c);
      smallest = std::min(smallest, value);
    }
    if (smallest > 0) {
      for (int r = 0; r < n; r++) {
        table.set(r, c, table.value(r, c) - smallest);
      }
    }
  }
}

// As many zeros as possible with no two in the same row or column: a largest matching of rows to columns.
// Fills in the column matched to each row and the row matched to each column, -1 where there is none.
// Each row in turn looks for a free column, moving earlier rows to other zeros if it must.
void match_zeros(const TracedGrid& table, std::vector<int>& col_of, std::vector<int>& row_of) {
  const int n = table.rows();
  col_of.assign(n, -1);
  row_of.assign(n, -1);
  std::vector<bool> tried;
  std::function<bool(int)> place = [&](int r) {
    for (int c = 0; c < n; c++) {
      if (table.value(r, c) == 0 && !tried[c]) {
        tried[c] = true;
        if (row_of[c] == -1 || place(row_of[c])) {
          col_of[r] = c;
          row_of[c] = r;
          return true;
        }
      }
    }
    return false;
  };
  for (int r = 0; r < n; r++) {
    tried.assign(n, false);
    place(r);
  }
}

// The fewest lines through rows and columns that cover every zero (König's construction).
// Start from the rows without a matched zero. From a reached row, every zero leads to its
// column; from a reached column, its matched zero leads back to a row. The lines are the
// rows not reached and the columns reached: one line through each matched zero.
std::pair<std::vector<bool>, std::vector<bool>> cover_zeros(const TracedGrid& table, const std::vector<int>& col_of,
                                                            const std::vector<int>& row_of) {
  const int n = table.rows();
  std::vector<bool> reached_row(n);
  std::vector<bool> reached_col(n, false);
  std::vector<int> work;
  for (int r = 0; r < n; r++) {
    reached_row[r] = col_of[r] == -1;
    if (reached_row[r]) {
      work.push_back(r);
    }
  }
  for (std::size_t next = 0; next < work.size(); next++) {  // the list grows while it is being read
    int r = work[next];
    for (int c = 0; c < n; c++) {
      if (table.value(r, c) == 0 && !reached_col[c]) {
        reached_col[c] = true;
        int back = row_of[c];  // never -1: a free column here would extend the matching
        reached_row[back] = true;
        work.push_back(back);
      }
    }
  }
  std::vector<bool> covered_row(n);
  for (int r = 0; r < n; r++) {
    covered_row[r] = !reached_row[r];
  }
  return {covered_row, reached_col};
}

// Return the job given to each worker in a cheapest assignment, and its total cost.
// `costs` holds what each worker (row) charges for each job (column). `table` starts as a
// copy of it and is reduced in place: an assignment that is cheapest for one is cheapest for the other.
std::pair<std::vector<int>, int> assign(TracedGrid& costs, TracedGrid& table, Tracer& t) {
  const int n = table.rows();
  reduce_rows(table);
  reduce_columns(table);

  std::vector<int> col_of;
  std::vector<int> row_of;
  while (true) {
    match_zeros(table, col_of, row_of);
    int matched = 0;
    for (int r = 0; r < n; r++) {
      if (col_of[r] != -1) {
        table.mark(r, col_of[r], "frontier");
        matched++;
      }
    }
    t.set("independent zeros", matched);
    if (matched == n) {
      break;
    }

    auto [covered_row, covered_col] = cover_zeros(table, col_of, row_of);
    t.note(std::to_string(matched) + " lines cover every zero, fewer than " + std::to_string(n) +
           ": the zeros cannot yet give everyone a job");
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if ((covered_row[r] || covered_col[c]) && col_of[r] != c) {
          table.mark(r, c, "rejected");
        }
      }
    }

    int smallest = -1;
    int smallest_r = 0;
    int smallest_c = 0;
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if (!covered_row[r] && !covered_col[c]) {
          int value = table.get(r, c);
          if (smallest == -1 || value < smallest) {
            smallest = value;
            smallest_r = r;
            smallest_c = c;
          }
        }
      }
    }
    table.mark(smallest_r, smallest_c, "pivot");
    t.set("smallest uncovered", smallest);

    // Take it from every uncovered entry and give it to every entry under two lines.
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if (!covered_row[r] && !covered_col[c]) {
          table.set(r, c, table.value(r, c) - smallest);
        } else if (covered_row[r] && covered_col[c]) {
          table.set(r, c, table.value(r, c) + smallest);
        }
      }
    }
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if (covered_row[r] || covered_col[c] || (r == smallest_r && c == smallest_c)) {
          table.mark(r, c, "idle");
        }
      }
    }
  }

  int total = 0;
  for (int r = 0; r < n; r++) {
    table.mark(r, col_of[r], "done");
    costs.mark(r, col_of[r], "done");
    total += costs.get(r, col_of[r]);
  }
  t.set("total cost", total);
  return {col_of, total};
}

void run(const Json& input, Tracer& t) {
  TracedGrid costs = t.grid("costs", input["costs"]);
  TracedGrid table = t.grid("reduced", input["costs"]);
  assign(costs, table, t);
}

ALGOVIZ_TOPIC("graphs/hungarian-algorithm", run)

}  // namespace
