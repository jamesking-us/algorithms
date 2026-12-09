// Elementary cellular automata: a row of cells, each next state looked up from its three-cell neighbourhood.
//
// A neighbourhood of three cells, each 0 or 1, is one of eight patterns, 111 down to 000. The rule
// number, written in binary, lists the new state for each pattern: bit k is the new state for the
// pattern whose value is k. Every generation is one row, and the rows fill the grid downwards.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> PATTERNS = {"111", "110", "101", "100", "011", "010", "001", "000"};

// The rule written out as a table: under each pattern, the state it produces.
TracedGrid rule_table(Tracer& t, int rule) {
  TracedGrid table = t.table("rule", {"rule " + std::to_string(rule)}, PATTERNS);
  for (int k = 0; k < 8; k++) {
    table.set(0, k, (rule >> (7 - k)) & 1);
  }
  return table;
}

// A live cell holds 1 and is coloured; a dead cell is left empty.
void show_live(TracedGrid& world, int r, int c) {
  world.set(r, c, 1);
  world.mark(r, c, "done");
}

// The state of cell c of the previous row, which is row r - 1 of the grid. Off the ends: 0, or wrap around.
int cell_above(TracedGrid& world, const std::vector<int>& row, int r, int c, bool wrap) {
  const int cols = static_cast<int>(row.size());
  if (wrap) {
    c = (c + cols) % cols;
  } else if (c < 0 || c >= cols) {
    return 0;
  }
  world.get(r - 1, c);
  return row[c];
}

// Compute row r of the grid from row r - 1, which is `row`.
std::vector<int> next_row(TracedGrid& world, TracedGrid& table, const std::vector<int>& row, int r, bool wrap) {
  std::vector<int> next(row.size(), 0);
  for (int c = 0; c < static_cast<int>(row.size()); c++) {
    const int left = cell_above(world, row, r, c - 1, wrap);
    const int centre = cell_above(world, row, r, c, wrap);
    const int right = cell_above(world, row, r, c + 1, wrap);
    const int pattern = 4 * left + 2 * centre + right;
    next[c] = table.get(0, 7 - pattern);
    if (next[c] == 1) {
      show_live(world, r, c);
    }
  }
  return next;
}

// Fill the grid row by row. Rows after the first `detailed_rows` are computed without showing each lookup.
std::vector<std::vector<int>> automaton(TracedGrid& world, TracedGrid& table, Tracer& t, const std::vector<int>& first,
                                        bool wrap, int detailed_rows) {
  std::vector<std::vector<int>> rows = {first};
  const int cols = static_cast<int>(first.size());
  for (int c = 0; c < cols; c++) {
    if (first[c] == 1) {
      show_live(world, 0, c);
    }
  }
  for (int r = 1; r < world.rows(); r++) {
    const bool detailed = r <= detailed_rows;
    if (r == detailed_rows + 1) {
      t.note("Skipping ahead: each further row is worked out the same way, and only its result is shown.");
    }
    if (!detailed) {
      t.pause();
    }
    rows.push_back(next_row(world, table, rows.back(), r, wrap));
    if (!detailed) {
      t.resume();
      for (int c = 0; c < cols; c++) {
        if (rows[r][c] == 1) {
          show_live(world, r, c);
        }
      }
    }
    t.set("generation", r);
  }
  return rows;
}

// The live cells drawn as O in the input's first row or, given a seed, each cell live with the given chance.
std::vector<int> first_row(const Json& input, int cols) {
  std::vector<int> first(cols, 0);
  if (input.contains("seed")) {
    Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
    const int percent = static_cast<int>(input["percent"].as_int());
    for (int c = 0; c < cols; c++) {
      first[c] = prng.next_int(100) < percent ? 1 : 0;
    }
    return first;
  }
  const std::string& line = input["world"]["cells"][0].as_string();
  for (int c = 0; c < cols; c++) {
    first[c] = line[static_cast<std::size_t>(c)] == 'O' ? 1 : 0;
  }
  return first;
}

void run(const Json& input, Tracer& t) {
  TracedGrid world = t.grid("world", input["world"]);
  TracedGrid table = rule_table(t, static_cast<int>(input["rule"].as_int()));
  automaton(world, table, t, first_row(input, world.cols()), input["wrap"].as_bool(),
            static_cast<int>(input["detailed_rows"].as_int()));
}

ALGOVIZ_TOPIC("simulation/elementary-cellular-automaton", run)

}  // namespace
