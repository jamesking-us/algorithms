// Knuth-Plass line breaking: split a paragraph into lines of a given width so that the lines are as even as
// possible, instead of filling each line as full as it will go.
//
// A line of words i..j-1 is as long as their letters plus one space between each pair. Its badness is the
// square of the room left over, except on the last line, which may end short for free. First fit puts each
// word on the current line if it fits and starts a new line if not. Least badness tries every place to
// break: best[j], the least total badness of a paragraph that ends a line after word j, is the smallest
// best[i] + badness(i, j) over every line i..j-1 that fits.
#include "algoviz/topic.h"

// Alternate lines of a layout in these colours.
static const char *const LINE_STATES[2] = {"frontier", "tree"};

// The width of a line holding words i..j-1, with one space between neighbours.
static int line_width(const int *lengths, int i, int j) {
  int width = j - i - 1;
  for (int k = i; k < j; k++) width += lengths[k];
  return width;
}

// The square of the space left on a line; the last line may end short for free.
static int badness(int width, int room, bool last) { return last ? 0 : (room - width) * (room - width); }

// Fill each line as far as it will go. Returns the index after the last word of every line.
static AvInts first_fit(AvArray *words, int room) {
  AvInts breaks = {0};
  int start = 0;
  int width = 0;
  for (int k = 0; k < av_array_size(words); k++) {
    const int length = av_array_get(words, k);
    if (k > start && width + 1 + length > room) {
      av_push(&breaks, k);  // word k does not fit: the line ends before it
      start = k;
      width = length;
    } else {
      width = k == start ? length : width + 1 + length;
    }
    av_array_range(words, "line", start, k);
  }
  av_push(&breaks, av_array_size(words));
  av_array_range(words, "line", 1, 0);
  return breaks;
}

// Fill best[j] for every j by trying each line that can end after word j. Returns the chosen line ends.
static AvInts least_badness(AvArray *words, AvGrid *best, const char *const *names, const int *lengths, int n,
                            int room) {
  int *starts = AV_NEW(int, n + 1);  // where the last line of the best paragraph up to j begins
  av_grid_set(best, 0, 0, 0);
  for (int j = 1; j <= n; j++) {
    av_array_pointer(words, "line ends", j - 1);
    int choice = -1;
    int lowest = 0;
    for (int i = j - 1; i >= 0; i--) {  // longer and longer last lines, until one no longer fits
      const int width = line_width(lengths, i, j);
      if (width > room) break;
      av_array_range(words, "line", i, j - 1);
      const int cost = av_grid_get(best, 0, i) + badness(width, room, j == n);
      if (choice < 0 || cost < lowest) {
        choice = i;
        lowest = cost;
      }
    }
    av_grid_set(best, 0, j, lowest);
    starts[j] = choice;
    av_grid_set_text(best, 1, j, names[choice]);
  }
  av_array_range(words, "line", 1, 0);
  av_array_pointer(words, "line ends", -1);
  AvInts breaks = {0};
  int j = n;
  while (j > 0) {  // follow the choices back from the end
    av_grid_mark(best, 0, j, "path");
    av_push(&breaks, j);
    j = starts[j];
  }
  av_grid_mark(best, 0, 0, "path");
  for (int lo = 0, hi = breaks.len - 1; lo < hi; lo++, hi--) {
    int x = breaks.items[lo];
    breaks.items[lo] = breaks.items[hi];
    breaks.items[hi] = x;
  }
  return breaks;
}

static int total_badness(const int *lengths, int n, AvInts breaks, int room) {
  int total = 0;
  int start = 0;
  for (int k = 0; k < breaks.len; k++) {
    const int end = breaks.items[k];
    total += badness(line_width(lengths, start, end), room, end == n);
    start = end;
  }
  return total;
}

// Set the paragraph on the page: a box for each word, and the room left over on each line shaded.
static void draw(AvPlane *page, const char *const *names, const int *lengths, int n, AvInts breaks, int room) {
  int start = 0;
  for (int line = 0; line < breaks.len; line++) {
    const int end = breaks.items[line];
    const double y = -(double)line;
    double x = 0;
    for (int k = start; k < end; k++) {
      const double length = lengths[k];
      av_plane_filled_path(page, av_format("word %d", k + 1),
                           ((double[]){x, y - 0.3, x + length, y - 0.3, x + length, y + 0.3, x, y + 0.3}), 4,
                           LINE_STATES[line % 2]);
      av_plane_add_labelled(page, x + length / 2.0, y, names[k], "dot");
      x += length + 1;
    }
    x -= 1;
    if (end < n && x < room) {
      const double margin = room;
      av_plane_filled_path(page, av_format("room %d", line + 1),
                           ((double[]){x, y - 0.3, margin, y - 0.3, margin, y + 0.3, x, y + 0.3}), 4, "rejected");
    }
    start = end;
  }
}

static AvPlane *page(AvTracer *t, const char *id, int room, int lines) {
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(-1));
  av_json_put(spec, "x_max", av_int(room + 1));
  av_json_put(spec, "y_min", av_int(-lines));
  av_json_put(spec, "y_max", av_int(1));
  AvPlane *plane = av_plane(t, id, spec);
  const double margin = room;
  av_plane_path(plane, "margin", ((double[]){margin, 0.6, margin, 0.4 - lines}), 2, false, "target");
  return plane;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Room left over");
  av_legend(t, "target", "Right margin");
  AvStrs names = {0};
  const char *text = av_get_str(input, "text");
  const char *from = text;
  while (true) {
    const char *space = strchr(from, ' ');
    if (space == NULL) {
      av_push(&names, av_strdup(from));
      break;
    }
    av_push(&names, av_format("%.*s", (int)(space - from), from));
    from = space + 1;
  }
  const int n = names.len;
  const int room = (int)av_get_int(input, "width");
  int *lengths = AV_NEW(int, n);
  for (int k = 0; k < n; k++) lengths[k] = (int)strlen(names.items[k]);
  AvArray *words = av_labelled_array(t, "words", lengths, n, names.items);
  av_set(t, "width", av_int(room));

  av_note(t, "First fit: put each word on the current line if it fits there");
  const AvInts greedy = first_fit(words, room);
  av_set(t, "first fit badness", av_int(total_badness(lengths, n, greedy, room)));
  AvPlane *greedy_page = page(t, "first fit", room, greedy.len);
  draw(greedy_page, names.items, lengths, n, greedy, room);

  av_note(t, "Least badness: best[j] is the least total badness of the paragraph up to a line ending after word j");
  const char **columns = AV_NEW(const char *, n + 1);
  columns[0] = "start";
  for (int k = 0; k < n; k++) columns[k + 1] = names.items[k];
  AvGrid *best = av_table(t, "best", ((const char *[]){"badness", "line starts"}), 2, columns, n + 1);
  const AvInts chosen = least_badness(words, best, names.items, lengths, n, room);
  av_set(t, "least badness", av_int(total_badness(lengths, n, chosen, room)));
  AvPlane *chosen_page = page(t, "least badness", room, chosen.len);
  draw(chosen_page, names.items, lengths, n, chosen, room);
}

ALGOVIZ_TOPIC("dynamic-programming/knuth-plass", run);
