// Content-defined chunking: cut a stream of bytes into chunks where the content says so, not every
// so many bytes. A rolling hash of the last few bytes is kept as the scan moves along, and a chunk ends
// wherever the low bits of that hash are all zero, subject to a smallest and a largest chunk size. Chunks
// are stored under their hash, so a chunk seen before costs nothing. Insert one byte into the data and
// fixed-size chunks all shift and change; content-defined cuts stay where the bytes that caused them are,
// and only the chunk around the edit is new.
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int BASE = 31;  // the rolling hash treats the window as a number written in this base
const int MODULUS = 65521;  // and keeps it below this prime

int length(const std::string& text) { return static_cast<int>(text.size()); }
int count(const std::vector<std::string>& chunks) { return static_cast<int>(chunks.size()); }
int byte_at(const std::string& data, int i) { return static_cast<unsigned char>(data[static_cast<std::size_t>(i)]); }

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (const char ch : text) {
    h ^= static_cast<unsigned char>(ch);
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits.
std::string hex4(std::uint32_t h) {
  const std::uint32_t folded = (h >> 16) ^ (h % 65536);
  const std::string digits = "0123456789abcdef";
  std::string out;
  for (int shift = 12; shift >= 0; shift -= 4) out += digits[(folded >> shift) % 16];
  return out;
}

// End a chunk: data[start:end]. On the strip a bar goes in after it; the strip already holds one bar for
// every earlier chunk.
void cut(TracedText& strip, std::vector<std::string>& chunks, const std::string& data, int start, int end) {
  strip.insert(end + count(chunks), "|");
  chunks.push_back(data.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(end - start)));
}

// Cut every `size` bytes.
std::vector<std::string> fixed_size(const std::string& data, int size, TracedText& strip) {
  std::vector<std::string> chunks;
  int start = 0;
  while (start < length(data)) {
    const int end = std::min(start + size, length(data));
    cut(strip, chunks, data, start, end);
    start = end;
  }
  return chunks;
}

// Cut after each byte at which the hash of the last `window` bytes has no bit of `mask` set, but never
// before a chunk has `smallest` bytes, and always when it has `largest`.
std::vector<std::string> content_defined(const std::string& data, int window, int mask, int smallest, int largest,
                                         TracedText& strip, Tracer& t) {
  std::vector<std::string> chunks;
  int top = 1;  // BASE to the power window - 1: the weight of the byte that leaves the window
  for (int k = 0; k < window - 1; k++) top = (top * BASE) % MODULUS;
  int h = 0;
  int start = 0;
  for (int i = 0; i < length(data); i++) {
    if (i >= window) {  // the oldest byte leaves the window
      h = (h + MODULUS - (byte_at(data, i - window) * top) % MODULUS) % MODULUS;
    }
    h = (h * BASE + byte_at(data, i)) % MODULUS;  // the new byte enters
    strip.range("window", std::max(i - window + 1, start) + count(chunks), i + count(chunks));
    t.set("window hash", h);
    const int size = i + 1 - start;
    if (size >= largest || (size >= smallest && (h & mask) == 0) || i + 1 == length(data)) {
      cut(strip, chunks, data, start, i + 1);
      start = i + 1;
    }
  }
  strip.range("window", 0, -1);
  return chunks;
}

bool holds(const std::vector<std::uint32_t>& stored, std::uint32_t h) {
  return std::find(stored.begin(), stored.end(), h) != stored.end();
}

// Look each chunk up in the store by its hash. Return how many bytes are in chunks the store does not
// have, which is what a backup or a transfer of the new version costs.
int store_again(const std::vector<std::string>& chunks, const std::vector<std::uint32_t>& stored, TracedText& strip,
                Tracer& t) {
  int new_bytes = 0;
  int at = 0;  // where the chunk starts on the strip
  for (const std::string& chunk : chunks) {
    const std::uint32_t h = fnv1a(chunk);
    t.set("chunk", chunk);
    t.set("chunk hash", hex4(h));
    const bool known = holds(stored, h);
    if (!known) new_bytes += length(chunk);
    for (int k = 0; k < length(chunk); k++) strip.mark(at + k, known ? "done" : "target");
    at += length(chunk) + 1;
  }
  return new_bytes;
}

int new_chunks(const std::vector<std::string>& chunks, const std::vector<std::uint32_t>& stored) {
  int fresh = 0;
  for (const std::string& chunk : chunks) {
    if (!holds(stored, fnv1a(chunk))) fresh++;
  }
  return fresh;
}

std::vector<std::uint32_t> hashes(const std::vector<std::string>& chunks) {
  std::vector<std::uint32_t> stored;
  for (const std::string& chunk : chunks) stored.push_back(fnv1a(chunk));
  return stored;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Chunk already stored");
  t.legend("target", "New chunk: has to be stored");
  const std::string before = input["before"].as_string();
  const std::string after = input["after"].as_string();
  const int size = static_cast<int>(input["fixed_size"].as_int());
  const int window = static_cast<int>(input["window"].as_int());
  const int mask = static_cast<int>(input["mask"].as_int());
  const int smallest = static_cast<int>(input["min_size"].as_int());
  const int largest = static_cast<int>(input["max_size"].as_int());
  const bool edited = !after.empty();
  TracedText fixed_before = t.text("fixed, before", before);
  std::optional<TracedText> fixed_after;
  if (edited) fixed_after = t.text("fixed, after", after);
  TracedText content_before = t.text("content, before", before);
  std::optional<TracedText> content_after;
  if (edited) content_after = t.text("content, after", after);

  std::vector<std::string> chunks = fixed_size(before, size, fixed_before);
  t.set("fixed-size chunks", count(chunks));
  int fixed_cost = 0;
  if (fixed_after) {
    const std::vector<std::uint32_t> stored = hashes(chunks);
    const std::vector<std::string> again = fixed_size(after, size, *fixed_after);
    fixed_cost = store_again(again, stored, *fixed_after, t);
    const int fixed_new = new_chunks(again, stored);
    t.note("Cut every " + std::to_string(size) + " bytes, the store lacks " + std::to_string(fixed_new) + " of the " +
           std::to_string(count(again)) + " chunks of the new version: " + std::to_string(fixed_cost) + " of its " +
           std::to_string(length(after)) + " bytes have to be stored again");
  }

  chunks = content_defined(before, window, mask, smallest, largest, content_before, t);
  t.set("content-defined chunks", count(chunks));
  if (!content_after) {
    int forced = 0;
    int shortest = length(before);  // no chunk is longer than the data, and with no data both are 0
    int longest = 0;
    for (const std::string& chunk : chunks) {
      if (length(chunk) == largest) forced++;
      shortest = std::min(shortest, length(chunk));
      longest = std::max(longest, length(chunk));
    }
    t.note("The same " + std::to_string(length(before)) + " bytes cut where the data says so: " +
           std::to_string(count(chunks)) + " chunks, between " + std::to_string(shortest) + " and " +
           std::to_string(longest) + " bytes long. Chunks cut only because they reached the largest " +
           "size allowed, " + std::to_string(largest) + ": " + std::to_string(forced));
    return;
  }
  const std::vector<std::uint32_t> stored = hashes(chunks);
  const std::vector<std::string> again = content_defined(after, window, mask, smallest, largest, *content_after, t);
  const int cost = store_again(again, stored, *content_after, t);
  const int fresh = new_chunks(again, stored);
  t.note("Cut by content, the store lacks " + std::to_string(fresh) + " of the " + std::to_string(count(again)) +
         " chunks: " + std::to_string(cost) + " of " + std::to_string(length(after)) +
         " bytes have to be stored again, against " + std::to_string(fixed_cost) + " with fixed-size chunks");
}

ALGOVIZ_TOPIC("developer-tools/content-defined-chunking", run)

}  // namespace
