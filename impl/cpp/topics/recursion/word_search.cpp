// Word search: find a word in a grid of letters along a path of neighbouring cells, using no cell twice.
//
// Depth-first search with backtracking: mark a cell while it is on the path, unmark it on the way back.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Up, right, down, left: the order every grid in this project uses.
const int kSteps[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

class WordSearch {
 public:
  WordSearch(std::vector<TracedText>& rows, TracedText& word, Tracer& t)
      : rows_(rows), word_(word), t_(t),
        on_path_(rows.size(), std::vector<bool>(static_cast<std::size_t>(rows[0].size()), false)) {}

  // Try every cell as the start. Return the cells of the first path that spells the word, or nothing.
  std::vector<std::pair<int, int>> find() {
    for (int r = 0; r < static_cast<int>(rows_.size()); r++) {
      for (int c = 0; c < rows_[r].size(); c++) {
        if (search(r, c, 0)) return path_;
      }
    }
    return {};
  }

 private:
  // Can the path go on from cell (r, c) and spell the word from letter i on?
  bool search(int r, int c, int i) {
    if (!rows_[r].equal(c, word_, i)) return false;
    t_.enter("search", {{"row", r}, {"col", c}, {"i", i}});
    on_path_[r][c] = true;  // mark: this cell is in use
    path_.emplace_back(r, c);
    rows_[r].mark(c, "path");
    word_.mark(i, "path");
    if (i + 1 == word_.size()) {
      t_.exit();
      return true;
    }
    for (const auto& step : kSteps) {
      const int nr = r + step[0];
      const int nc = c + step[1];
      if (nr >= 0 && nr < static_cast<int>(rows_.size()) && nc >= 0 && nc < rows_[nr].size() && !on_path_[nr][nc]) {
        if (search(nr, nc, i + 1)) {
          t_.exit();
          return true;
        }
      }
    }
    on_path_[r][c] = false;  // unmark: a different path may use this cell
    path_.pop_back();
    rows_[r].mark(c, "idle");
    word_.mark(i, "idle");
    t_.exit();
    return false;
  }

  std::vector<TracedText>& rows_;  // rows[r] is row r of the grid, one letter per cell
  TracedText& word_;
  Tracer& t_;
  std::vector<std::vector<bool>> on_path_;
  std::vector<std::pair<int, int>> path_;
};

void run(const Json& input, Tracer& t) {
  t.legend("path", "On the path");
  const Json& grid = input["grid"];
  std::vector<TracedText> rows;
  for (int r = 0; r < static_cast<int>(grid.size()); r++) {
    rows.push_back(t.text("row " + std::to_string(r), grid[r].as_string()));
  }
  for (std::size_t r = 1; r < rows.size(); r++) {
    rows[r].align(rows[0], 0);  // draw the rows one under another, as a grid
  }
  TracedText word = t.text("word", input["word"].as_string());
  if (WordSearch(rows, word, t).find().empty()) {
    t.note("No path of neighbouring cells spells " + input["word"].as_string());
  }
}

ALGOVIZ_TOPIC("recursion/word-search", run)

}  // namespace
