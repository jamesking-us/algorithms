// Big integer arithmetic: add and multiply numbers of any length, one decimal digit at a time, carrying as on paper.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int CARRY = 0, ADDEND_X = 1, ADDEND_Y = 2, SUM = 3;  // the rows of the addition table
const int FACTOR_X = 0, FACTOR_Y = 1, PRODUCT = 2;  // the rows of the multiplication table

// A table with a column for each decimal place, the units on the right. The column headed k is worth 10^k.
// numbers[r] fills row r, written from the right; the other rows start blank.
TracedGrid digit_table(const std::vector<std::string>& rows, const std::vector<std::string>& numbers, int width,
                       Tracer& t) {
  Json::Array values;
  for (std::size_t r = 0; r < rows.size(); r++) {
    const std::string number = r < numbers.size() ? numbers[r] : "";
    const int blank = width - static_cast<int>(number.size());
    Json::Array row;
    for (int c = 0; c < width; c++) {
      if (c < blank) {
        row.emplace_back(nullptr);
      } else {
        const std::int64_t digit = number[static_cast<std::size_t>(c - blank)] - '0';
        row.emplace_back(digit);
      }
    }
    values.push_back(Json(std::move(row)));
  }
  std::vector<std::string> places;
  for (int k = width - 1; k >= 0; k--) {
    places.push_back(std::to_string(k));
  }
  return t.grid("digits", Json(Json::Object{{"values", Json(std::move(values))},
                                            {"row_labels", Json(rows)},
                                            {"col_labels", Json(places)}}));
}

// The number in a row of the table, without leading zeros or blanks.
std::string read_row(const TracedGrid& digits, int row) {
  std::string text;
  for (int c = 0; c < digits.cols(); c++) {
    if (!text.empty() || digits.value(row, c) != 0) {
      text += static_cast<char>('0' + digits.value(row, c));
    }
  }
  return text.empty() ? "0" : text;
}

// Return x + y. Both are strings of decimal digits.
std::string add(const std::string& x, const std::string& y, Tracer& t) {
  const int m = static_cast<int>(x.size());
  const int n = static_cast<int>(y.size());
  const int width = std::max(m, n) + 1;  // one more place for a final carry
  TracedGrid digits = digit_table({"carry", "x", "y", "x + y"}, {"", x, y}, width, t);
  int carry = 0;
  for (int k = 0; k < width - 1; k++) {  // place k, from the units up; its column is width - 1 - k
    const int column = width - 1 - k;
    int total = carry;
    if (k < m) {
      total += digits.get(ADDEND_X, column);
    }
    if (k < n) {
      total += digits.get(ADDEND_Y, column);
    }
    digits.set(SUM, column, total % 10);
    carry = total / 10;  // at most 9 + 9 + 1 = 19, so the carry is 0 or 1
    if (carry > 0) {
      digits.set(CARRY, column - 1, carry);  // written above the next place, as on paper
    }
  }
  if (carry > 0) {
    digits.set(SUM, 0, carry);
  }
  return read_row(digits, SUM);
}

// Return x × y by long multiplication: each digit of y times all of x, added into the product at its place.
std::string multiply(const std::string& x, const std::string& y, Tracer& t) {
  const int m = static_cast<int>(x.size());
  const int n = static_cast<int>(y.size());
  const int width = m + n;  // a product of an m-digit and an n-digit number has at most m + n digits
  TracedGrid digits = digit_table({"x", "y", "x × y"}, {x, y}, width, t);
  for (int j = 0; j < n; j++) {  // digit j of y, from the units up
    digits.mark(FACTOR_Y, width - 1 - j, "active");
    const int multiplier = digits.get(FACTOR_Y, width - 1 - j);
    int carry = 0;
    for (int i = 0; i < m; i++) {  // digit i of x times digit j of y belongs at place i + j
      const int column = width - 1 - (i + j);
      const int digit = digits.get(FACTOR_X, width - 1 - i);
      const int current = digits.get(PRODUCT, column);
      const int total = current + digit * multiplier + carry;  // at most 9 + 81 + 9 = 99
      digits.set(PRODUCT, column, total % 10);
      carry = total / 10;
      t.set("carry", carry);
    }
    digits.set(PRODUCT, width - 1 - (j + m), carry);  // place j + m has not been written yet: no addition needed
    digits.mark(FACTOR_Y, width - 1 - j, "idle");
  }
  t.set("carry", Json());
  return read_row(digits, PRODUCT);
}

void run(const Json& input, Tracer& t) {
  const std::string& x = input["x"].as_string();
  const std::string& y = input["y"].as_string();
  if (input["operation"].as_string() == "add") {
    const std::string result = add(x, y, t);
    t.note(x + " + " + y + " = " + result);
  } else {
    const std::string result = multiply(x, y, t);
    t.note(x + " × " + y + " = " + result);
  }
}

ALGOVIZ_TOPIC("mathematics/big-integer-arithmetic", run)

}  // namespace
