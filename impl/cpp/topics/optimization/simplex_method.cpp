// Simplex method: walk from corner to corner of the feasible region, each step improving the objective, until no neighbour is better.
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double EPSILON = 1e-9;  // entries closer to zero than this count as zero
const char* const NAMES[] = {"x", "y"};

using Points = std::vector<std::pair<double, double>>;

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::floor(std::fabs(value) * 100.0 + 0.5));
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// A constraint as text, such as "x + 2y <= 8".
std::string describe(double a, double b, double rhs) {
  std::string text;
  const double coefficients[] = {a, b};
  for (int k = 0; k < 2; k++) {
    const double coefficient = coefficients[k];
    if (coefficient == 0.0) continue;
    if (!text.empty()) {
      text += coefficient < 0.0 ? " - " : " + ";
    } else if (coefficient < 0.0) {
      text += "-";
    }
    if (std::fabs(coefficient) != 1.0) text += decimal(std::fabs(coefficient));
    text += NAMES[k];
  }
  return text + " <= " + decimal(rhs);
}

// Two points on the line a·x + b·y = rhs, on opposite edges of the plane.
Points line(const TracedPlane& plane, double a, double b, double rhs) {
  if (std::fabs(b) >= std::fabs(a)) {
    return {{plane.x_min(), (rhs - a * plane.x_min()) / b}, {plane.x_max(), (rhs - a * plane.x_max()) / b}};
  }
  return {{(rhs - b * plane.y_min()) / a, plane.y_min()}, {(rhs - b * plane.y_max()) / a, plane.y_max()}};
}

// The part of a convex polygon where a·x + b·y <= rhs (one step of Sutherland-Hodgman clipping).
Points clip(const Points& polygon, double a, double b, double rhs) {
  Points kept;
  for (std::size_t k = 0; k < polygon.size(); k++) {
    const auto [px, py] = polygon[k];
    const auto [qx, qy] = polygon[(k + 1) % polygon.size()];
    const double p_over = a * px + b * py - rhs;  // how far each end is past the line; <= 0 is inside
    const double q_over = a * qx + b * qy - rhs;
    if (p_over <= 0.0) kept.emplace_back(px, py);
    if ((p_over <= 0.0) != (q_over <= 0.0)) {
      // Where the edge from p to q crosses the line.
      // One end is inside and one is not, so p_over - q_over is never 0.
      const double share = p_over / (p_over - q_over);
      kept.emplace_back(px + share * (qx - px), py + share * (qy - py));
    }
  }
  return kept;
}

// The tableau of a problem "maximise c·(x, y) subject to A·(x, y) <= b, x >= 0, y >= 0", with b >= 0.
//
// One row per constraint and a last row for the objective, z; one column each for x and y,
// one slack column per constraint, and the right-hand side. Starting with every slack basic
// puts the walk at the corner (0, 0).
class Simplex {
 public:
  Simplex(TracedGrid& tableau, Tracer& t, const Json& constraints, const Json& objective)
      : tableau_(tableau), t_(t), m_(static_cast<int>(constraints.size())), rhs_(m_ + 2) {
    for (int r = 0; r < m_; r++) basis_.push_back(2 + r);  // which variable each row solves for: slack r to begin with
    for (int r = 0; r < m_; r++) {
      for (int c = 0; c <= rhs_; c++) {
        double value = 0.0;
        if (c < 2) {
          value = constraints[r][c].as_double();
        } else if (c == 2 + r) {
          value = 1.0;
        } else if (c == rhs_) {
          value = constraints[r][2].as_double();
        }
        tableau_.set_real(r, c, value);
      }
    }
    // The objective row holds z - c·(x, y) = 0: a negative entry is a variable worth increasing.
    for (int c = 0; c <= rhs_; c++) tableau_.set_real(m_, c, c < 2 ? 0.0 - objective[c].as_double() : 0.0);
  }

  int rhs() const { return rhs_; }
  int basis(int r) const { return basis_[static_cast<std::size_t>(r)]; }

  std::string variable(int c) const { return c < 2 ? std::string(NAMES[c]) : "s" + std::to_string(c - 1); }

  std::string basis_names() const {
    std::string text;
    for (std::size_t r = 0; r < basis_.size(); r++) text += (r > 0 ? ", " : "") + variable(basis_[r]);
    return text;
  }

  // Where the walk is: each basic variable equals its row's right-hand side, the others are 0.
  std::pair<double, double> corner() const {
    double at[] = {0.0, 0.0};
    for (int r = 0; r < m_; r++) {
      if (basis_[r] < 2) at[basis_[r]] = tableau_.real_value(r, rhs_);
    }
    return {at[0], at[1]};
  }

  // The column with the most negative entry in the objective row (Dantzig's rule), or -1 if none is negative.
  int entering() {
    int best = -1;
    double lowest = -EPSILON;
    for (int c = 0; c < rhs_; c++) {
      const double value = tableau_.get_real(m_, c);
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
  int leaving(int column) {
    int best = -1;
    double smallest = 0.0;
    for (int r = 0; r < m_; r++) {
      const double entry = tableau_.get_real(r, column);
      if (entry > EPSILON) {
        const double ratio = tableau_.get_real(r, rhs_) / entry;
        t_.set("ratio", ratio);
        if (best < 0 || ratio < smallest) {
          best = r;
          smallest = ratio;
        }
      }
    }
    return best;
  }

  // Make `column` basic in `row`: scale the row so the pivot is 1, then clear the column from every other row.
  void pivot(int row, int column) {
    tableau_.mark(row, column, "pivot");
    const double p = tableau_.real_value(row, column);
    for (int c = 0; c <= rhs_; c++) tableau_.set_real(row, c, tableau_.real_value(row, c) / p);
    for (int r = 0; r <= m_; r++) {
      const double factor = tableau_.real_value(r, column);
      if (r == row || factor == 0.0) continue;
      for (int c = 0; c <= rhs_; c++) {
        tableau_.set_real(r, c, tableau_.real_value(r, c) - factor * tableau_.real_value(row, c));
      }
    }
    tableau_.mark(row, column, "idle");
    basis_[static_cast<std::size_t>(row)] = column;
    t_.set("basis", basis_names());
  }

 private:
  TracedGrid& tableau_;
  Tracer& t_;
  int m_;
  int rhs_;  // the column of the right-hand side
  std::vector<int> basis_;
};

void run(const Json& input, Tracer& t) {
  const Json& constraints = input["constraints"];
  const Json& objective = input["objective"];
  const int m = static_cast<int>(constraints.size());
  TracedPlane plane = t.plane("feasible region", input["plane"]);

  // The feasible region: the plane's rectangle cut down by x >= 0, y >= 0 and every constraint.
  Points region{{plane.x_min(), plane.y_min()}, {plane.x_max(), plane.y_min()}, {plane.x_max(), plane.y_max()}, {plane.x_min(), plane.y_max()}};
  region = clip(region, -1.0, 0.0, 0.0);
  region = clip(region, 0.0, -1.0, 0.0);
  for (const Json& constraint : constraints.as_array()) {
    const double a = constraint[0].as_double();
    const double b = constraint[1].as_double();
    const double rhs = constraint[2].as_double();
    region = clip(region, a, b, rhs);
    plane.path(describe(a, b, rhs), line(plane, a, b, rhs));
  }
  plane.path("feasible region", region, true, std::string("done"));

  std::vector<std::string> rows;
  std::vector<std::string> columns{"x", "y"};
  for (int r = 0; r < m; r++) {
    rows.push_back("row " + std::to_string(r + 1));
    columns.push_back("s" + std::to_string(r + 1));
  }
  rows.emplace_back("z");
  columns.emplace_back("rhs");
  TracedGrid tableau = t.table("tableau", rows, columns);
  Simplex simplex(tableau, t, constraints, objective);
  t.set("basis", simplex.basis_names());
  const int corner = plane.add(0.0, 0.0, "corner", "diamond");
  plane.path("route", {{0.0, 0.0}}, false, std::string("path"));
  // Every point of this line has the same objective value as the corner: the walk pushes it outwards.
  const double c1 = objective[0].as_double();
  const double c2 = objective[1].as_double();
  plane.path("objective", line(plane, c1, c2, 0.0), false, std::string("frontier"));
  t.set("z", 0.0);

  const int max_pivots = static_cast<int>(input["max_pivots"].as_int());
  for (int pivots = 0; pivots <= max_pivots; pivots++) {
    const int column = simplex.entering();
    if (column < 0) {
      t.note("No entry of the objective row is negative: no neighbouring corner is better, so this one is optimal");
      plane.mark(corner, "done");
      return;
    }
    if (pivots == max_pivots) {
      t.note("Stopped at the limit of " + std::to_string(pivots) + " pivots");
      return;
    }
    t.set("entering", simplex.variable(column));
    const int row = simplex.leaving(column);
    t.set("ratio", Json());
    if (row < 0) {
      // Nothing limits the entering variable: increase it for ever along this edge.
      const auto [x, y] = simplex.corner();
      double dx = column == 0 ? 1.0 : 0.0;
      double dy = column == 1 ? 1.0 : 0.0;
      for (int r = 0; r < m; r++) {
        if (simplex.basis(r) < 2) {
          const double change = -tableau.real_value(r, column);
          if (simplex.basis(r) == 0) {
            dx = change;
          } else {
            dy = change;
          }
        }
      }
      const double reach = (plane.x_max() - plane.x_min()) + (plane.y_max() - plane.y_min());
      plane.path("unbounded edge", {{x, y}, {x + dx * reach, y + dy * reach}}, false, std::string("rejected"));
      plane.mark(corner, "rejected");
      t.note("No row limits " + simplex.variable(column) + ": the objective grows without bound along this edge");
      return;
    }
    t.set("leaving", simplex.variable(simplex.basis(row)));
    simplex.pivot(row, column);
    const auto [x, y] = simplex.corner();
    plane.move(corner, x, y);
    plane.extend("route", x, y);
    const double z = tableau.real_value(m, simplex.rhs());
    plane.path("objective", line(plane, c1, c2, z), false, std::string("frontier"));
    t.set("z", z);
  }
}

ALGOVIZ_TOPIC("optimization/simplex-method", run)

}  // namespace
