// Knight's tour: visit every square once with a knight, always moving to the square with the fewest onward moves.
//
// That rule, Warnsdorff's, almost never meets a dead end. When it does, the search backs up and tries
// the next square in the same order.
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The eight knight moves, clockwise from two up and one right. Ties between squares are broken in this order.
constexpr std::array<std::pair<int, int>, 8> MOVES = {
    {{-2, 1}, {-1, 2}, {1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}}};

// A square the knight could jump to, with the number of onward moves it has.
struct Candidate {
  int degree;
  int r;
  int c;
};

// Searches for a tour of an n-by-n board, numbering the squares in the order the knight visits them.
class KnightsTour {
 public:
  KnightsTour(TracedGrid& board, Tracer& t)
      : board_(board), t_(t), n_(board.rows()), visited_(static_cast<std::size_t>(n_ * n_), false) {}

  // The knight makes its move-th jump to (r, c). Complete the tour from there, or return false.
  bool visit(int r, int c, int move) {
    visited_[index(r, c)] = true;
    board_.set(r, c, move);
    if (move == n_ * n_) {
      board_.mark(r, c, "path");  // the last square: every square has its number
      return true;
    }
    board_.mark(r, c, "active");

    // Warnsdorff's rule: look at every free square in reach and count its onward moves.
    std::vector<Candidate> candidates;  // in the order of MOVES
    for (const auto& [dr, dc] : MOVES) {
      if (free(r + dr, c + dc)) {
        const int degree = onward(r + dr, c + dc);
        board_.set(r + dr, c + dc, degree);  // shown on the empty square until the choice is made
        candidates.push_back({degree, r + dr, c + dc});
      }
    }
    // Fewest onward moves first; the sort is stable, so ties keep the order of MOVES.
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate& x, const Candidate& y) { return x.degree < y.degree; });
    for (const Candidate& next : candidates) {
      board_.clear(next.r, next.c);
    }
    if (candidates.empty()) {
      board_.mark(r, c, "rejected");  // a dead end before the board is full
    }

    for (const Candidate& next : candidates) {
      board_.mark(r, c, "visited");
      if (visit(next.r, next.c, move + 1)) {
        return true;
      }
      backtracks_++;  // back here: try the next square in the same order
      t_.set("backtracks", backtracks_);
      board_.mark(r, c, "active");
    }

    // Every square in reach led to a dead end: take this jump back.
    visited_[index(r, c)] = false;
    board_.clear(r, c);
    board_.mark(r, c, "idle");
    return false;
  }

 private:
  std::size_t index(int r, int c) const { return static_cast<std::size_t>(r * n_ + c); }

  // Is (r, c) on the board and not visited yet?
  bool free(int r, int c) const { return r >= 0 && r < n_ && c >= 0 && c < n_ && !visited_[index(r, c)]; }

  // How many free squares a knight standing on (r, c) could jump to.
  int onward(int r, int c) const {
    int count = 0;
    for (const auto& [dr, dc] : MOVES) {
      if (free(r + dr, c + dc)) count++;
    }
    return count;
  }

  TracedGrid& board_;
  Tracer& t_;
  int n_;
  std::vector<bool> visited_;
  int backtracks_ = 0;
};

// Look for a tour of the board starting at (row, col). The board's cells end up holding the move numbers.
bool knights_tour(TracedGrid& board, Tracer& t, int row, int col) {
  KnightsTour tour(board, t);
  const bool found = tour.visit(row, col, 1);
  if (found) {
    board.mark(row, col, "path");
  } else {
    t.note("Every order has been tried: there is no tour from this square");
  }
  return found;
}

void run(const Json& input, Tracer& t) {
  const int n = static_cast<int>(input["n"].as_int());
  std::vector<std::string> rows;
  std::vector<std::string> cols;
  for (int k = 0; k < n; k++) {
    rows.push_back(std::to_string(n - k));
    cols.emplace_back(1, static_cast<char>('a' + k));
  }
  TracedGrid board = t.table("board", rows, cols);
  t.legend("active", "Knight");
  t.legend("visited", "Visited");
  t.legend("rejected", "Dead end");
  t.legend("path", "First and last square");
  knights_tour(board, t, static_cast<int>(input["start"][0].as_int()), static_cast<int>(input["start"][1].as_int()));
}

ALGOVIZ_TOPIC("recursion/knights-tour", run)

}  // namespace
