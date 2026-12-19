// Compressed posting lists: the sorted ids of the documents that contain a word, stored as the
// gaps between them, and those gaps written with variable-byte or Elias-gamma codes. Two lists are
// intersected by merging, or by galloping through the long one when the other is short. Last, the
// first list is split into blocks of 2^b ids and each block stored the cheaper way, as a sorted
// array of offsets or as a bitmap, as Roaring bitmaps do.
#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int ID = 0, GAP = 1, VBYTE = 2, GAMMA = 3;  // the rows of a posting list's table
const int KIND = 0, BITS = 1;  // the first columns of the containers table; offsets or bitmap bits follow
const int WINDOW = 24;  // the stream shows only its last bits, so that a long list stays readable

// Variable-byte: seven bits of the number per byte, the eighth says whether another byte follows.
int vbyte_bits(int gap) {
  int size = 8;
  while (gap >= 128) {
    gap /= 128;
    size += 8;
  }
  return size;
}

// Elias gamma: the number in binary, after as many 0s as it has digits after the first.
std::string gamma_code(int gap) {
  std::string digits;
  while (gap > 0) {
    digits.insert(digits.begin(), static_cast<char>('0' + gap % 2));
    gap /= 2;
  }
  return std::string(digits.size() - 1, '0') + digits;
}

// A table with the ids in its first row; the gaps and their code sizes are filled in by `encode`.
TracedGrid posting_table(const std::string& word, const std::vector<int>& ids, Tracer& t) {
  Json::Array empty(ids.size(), Json());
  Json::Array columns;
  for (std::size_t i = 0; i < ids.size(); i++) columns.emplace_back(std::to_string(i));
  Json spec(Json::Object{{"values", Json(Json::Array{Json(ids), Json(empty), Json(empty), Json(empty)})},
                         {"row_labels", Json(Json::Array{"id", "gap", "vbyte bits", "gamma bits"})},
                         {"col_labels", Json(columns)}});
  return t.grid(word, spec);
}

// Write each id as its gap from the one before, and size the gap in both codes.
void encode(const std::string& word, TracedGrid& table, TracedText& stream, Tracer& t) {
  stream.clear();
  int previous = 0;
  int vbyte = 0;
  int gamma = 0;
  for (int i = 0; i < table.cols(); i++) {
    int doc = table.get(ID, i);
    int gap = doc - previous;
    previous = doc;
    table.set(GAP, i, gap);
    table.set(VBYTE, i, vbyte_bits(gap));
    std::string code = gamma_code(gap);
    table.set(GAMMA, i, static_cast<int>(code.size()));
    int overflow = std::min(stream.size(), stream.size() + static_cast<int>(code.size()) - WINDOW);
    if (overflow > 0) stream.remove(0, overflow);  // the oldest bits scroll off the front
    stream.append(code);
    vbyte += vbyte_bits(gap);
    gamma += static_cast<int>(code.size());
  }
  t.note(word + ": " + std::to_string(table.cols()) + " ids take " + std::to_string(32 * table.cols()) +
         " bits as 32-bit numbers, " + std::to_string(vbyte) + " as variable bytes, " + std::to_string(gamma) +
         " in Elias gamma");
}

// Walk both lists together, always advancing the one with the smaller id.
std::vector<int> merge(TracedGrid& a, TracedGrid& b, Tracer& t) {
  std::vector<int> found;
  int comparisons = 0;
  int i = 0;
  int j = 0;
  while (i < a.cols() && j < b.cols()) {
    int x = a.get(ID, i);
    int y = b.get(ID, j);
    comparisons++;
    t.set("comparisons", comparisons);
    if (x == y) {
      a.mark(ID, i, "target");
      b.mark(ID, j, "target");
      found.push_back(x);
      i++;
      j++;
    } else if (x < y) {
      i++;
    } else {
      j++;
    }
  }
  t.note("Merging: " + std::to_string(comparisons) + " comparisons, at most one per id of the two lists");
  return found;
}

// For each id of the short list, look ahead in the long one 1, 2, 4, 8 ... places, then binary search.
std::vector<int> gallop(TracedGrid& long_list, TracedGrid& short_list, Tracer& t) {
  std::vector<int> found;
  int probes = 0;
  int lo = 0;  // everything in the long list before lo is smaller than the ids still to find
  int n = long_list.cols();
  for (int j = 0; j < short_list.cols(); j++) {
    int y = short_list.get(ID, j);
    int below = lo - 1;  // the last position known to hold an id smaller than y
    int step = 1;
    int high = n;  // the first position known to hold an id of at least y, or n
    while (lo + step - 1 < n) {
      int probe = lo + step - 1;
      probes++;
      long_list.mark(ID, probe, "visited");
      if (long_list.get(ID, probe) >= y) {
        high = probe;
        break;
      }
      below = probe;
      step *= 2;
    }
    int left = below + 1;
    int right = high;
    while (left < right) {
      int middle = (left + right) / 2;
      probes++;
      long_list.mark(ID, middle, "visited");
      if (long_list.get(ID, middle) >= y) {
        right = middle;
      } else {
        left = middle + 1;
      }
    }
    t.set("probes", probes);
    if (left < n && long_list.value(ID, left) == y) {
      long_list.mark(ID, left, "target");
      found.push_back(y);
      lo = left + 1;
    } else {
      lo = left;
    }
  }
  t.note("Galloping: " + std::to_string(probes) + " probes of the long list");
  return found;
}

// Split the ids into blocks of 2^b and store each block as an array of offsets or as a bitmap.
void containers(const std::string& word, TracedGrid& table, int block_bits, Tracer& t) {
  int size = 1 << block_bits;
  std::vector<std::string> columns = {"kind", "bits"};
  for (int offset = 0; offset < size; offset++) columns.push_back(std::to_string(offset));
  TracedGrid store = t.table(word + " containers", std::vector<std::string>{}, columns);
  int total = 0;
  int i = 0;
  while (i < table.cols()) {
    int block = table.value(ID, i) / size;
    std::vector<int> members;
    while (i < table.cols() && table.value(ID, i) / size == block) {
      members.push_back(table.value(ID, i) % size);
      i++;
    }
    int row = store.add_row(std::to_string(block * size) + "-" + std::to_string(block * size + size - 1));
    // An array costs b bits per id, a bitmap one bit per possible id: take the smaller.
    int count = static_cast<int>(members.size());
    if (count * block_bits <= size) {
      store.set_text(row, KIND, "array");
      store.set(row, BITS, count * block_bits);
      for (int k = 0; k < count; k++) store.set(row, BITS + 1 + k, members[static_cast<std::size_t>(k)]);
      total += count * block_bits;
    } else {
      store.set_text(row, KIND, "bitmap");
      store.set(row, BITS, size);
      for (int offset : members) store.set(row, BITS + 1 + offset, 1);
      total += size;
    }
  }
  t.note(std::to_string(store.rows()) + " containers hold the " + std::to_string(table.cols()) + " ids of " + word +
         " in " + std::to_string(total) + " bits");
}

std::string join(const std::vector<int>& values) {
  std::string out;
  for (std::size_t i = 0; i < values.size(); i++) out += (i > 0 ? ", " : "") + std::to_string(values[i]);
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "In both");
  t.legend("visited", "Probed");
  const Json& first = input["lists"][0];
  const Json& second = input["lists"][1];
  TracedGrid a = posting_table(first["word"].as_string(), first["ids"].as_int_vector(), t);
  TracedGrid b = posting_table(second["word"].as_string(), second["ids"].as_int_vector(), t);
  TracedText stream = t.text("gamma stream", "");
  encode(first["word"].as_string(), a, stream, t);
  encode(second["word"].as_string(), b, stream, t);
  std::vector<int> found = merge(a, b, t);
  TracedGrid& long_list = a.cols() >= b.cols() ? a : b;
  TracedGrid& short_list = a.cols() >= b.cols() ? b : a;
  std::vector<int> again = gallop(long_list, short_list, t);
  if (again != found) throw std::logic_error("galloping and merging disagree");
  t.set("in both", found.empty() ? std::string("none") : join(found));
  containers(first["word"].as_string(), a, static_cast<int>(input["block_bits"].as_int()), t);
}

ALGOVIZ_TOPIC("searching/compressed-posting-lists", run)

}  // namespace
