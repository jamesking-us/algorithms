// Knuth-Plass line breaking: split a paragraph into lines of a given width so that the lines are as even as
// possible, instead of filling each line as full as it will go.
//
// A line of words i..j-1 is as long as their letters plus one space between each pair. Its badness is the
// square of the room left over, except on the last line, which may end short for free. First fit puts each
// word on the current line if it fits and starts a new line if not. Least badness tries every place to
// break: best[j], the least total badness of a paragraph that ends a line after word j, is the smallest
// best[i] + badness(i, j) over every line i..j-1 that fits.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Alternate lines of a layout in these colours.
const char* const LINE_STATES[2] = {"frontier", "tree"};

// The width of a line holding words i..j-1, with one space between neighbours.
int line_width(const std::vector<int>& lengths, int i, int j) {
  int width = j - i - 1;
  for (int k = i; k < j; k++) width += lengths[static_cast<std::size_t>(k)];
  return width;
}

// The square of the space left on a line; the last line may end short for free.
int badness(int width, int room, bool last) { return last ? 0 : (room - width) * (room - width); }

// Fill each line as far as it will go. Returns the index after the last word of every line.
std::vector<int> first_fit(TracedArray& words, int room) {
  std::vector<int> breaks;
  int start = 0;
  int width = 0;
  for (int k = 0; k < words.size(); k++) {
    const int length = words.get(k);
    if (k > start && width + 1 + length > room) {
      breaks.push_back(k);  // word k does not fit: the line ends before it
      start = k;
      width = length;
    } else {
      width = k == start ? length : width + 1 + length;
    }
    words.range("line", start, k);
  }
  breaks.push_back(words.size());
  words.range("line", 1, 0);
  return breaks;
}

// Fill best[j] for every j by trying each line that can end after word j. Returns the chosen line ends.
std::vector<int> least_badness(TracedArray& words, TracedGrid& best, const std::vector<std::string>& names,
                               const std::vector<int>& lengths, int room) {
  const int n = static_cast<int>(lengths.size());
  std::vector<int> starts(static_cast<std::size_t>(n) + 1, 0);  // where the last line of the best paragraph up to j begins
  best.set(0, 0, 0);
  for (int j = 1; j <= n; j++) {
    words.pointer("line ends", j - 1);
    int choice = -1;
    int lowest = 0;
    for (int i = j - 1; i >= 0; i--) {  // longer and longer last lines, until one no longer fits
      const int width = line_width(lengths, i, j);
      if (width > room) break;
      words.range("line", i, j - 1);
      const int cost = best.get(0, i) + badness(width, room, j == n);
      if (choice < 0 || cost < lowest) {
        choice = i;
        lowest = cost;
      }
    }
    best.set(0, j, lowest);
    starts[static_cast<std::size_t>(j)] = choice;
    best.set_text(1, j, names[static_cast<std::size_t>(choice)]);
  }
  words.range("line", 1, 0);
  words.pointer("line ends", -1);
  std::vector<int> breaks;
  int j = n;
  while (j > 0) {  // follow the choices back from the end
    best.mark(0, j, "path");
    breaks.push_back(j);
    j = starts[static_cast<std::size_t>(j)];
  }
  best.mark(0, 0, "path");
  std::reverse(breaks.begin(), breaks.end());
  return breaks;
}

int total_badness(const std::vector<int>& lengths, const std::vector<int>& breaks, int room) {
  int total = 0;
  int start = 0;
  for (int end : breaks) {
    total += badness(line_width(lengths, start, end), room, end == static_cast<int>(lengths.size()));
    start = end;
  }
  return total;
}

// Set the paragraph on the page: a box for each word, and the room left over on each line shaded.
void draw(TracedPlane& page, const std::vector<std::string>& names, const std::vector<int>& lengths,
          const std::vector<int>& breaks, int room) {
  int start = 0;
  for (std::size_t line = 0; line < breaks.size(); line++) {
    const int end = breaks[line];
    const double y = -static_cast<double>(line);
    double x = 0;
    for (int k = start; k < end; k++) {
      const double length = lengths[static_cast<std::size_t>(k)];
      page.path("word " + std::to_string(k + 1),
                {{x, y - 0.3}, {x + length, y - 0.3}, {x + length, y + 0.3}, {x, y + 0.3}}, true,
                LINE_STATES[line % 2], true);
      page.add(x + length / 2.0, y, names[static_cast<std::size_t>(k)]);
      x += length + 1;
    }
    x -= 1;
    if (end < static_cast<int>(lengths.size()) && x < room) {
      const double margin = room;
      page.path("room " + std::to_string(line + 1),
                {{x, y - 0.3}, {margin, y - 0.3}, {margin, y + 0.3}, {x, y + 0.3}}, true, "rejected", true);
    }
    start = end;
  }
}

TracedPlane page(Tracer& t, const std::string& id, int room, int lines) {
  TracedPlane plane =
      t.plane(id, Json(Json::Object{{"x_min", -1}, {"x_max", room + 1}, {"y_min", -lines}, {"y_max", 1}}));
  const double margin = room;
  plane.path("margin", {{margin, 0.6}, {margin, 0.4 - lines}}, false, "target");
  return plane;
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Room left over");
  t.legend("target", "Right margin");
  std::vector<std::string> names;
  const std::string& text = input["text"].as_string();
  std::size_t from = 0;
  while (true) {
    const std::size_t space = text.find(' ', from);
    names.push_back(text.substr(from, space == std::string::npos ? std::string::npos : space - from));
    if (space == std::string::npos) break;
    from = space + 1;
  }
  const int room = static_cast<int>(input["width"].as_int());
  std::vector<int> lengths;
  for (const std::string& name : names) lengths.push_back(static_cast<int>(name.size()));
  TracedArray words = t.labelled_array("words", lengths, names);
  t.set("width", room);

  t.note("First fit: put each word on the current line if it fits there");
  const std::vector<int> greedy = first_fit(words, room);
  t.set("first fit badness", total_badness(lengths, greedy, room));
  TracedPlane greedy_page = page(t, "first fit", room, static_cast<int>(greedy.size()));
  draw(greedy_page, names, lengths, greedy, room);

  t.note("Least badness: best[j] is the least total badness of the paragraph up to a line ending after word j");
  std::vector<std::string> columns = {"start"};
  columns.insert(columns.end(), names.begin(), names.end());
  TracedGrid best = t.table("best", {"badness", "line starts"}, columns);
  const std::vector<int> chosen = least_badness(words, best, names, lengths, room);
  t.set("least badness", total_badness(lengths, chosen, room));
  TracedPlane chosen_page = page(t, "least badness", room, static_cast<int>(chosen.size()));
  draw(chosen_page, names, lengths, chosen, room);
}

ALGOVIZ_TOPIC("dynamic-programming/knuth-plass", run)

}  // namespace
