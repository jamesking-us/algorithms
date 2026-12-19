// Burrows-Wheeler transform: sort the rotations of a text and keep the last column; undo it with the LF mapping.
#include "algoviz/topic.h"

static const char SENTINEL = '$';  // ends the text; sorts before every letter and occurs nowhere else
enum { COUNT = 0, NEXT = 1 };      // the rows of the table of counts

// Does the rotation that starts at a sort before the one that starts at b?
//
// The two are compared character by character, wrapping around the end of the text.
// The sentinel occurs once, so two different rotations always differ somewhere.
static bool rotation_less(AvText *text, int a, int b) {
  int n = av_text_size(text);
  for (int k = 0; k < n; k++) {
    if (!av_text_equal(text, (a + k) % n, text, (b + k) % n)) {
      return (unsigned char)av_text_peek(text, (a + k) % n) < (unsigned char)av_text_peek(text, (b + k) % n);
    }
  }
  return false;
}

static const char **numbers(int n) {
  const char **labels = AV_NEW(const char *, n);
  for (int j = 0; j < n; j++) labels[j] = av_format("%d", j);
  return labels;
}

// The start of every rotation, in sorted order of the rotations: an insertion sort.
static AvGrid *sort_rotations(AvText *text, AvTracer *t) {
  int n = av_text_size(text);
  AvGrid *order = av_table(t, "order", ((const char *[]){"start"}), 1, numbers(n), n);
  for (int j = 0; j < n; j++) av_grid_set(order, 0, j, j);
  for (int i = 1; i < n; i++) {
    int start = av_grid_get(order, 0, i);
    int j = i - 1;
    while (j >= 0) {
      int other = av_grid_get(order, 0, j);
      if (!rotation_less(text, start, other)) break;
      av_grid_set(order, 0, j + 1, other);  // the larger rotation moves one place right
      j--;
    }
    av_grid_set(order, 0, j + 1, start);
  }
  return order;
}

// Write out the sorted rotations, one row each, and read their last characters.
static AvText *transform(AvText *text, AvGrid *order, AvTracer *t) {
  int n = av_text_size(text);
  const char *s = av_text_str(text);
  AvText **rows = AV_NEW(AvText *, n);
  for (int j = 0; j < n; j++) {
    int start = av_grid_get(order, 0, j);
    AvText *row = av_text(t, av_format("row %d", j), av_format("%s%.*s", s + start, start, s));
    av_text_align(row, text, 0);
    rows[j] = row;
  }
  AvText *last = av_text(t, "last", "");
  for (int j = 0; j < n; j++) {
    char ch = av_text_get(rows[j], n - 1);
    av_text_mark(rows[j], n - 1, "done");
    av_text_append(last, av_format("%c", ch));
  }
  return last;
}

static int compare_chars(const void *a, const void *b) {
  return (int)*(const unsigned char *)a - (int)*(const unsigned char *)b;
}

// LF[j] is the row whose rotation is row j's rotation turned one step right.
//
// That rotation starts with row j's last character. Rows that start with the same
// character keep the order of the rows they come from, so LF[j] is where that
// character's block of rows starts, plus the number of the same character above
// row j in the last column: a counting sort of the last column.
static AvGrid *lf_mapping(AvText *last, AvTracer *t) {
  int n = av_text_size(last);
  char *alphabet = av_strdup(av_text_str(last));
  av_sort(alphabet, n, 1, compare_chars);
  int size = 0;
  for (int k = 0; k < n; k++) {
    if (size == 0 || alphabet[size - 1] != alphabet[k]) alphabet[size++] = alphabet[k];
  }
  alphabet[size] = '\0';
  const char **labels = AV_NEW(const char *, size);
  for (int k = 0; k < size; k++) labels[k] = av_format("%c", alphabet[k]);
  AvGrid *counts = av_table(t, "counts", ((const char *[]){"count", "next"}), 2, labels, size);
  for (int j = 0; j < n; j++) {
    int column = (int)(strchr(alphabet, av_text_get(last, j)) - alphabet);
    av_grid_set(counts, COUNT, column, av_grid_value(counts, COUNT, column) + 1);
  }
  int above = 0;  // rows that start with a smaller character
  for (int column = 0; column < size; column++) {
    av_grid_set(counts, NEXT, column, above);
    above += av_grid_get(counts, COUNT, column);
  }
  AvGrid *lf = av_table(t, "lf", ((const char *[]){"LF"}), 1, numbers(n), n);
  for (int j = 0; j < n; j++) {
    int column = (int)(strchr(alphabet, av_text_get(last, j)) - alphabet);
    int row = av_grid_get(counts, NEXT, column);
    av_grid_set(lf, 0, j, row);
    av_grid_set(counts, NEXT, column, row + 1);
  }
  return lf;
}

// The characters of a list, untraced.
static const char *spelled(AvNode *head) {
  const char *out = "";
  for (AvNode *node = head; node != NULL; node = av_node_next(node)) out = av_format("%s%c", out, (char)av_node_peek(node));
  return out;
}

// Rebuild the text from its last character backwards.
//
// Row 0 starts with the sentinel, so its last character is the last letter of the text.
// LF leads to the row that starts with that letter, whose last character comes before it.
static const char *inverse(AvText *last, AvGrid *lf, AvTracer *t) {
  int n = av_text_size(last);
  AvNodes *decoded = av_nodes(t, "decoded", "list");
  AvNode *head = NULL;
  int row = 0;
  for (int k = 0; k < n - 1; k++) {
    av_text_pointer(last, "row", row);
    char ch = av_text_get(last, row);
    AvNode *node = av_nodes_create_label(decoded, ch, av_format("%c", ch));
    if (head != NULL) av_node_set_next(node, head);  // each character goes in front of those after it
    head = node;
    row = av_grid_get(lf, 0, row);
  }
  av_text_pointer(last, "row", -1);
  return spelled(head);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Last column");
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  av_text_append(text, av_format("%c", SENTINEL));
  AvGrid *order = sort_rotations(text, t);
  AvText *last = transform(text, order, t);
  av_notef(t, "The transform is %s: only this is stored", av_text_str(last));
  AvGrid *lf = lf_mapping(last, t);
  const char *decoded = inverse(last, lf, t);
  av_notef(t, "Following LF from row 0 spelled the text from its end: %s", decoded);
}

ALGOVIZ_TOPIC("strings/burrows-wheeler-transform", run);
