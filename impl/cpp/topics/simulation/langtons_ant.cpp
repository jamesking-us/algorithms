// Langton's ant: on a white cell turn right, on a black cell turn left; flip the cell and step forward.
//
// Two rules and a board of white cells give a hundred steps of tidy patterns, ten thousand steps
// of apparent chaos, and then a "highway" that the ant builds for ever, repeating every 104 steps.
#include <string>
#include <string_view>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> HEADINGS = {"up", "right", "down", "left"};
const int DR[4] = {-1, 0, 1, 0};  // a step in each heading, in the same order
const int DC[4] = {0, 1, 0, -1};

std::string_view colour(bool black) {
  return black ? "done" : "idle";
}

// After steps that were not shown, redraw the cells that changed and the ant. Returns where the ant is drawn.
int catch_up(TracedGrid& board, Tracer& t, const std::vector<bool>& black, std::vector<bool>& shown, int shown_ant,
             int ant, int heading, int step) {
  for (int cell = 0; cell < board.size(); cell++) {
    if (cell != ant && (black[cell] != shown[cell] || cell == shown_ant)) {
      board.mark_cell(cell, colour(black[cell]));
      shown[cell] = black[cell];
    }
  }
  if (ant >= 0) {
    board.mark_cell(ant, "active");
    t.set("heading", HEADINGS[heading]);
  }
  t.set("step", step);
  return ant;
}

// Move the ant `steps` times, or until it walks off the board. Returns the number of steps taken.
// The first `detailed_steps` steps are shown one by one; after that the board is shown every
// `show_every` steps.
int langtons_ant(TracedGrid& board, Tracer& t, std::vector<bool>& black, int r, int c, int heading, int steps,
                 int detailed_steps, int show_every) {
  const int rows = board.rows();
  const int cols = board.cols();
  board.mark(r, c, "active");
  t.set("heading", HEADINGS[heading]);
  std::vector<bool> shown = black;  // what is on screen, which lags behind while recording is paused
  int shown_ant = -1;
  bool paused = false;
  int step = 0;
  while (step < steps) {
    if (step == detailed_steps) {
      t.note("Skipping ahead: from here on the board is shown every " + std::to_string(show_every) + " steps.");
      t.pause();
      paused = true;
      shown = black;
      shown_ant = board.cell(r, c);
    }
    const int cell = board.cell(r, c);
    if (black[cell]) {
      heading = (heading + 3) % 4;  // on black, turn left
    } else {
      heading = (heading + 1) % 4;  // on white, turn right
    }
    black[cell] = !black[cell];  // flip the cell
    board.mark(r, c, colour(black[cell]));
    r += DR[heading];  // and step forward
    c += DC[heading];
    step++;
    if (r < 0 || r >= rows || c < 0 || c >= cols) {
      break;
    }
    board.mark(r, c, "active");
    t.set("heading", HEADINGS[heading]);
    t.set("step", step);
    if (paused && step % show_every == 0 && step < steps) {
      t.resume();
      shown_ant = catch_up(board, t, black, shown, shown_ant, board.cell(r, c), heading, step);
      t.pause();
    }
  }
  const bool on_board = r >= 0 && r < rows && c >= 0 && c < cols;
  if (paused) {
    t.resume();
    catch_up(board, t, black, shown, shown_ant, on_board ? board.cell(r, c) : -1, heading, step);
  } else if (!on_board) {
    t.set("step", step);
  }
  if (!on_board) {
    t.note("The ant has walked off the board after " + std::to_string(step) + " steps.");
  }
  return step;
}

int heading_index(const std::string& name) {
  for (int k = 0; k < 4; k++) {
    if (HEADINGS[k] == name) {
      return k;
    }
  }
  return 0;
}

void run(const Json& input, Tracer& t) {
  TracedGrid board = t.grid("board", input["board"]);
  std::vector<bool> black;
  for (const Json& line : input["board"]["cells"].as_array()) {
    for (char ch : line.as_string()) {
      black.push_back(ch == 'B');
    }
  }
  for (int cell = 0; cell < board.size(); cell++) {
    if (black[cell]) {
      board.mark_cell(cell, "done");
    }
  }
  const int r = static_cast<int>(input["ant"][0].as_int());
  const int c = static_cast<int>(input["ant"][1].as_int());
  langtons_ant(board, t, black, r, c, heading_index(input["heading"].as_string()),
               static_cast<int>(input["steps"].as_int()), static_cast<int>(input["detailed_steps"].as_int()),
               static_cast<int>(input["show_every"].as_int()));
}

ALGOVIZ_TOPIC("simulation/langtons-ant", run)

}  // namespace
