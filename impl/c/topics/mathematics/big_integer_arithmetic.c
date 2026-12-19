// Big integer arithmetic: add and multiply numbers of any length, one decimal digit at a time, carrying as on paper.
#include <string.h>

#include "algoviz/topic.h"

enum { CARRY = 0, ADDEND_X = 1, ADDEND_Y = 2, SUM = 3 };  // the rows of the addition table
enum { FACTOR_X = 0, FACTOR_Y = 1, PRODUCT = 2 };  // the rows of the multiplication table

// A table with a column for each decimal place, the units on the right. The column headed k is worth 10^k.
// numbers[r] fills row r, written from the right; the other rows start blank.
static AvGrid *digit_table(const char *const *rows, int nrows, const char *const *numbers, int nnumbers, int width,
                           AvTracer *t) {
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  for (int r = 0; r < nrows; r++) {
    const char *number = r < nnumbers ? numbers[r] : "";
    const int blank = width - (int)strlen(number);
    AvJson *row = av_json_push(values, av_json(av_json_array()));
    for (int c = 0; c < width; c++) {
      if (c < blank) {
        av_json_push(row, av_null());
      } else {
        const long long digit = number[c - blank] - '0';
        av_json_push(row, av_int(digit));
      }
    }
  }
  AvStrs places = {0};
  for (int k = width - 1; k >= 0; k--) {
    av_push(&places, av_format("%d", k));
  }
  av_json_put(spec, "row_labels", av_str_list(rows, nrows));
  av_json_put(spec, "col_labels", av_str_list(places.items, places.len));
  return av_grid(t, "digits", spec);
}

// The number in a row of the table, without leading zeros or blanks.
static const char *read_row(const AvGrid *digits, int row) {
  char *text = AV_NEW(char, av_grid_cols(digits) + 2);
  int length = 0;
  for (int c = 0; c < av_grid_cols(digits); c++) {
    if (length > 0 || av_grid_value(digits, row, c) != 0) {
      text[length++] = (char)('0' + av_grid_value(digits, row, c));
    }
  }
  return length == 0 ? "0" : text;
}

// Return x + y. Both are strings of decimal digits.
static const char *add(const char *x, const char *y, AvTracer *t) {
  const int m = (int)strlen(x);
  const int n = (int)strlen(y);
  const int width = (m > n ? m : n) + 1;  // one more place for a final carry
  AvGrid *digits =
      digit_table(((const char *[]){"carry", "x", "y", "x + y"}), 4, ((const char *[]){"", x, y}), 3, width, t);
  int carry = 0;
  for (int k = 0; k < width - 1; k++) {  // place k, from the units up; its column is width - 1 - k
    const int column = width - 1 - k;
    int total = carry;
    if (k < m) {
      total += av_grid_get(digits, ADDEND_X, column);
    }
    if (k < n) {
      total += av_grid_get(digits, ADDEND_Y, column);
    }
    av_grid_set(digits, SUM, column, total % 10);
    carry = total / 10;  // at most 9 + 9 + 1 = 19, so the carry is 0 or 1
    if (carry > 0) {
      av_grid_set(digits, CARRY, column - 1, carry);  // written above the next place, as on paper
    }
  }
  if (carry > 0) {
    av_grid_set(digits, SUM, 0, carry);
  }
  return read_row(digits, SUM);
}

// Return x × y by long multiplication: each digit of y times all of x, added into the product at its place.
static const char *multiply(const char *x, const char *y, AvTracer *t) {
  const int m = (int)strlen(x);
  const int n = (int)strlen(y);
  const int width = m + n;  // a product of an m-digit and an n-digit number has at most m + n digits
  AvGrid *digits = digit_table(((const char *[]){"x", "y", "x × y"}), 3, ((const char *[]){x, y}), 2, width, t);
  for (int j = 0; j < n; j++) {  // digit j of y, from the units up
    av_grid_mark(digits, FACTOR_Y, width - 1 - j, "active");
    const int multiplier = av_grid_get(digits, FACTOR_Y, width - 1 - j);
    int carry = 0;
    for (int i = 0; i < m; i++) {  // digit i of x times digit j of y belongs at place i + j
      const int column = width - 1 - (i + j);
      const int digit = av_grid_get(digits, FACTOR_X, width - 1 - i);
      const int current = av_grid_get(digits, PRODUCT, column);
      const int total = current + digit * multiplier + carry;  // at most 9 + 81 + 9 = 99
      av_grid_set(digits, PRODUCT, column, total % 10);
      carry = total / 10;
      av_set(t, "carry", av_int(carry));
    }
    av_grid_set(digits, PRODUCT, width - 1 - (j + m), carry);  // place j + m has not been written yet: no addition needed
    av_grid_mark(digits, FACTOR_Y, width - 1 - j, "idle");
  }
  av_set(t, "carry", av_null());
  return read_row(digits, PRODUCT);
}

static void run(const AvJson *input, AvTracer *t) {
  const char *x = av_get_str(input, "x");
  const char *y = av_get_str(input, "y");
  if (strcmp(av_get_str(input, "operation"), "add") == 0) {
    const char *result = add(x, y, t);
    av_notef(t, "%s + %s = %s", x, y, result);
  } else {
    const char *result = multiply(x, y, t);
    av_notef(t, "%s × %s = %s", x, y, result);
  }
}

ALGOVIZ_TOPIC("mathematics/big-integer-arithmetic", run);
