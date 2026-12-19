// Simplex method: walk from corner to corner of the feasible region, each step improving the objective, until no neighbour is better.
#include <math.h>
#include <string.h>

#include "algoviz/topic.h"

#define EPSILON 1e-9  // entries closer to zero than this count as zero
static const char *const NAMES[] = {"x", "y"};

typedef struct {
  double x, y;
} Point;

typedef AV_VEC(Point) Points;

// The points as x, y pairs for a path.
static double *xy_of(const Points *points) {
  double *out = AV_NEW(double, 2 * points->len + 2);
  for (int k = 0; k < points->len; k++) {
    out[2 * k] = points->items[k].x;
    out[2 * k + 1] = points->items[k].y;
  }
  return out;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)floor(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

// A constraint as text, such as "x + 2y <= 8".
static const char *describe(double a, double b, double rhs) {
  const char *text = "";
  const double coefficients[] = {a, b};
  for (int k = 0; k < 2; k++) {
    const double coefficient = coefficients[k];
    if (coefficient == 0.0) continue;
    if (text[0] != '\0') {
      text = av_format("%s%s", text, coefficient < 0.0 ? " - " : " + ");
    } else if (coefficient < 0.0) {
      text = av_format("%s-", text);
    }
    if (fabs(coefficient) != 1.0) text = av_format("%s%s", text, decimal(fabs(coefficient)));
    text = av_format("%s%s", text, NAMES[k]);
  }
  return av_format("%s <= %s", text, decimal(rhs));
}

// Two points on the line a·x + b·y = rhs, on opposite edges of the plane, as x, y pairs.
static double *line(const AvPlane *plane, double a, double b, double rhs) {
  double *out = AV_NEW(double, 4);
  if (fabs(b) >= fabs(a)) {
    out[0] = av_plane_x_min(plane);
    out[1] = (rhs - a * av_plane_x_min(plane)) / b;
    out[2] = av_plane_x_max(plane);
    out[3] = (rhs - a * av_plane_x_max(plane)) / b;
  } else {
    out[0] = (rhs - b * av_plane_y_min(plane)) / a;
    out[1] = av_plane_y_min(plane);
    out[2] = (rhs - b * av_plane_y_max(plane)) / a;
    out[3] = av_plane_y_max(plane);
  }
  return out;
}

// The part of a convex polygon where a·x + b·y <= rhs (one step of Sutherland-Hodgman clipping).
static Points clip(const Points *polygon, double a, double b, double rhs) {
  Points kept = {0};
  for (int k = 0; k < polygon->len; k++) {
    const double px = polygon->items[k].x, py = polygon->items[k].y;
    const double qx = polygon->items[(k + 1) % polygon->len].x, qy = polygon->items[(k + 1) % polygon->len].y;
    const double p_over = a * px + b * py - rhs;  // how far each end is past the line; <= 0 is inside
    const double q_over = a * qx + b * qy - rhs;
    if (p_over <= 0.0) av_push(&kept, (Point){px, py});
    if ((p_over <= 0.0) != (q_over <= 0.0)) {
      // Where the edge from p to q crosses the line.
      // One end is inside and one is not, so p_over - q_over is never 0.
      const double share = p_over / (p_over - q_over);
      av_push(&kept, (Point){px + share * (qx - px), py + share * (qy - py)});
    }
  }
  return kept;
}

// The tableau of a problem "maximise c·(x, y) subject to A·(x, y) <= b, x >= 0, y >= 0", with b >= 0.
//
// One row per constraint and a last row for the objective, z; one column each for x and y,
// one slack column per constraint, and the right-hand side. Starting with every slack basic
// puts the walk at the corner (0, 0).
typedef struct {
  AvGrid *tableau;
  AvTracer *t;
  int m;
  int rhs;     // the column of the right-hand side
  int *basis;  // which variable each row solves for
} Simplex;

static void simplex_init(Simplex *s, AvGrid *tableau, AvTracer *t, const AvJson *constraints, const AvJson *objective) {
  s->tableau = tableau;
  s->t = t;
  s->m = av_len(constraints);
  s->rhs = s->m + 2;
  s->basis = AV_NEW(int, s->m);
  for (int r = 0; r < s->m; r++) s->basis[r] = 2 + r;  // slack r to begin with
  for (int r = 0; r < s->m; r++) {
    for (int c = 0; c <= s->rhs; c++) {
      double value = 0.0;
      if (c < 2) {
        value = av_at_real(av_at(constraints, r), c);
      } else if (c == 2 + r) {
        value = 1.0;
      } else if (c == s->rhs) {
        value = av_at_real(av_at(constraints, r), 2);
      }
      av_grid_set_real(tableau, r, c, value);
    }
  }
  // The objective row holds z - c·(x, y) = 0: a negative entry is a variable worth increasing.
  for (int c = 0; c <= s->rhs; c++) av_grid_set_real(tableau, s->m, c, c < 2 ? 0.0 - av_at_real(objective, c) : 0.0);
}

static const char *variable(int c) { return c < 2 ? NAMES[c] : av_format("s%d", c - 1); }

static const char *basis_names(const Simplex *s) {
  const char *text = "";
  for (int r = 0; r < s->m; r++) text = av_format("%s%s%s", text, r > 0 ? ", " : "", variable(s->basis[r]));
  return text;
}

// Where the walk is: each basic variable equals its row's right-hand side, the others are 0.
static Point corner_of(const Simplex *s) {
  double at[] = {0.0, 0.0};
  for (int r = 0; r < s->m; r++) {
    if (s->basis[r] < 2) at[s->basis[r]] = av_grid_real_value(s->tableau, r, s->rhs);
  }
  return (Point){at[0], at[1]};
}

// The column with the most negative entry in the objective row (Dantzig's rule), or -1 if none is negative.
static int entering(Simplex *s) {
  int best = -1;
  double lowest = -EPSILON;
  for (int c = 0; c < s->rhs; c++) {
    const double value = av_grid_get_real(s->tableau, s->m, c);
    if (value < lowest) {
      best = c;
      lowest = value;
    }
  }
  return best;
}

// The ratio test: the row that limits how far the entering variable can grow, or -1 if nothing does.
//
// Only rows with a positive entry in the column limit it; the limit is rhs / entry. Of
// equal limits the upper row wins.
static int leaving(Simplex *s, int column) {
  int best = -1;
  double smallest = 0.0;
  for (int r = 0; r < s->m; r++) {
    const double entry = av_grid_get_real(s->tableau, r, column);
    if (entry > EPSILON) {
      const double rhs = av_grid_get_real(s->tableau, r, s->rhs);
      const double ratio = rhs / entry;
      av_set(s->t, "ratio", av_real(ratio));
      if (best < 0 || ratio < smallest) {
        best = r;
        smallest = ratio;
      }
    }
  }
  return best;
}

// Make `column` basic in `row`: scale the row so the pivot is 1, then clear the column from every other row.
static void pivot(Simplex *s, int row, int column) {
  AvGrid *tableau = s->tableau;
  av_grid_mark(tableau, row, column, "pivot");
  const double p = av_grid_real_value(tableau, row, column);
  for (int c = 0; c <= s->rhs; c++) av_grid_set_real(tableau, row, c, av_grid_real_value(tableau, row, c) / p);
  for (int r = 0; r <= s->m; r++) {
    const double factor = av_grid_real_value(tableau, r, column);
    if (r == row || factor == 0.0) continue;
    for (int c = 0; c <= s->rhs; c++) {
      av_grid_set_real(tableau, r, c, av_grid_real_value(tableau, r, c) - factor * av_grid_real_value(tableau, row, c));
    }
  }
  av_grid_mark(tableau, row, column, "idle");
  s->basis[row] = column;
  av_set(s->t, "basis", av_str(basis_names(s)));
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *constraints = av_get(input, "constraints");
  const AvJson *objective = av_get(input, "objective");
  const int m = av_len(constraints);
  AvPlane *plane = av_plane(t, "feasible region", av_get(input, "plane"));

  // The feasible region: the plane's rectangle cut down by x >= 0, y >= 0 and every constraint.
  Points region = {0};
  av_push(&region, (Point){av_plane_x_min(plane), av_plane_y_min(plane)});
  av_push(&region, (Point){av_plane_x_max(plane), av_plane_y_min(plane)});
  av_push(&region, (Point){av_plane_x_max(plane), av_plane_y_max(plane)});
  av_push(&region, (Point){av_plane_x_min(plane), av_plane_y_max(plane)});
  region = clip(&region, -1.0, 0.0, 0.0);
  region = clip(&region, 0.0, -1.0, 0.0);
  for (int k = 0; k < m; k++) {
    const AvJson *constraint = av_at(constraints, k);
    const double a = av_at_real(constraint, 0);
    const double b = av_at_real(constraint, 1);
    const double rhs = av_at_real(constraint, 2);
    region = clip(&region, a, b, rhs);
    av_plane_path(plane, describe(a, b, rhs), line(plane, a, b, rhs), 2, false, NULL);
  }
  av_plane_path(plane, "feasible region", xy_of(&region), region.len, true, "done");

  const char **rows = AV_NEW(const char *, m + 1);
  const char **columns = AV_NEW(const char *, m + 3);
  columns[0] = "x";
  columns[1] = "y";
  for (int r = 0; r < m; r++) {
    rows[r] = av_format("row %d", r + 1);
    columns[2 + r] = av_format("s%d", r + 1);
  }
  rows[m] = "z";
  columns[m + 2] = "rhs";
  AvGrid *tableau = av_table(t, "tableau", rows, m + 1, columns, m + 3);
  Simplex simplex;
  simplex_init(&simplex, tableau, t, constraints, objective);
  av_set(t, "basis", av_str(basis_names(&simplex)));
  const int corner = av_plane_add_labelled(plane, 0.0, 0.0, "corner", "diamond");
  av_plane_path(plane, "route", ((double[]){0.0, 0.0}), 1, false, "path");
  // Every point of this line has the same objective value as the corner: the walk pushes it outwards.
  const double c1 = av_at_real(objective, 0);
  const double c2 = av_at_real(objective, 1);
  av_plane_path(plane, "objective", line(plane, c1, c2, 0.0), 2, false, "frontier");
  av_set(t, "z", av_real(0.0));

  const int max_pivots = (int)av_get_int(input, "max_pivots");
  for (int pivots = 0; pivots <= max_pivots; pivots++) {
    const int column = entering(&simplex);
    if (column < 0) {
      av_note(t, "No entry of the objective row is negative: no neighbouring corner is better, so this one is optimal");
      av_plane_mark(plane, corner, "done");
      return;
    }
    if (pivots == max_pivots) {
      av_notef(t, "Stopped at the limit of %d pivots", pivots);
      return;
    }
    av_set(t, "entering", av_str(variable(column)));
    const int row = leaving(&simplex, column);
    av_set(t, "ratio", av_null());
    if (row < 0) {
      // Nothing limits the entering variable: increase it for ever along this edge.
      const Point at = corner_of(&simplex);
      double dx = column == 0 ? 1.0 : 0.0;
      double dy = column == 1 ? 1.0 : 0.0;
      for (int r = 0; r < m; r++) {
        if (simplex.basis[r] < 2) {
          const double change = -av_grid_real_value(tableau, r, column);
          if (simplex.basis[r] == 0) {
            dx = change;
          } else {
            dy = change;
          }
        }
      }
      const double reach = (av_plane_x_max(plane) - av_plane_x_min(plane)) + (av_plane_y_max(plane) - av_plane_y_min(plane));
      av_plane_path(plane, "unbounded edge", ((double[]){at.x, at.y, at.x + dx * reach, at.y + dy * reach}), 2, false,
                    "rejected");
      av_plane_mark(plane, corner, "rejected");
      av_notef(t, "No row limits %s: the objective grows without bound along this edge", variable(column));
      return;
    }
    av_set(t, "leaving", av_str(variable(simplex.basis[row])));
    pivot(&simplex, row, column);
    const Point at = corner_of(&simplex);
    av_plane_move(plane, corner, at.x, at.y);
    av_plane_extend(plane, "route", at.x, at.y);
    const double z = av_grid_real_value(tableau, m, simplex.rhs);
    av_plane_path(plane, "objective", line(plane, c1, c2, z), 2, false, "frontier");
    av_set(t, "z", av_real(z));
  }
}

ALGOVIZ_TOPIC("optimization/simplex-method", run);
