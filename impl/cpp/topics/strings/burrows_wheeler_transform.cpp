// Burrows-Wheeler transform: sort the rotations of a text and keep the last column; undo it with the LF mapping.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char SENTINEL = '$';    // ends the text; sorts before every letter and occurs nowhere else
const int COUNT = 0, NEXT = 1;  // the rows of the table of counts

// Does the rotation that starts at a sort before the one that starts at b?
//
// The two are compared character by character, wrapping around the end of the text.
// The sentinel occurs once, so two different rotations always differ somewhere.
bool rotation_less(TracedText& text, int a, int b) {
  int n = text.size();
  for (int k = 0; k < n; k++) {
    if (!text.equal((a + k) % n, text, (b + k) % n)) return text.peek((a + k) % n) < text.peek((b + k) % n);
  }
  return false;
}

std::vector<std::string> numbers(int n) {
  std::vector<std::string> labels;
  for (int j = 0; j < n; j++) labels.push_back(std::to_string(j));
  return labels;
}

// The start of every rotation, in sorted order of the rotations: an insertion sort.
TracedGrid sort_rotations(TracedText& text, Tracer& t) {
  int n = text.size();
  TracedGrid order = t.table("order", {"start"}, numbers(n));
  for (int j = 0; j < n; j++) order.set(0, j, j);
  for (int i = 1; i < n; i++) {
    int start = order.get(0, i);
    int j = i - 1;
    while (j >= 0) {
      int other = order.get(0, j);
      if (!rotation_less(text, start, other)) break;
      order.set(0, j + 1, other);  // the larger rotation moves one place right
      j--;
    }
    order.set(0, j + 1, start);
  }
  return order;
}

// Write out the sorted rotations, one row each, and read their last characters.
TracedText transform(TracedText& text, TracedGrid& order, Tracer& t) {
  int n = text.size();
  const std::string& s = text.str();
  std::vector<TracedText> rows;
  for (int j = 0; j < n; j++) {
    int start = order.get(0, j);
    TracedText row = t.text("row " + std::to_string(j), s.substr(static_cast<std::size_t>(start)) + s.substr(0, static_cast<std::size_t>(start)));
    row.align(text, 0);
    rows.push_back(row);
  }
  TracedText last = t.text("last", "");
  for (int j = 0; j < n; j++) {
    char ch = rows[static_cast<std::size_t>(j)].get(n - 1);
    rows[static_cast<std::size_t>(j)].mark(n - 1, "done");
    last.append(std::string(1, ch));
  }
  return last;
}

// LF[j] is the row whose rotation is row j's rotation turned one step right.
//
// That rotation starts with row j's last character. Rows that start with the same
// character keep the order of the rows they come from, so LF[j] is where that
// character's block of rows starts, plus the number of the same character above
// row j in the last column: a counting sort of the last column.
TracedGrid lf_mapping(TracedText& last, Tracer& t) {
  int n = last.size();
  std::string alphabet = last.str();
  std::sort(alphabet.begin(), alphabet.end());
  alphabet.erase(std::unique(alphabet.begin(), alphabet.end()), alphabet.end());
  std::vector<std::string> labels;
  for (char ch : alphabet) labels.emplace_back(1, ch);
  TracedGrid counts = t.table("counts", {"count", "next"}, labels);
  for (int j = 0; j < n; j++) {
    int column = static_cast<int>(alphabet.find(last.get(j)));
    counts.set(COUNT, column, counts.value(COUNT, column) + 1);
  }
  int above = 0;  // rows that start with a smaller character
  for (int column = 0; column < static_cast<int>(alphabet.size()); column++) {
    counts.set(NEXT, column, above);
    above += counts.get(COUNT, column);
  }
  TracedGrid lf = t.table("lf", {"LF"}, numbers(n));
  for (int j = 0; j < n; j++) {
    int column = static_cast<int>(alphabet.find(last.get(j)));
    int row = counts.get(NEXT, column);
    lf.set(0, j, row);
    counts.set(NEXT, column, row + 1);
  }
  return lf;
}

// The characters of a list, untraced.
std::string spelled(TracedNode* head) {
  std::string out;
  for (TracedNode* node = head; node != nullptr; node = node->next()) out += static_cast<char>(node->peek());
  return out;
}

// Rebuild the text from its last character backwards.
//
// Row 0 starts with the sentinel, so its last character is the last letter of the text.
// LF leads to the row that starts with that letter, whose last character comes before it.
std::string inverse(TracedText& last, TracedGrid& lf, Tracer& t) {
  int n = last.size();
  TracedNodes decoded = t.nodes("decoded", "list");
  TracedNode* head = nullptr;
  int row = 0;
  for (int k = 0; k < n - 1; k++) {
    last.pointer("row", row);
    char ch = last.get(row);
    TracedNode* node = decoded.create(ch, std::string(1, ch));
    if (head != nullptr) node->set_next(head);  // each character goes in front of those after it
    head = node;
    row = lf.get(0, row);
  }
  last.pointer("row", -1);
  return spelled(head);
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Last column");
  TracedText text = t.text("text", input["text"].as_string());
  text.append(std::string(1, SENTINEL));
  TracedGrid order = sort_rotations(text, t);
  TracedText last = transform(text, order, t);
  t.note("The transform is " + last.str() + ": only this is stored");
  TracedGrid lf = lf_mapping(last, t);
  std::string decoded = inverse(last, lf, t);
  t.note("Following LF from row 0 spelled the text from its end: " + decoded);
}

ALGOVIZ_TOPIC("strings/burrows-wheeler-transform", run)

}  // namespace
