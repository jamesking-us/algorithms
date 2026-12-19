// A CPU cache: memory is read in blocks of a few words, and the cache keeps a few blocks close to the
// processor. An address splits into a tag, a set index and an offset: the block may only go into the lines of
// its set, and when they are all taken the line least recently used is replaced. The same addresses run
// through a direct-mapped cache (one line per set), set-associative caches and a fully associative one, and
// every miss is classified: compulsory (the block was never read before), capacity (even the fully
// associative cache had evicted it) or conflict (only the set it maps to was too small).
#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Outcome { kHits, kCompulsory, kCapacity, kConflict };  // columns of the misses table
const std::array<std::string, 4> kStates = {"done", "frontier", "target", "rejected"};  // how each outcome is marked
enum Column { kTag, kWords, kUsed };  // columns of the cache table

struct Access {
  bool hit;
  int line;     // the line that holds the block now
  int evicted;  // the tag that line held before, -1 if it was empty or the access hit
};

// `lines` lines of `block` words, grouped into sets of `ways` lines. A block may only go into the set numbered
// (block number mod sets); within the set a miss replaces the line least recently used.
class Cache {
 public:
  Cache(int lines, int ways, int block)
      : ways_(ways), sets_(lines / ways), block_(block), tag_(static_cast<std::size_t>(lines), -1),
        used_(static_cast<std::size_t>(lines), -1) {}

  int tag_of(int address) const { return address / block_ / sets_; }
  int set_of(int address) const { return address / block_ % sets_; }
  int offset_of(int address) const { return address % block_; }

  // Read the word at `address` at time `now`.
  Access access(int address, int now) {
    const int tag = tag_of(address);
    const int first = set_of(address) * ways_;
    int victim = first;
    for (int line = first; line < first + ways_; line++) {
      const auto at = static_cast<std::size_t>(line);
      if (tag_[at] == tag) {
        used_[at] = now;
        return {true, line, -1};
      }
      if (used_[at] < used_[static_cast<std::size_t>(victim)]) {
        victim = line;  // an empty line has never been used, so it goes first
      }
    }
    const auto at = static_cast<std::size_t>(victim);
    const int evicted = tag_[at];
    tag_[at] = tag;
    used_[at] = now;
    return {false, victim, evicted};
  }

 private:
  int ways_;
  int sets_;
  int block_;
  std::vector<int> tag_;   // line w of set s is line s * ways + w; -1 while it holds nothing
  std::vector<int> used_;  // when each line was last used
};

std::vector<std::string> line_names(int lines, int ways) {
  const int sets = lines / ways;
  std::vector<std::string> names;
  for (int s = 0; s < sets; s++) {
    for (int w = 0; w < ways; w++) {
      if (ways == 1) {
        names.push_back("set " + std::to_string(s));
      } else if (sets == 1) {
        names.push_back("way " + std::to_string(w));
      } else {
        names.push_back("set " + std::to_string(s) + " way " + std::to_string(w));
      }
    }
  }
  return names;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Hit");
  t.legend("frontier", "Compulsory miss");
  t.legend("target", "Capacity miss");
  t.legend("rejected", "Conflict miss");
  const int block = static_cast<int>(input["block"].as_int());
  const int lines = static_cast<int>(input["lines"].as_int());
  const int shown_ways = static_cast<int>(input["ways"].as_int());
  const std::vector<int> addresses = input["addresses"].as_int_vector();
  std::vector<int> associativity = {1};
  while (associativity.back() < lines) associativity.push_back(associativity.back() * 2);
  std::vector<std::string> names;
  std::vector<Cache> caches;
  int shown = 0;  // the cache drawn line by line
  for (std::size_t k = 0; k < associativity.size(); k++) {
    const int ways = associativity[k];
    names.push_back(ways == 1 ? "direct-mapped" : std::to_string(ways) + "-way");
    caches.emplace_back(lines, ways, block);
    if (ways == shown_ways) shown = static_cast<int>(k);
  }
  const int rows = static_cast<int>(caches.size());
  const std::set<int> touched = [&] {
    std::set<int> numbers;
    for (int address : addresses) numbers.insert(address / block);
    return numbers;
  }();
  const std::vector<int> blocks(touched.begin(), touched.end());  // the blocks the program touches
  std::vector<std::string> block_names;
  for (int number : blocks) block_names.push_back("block " + std::to_string(number));
  std::vector<std::string> offsets;
  for (int k = 0; k < block; k++) offsets.push_back("+" + std::to_string(k));
  TracedGrid memory = t.table("memory", block_names, offsets);
  for (int row = 0; row < static_cast<int>(blocks.size()); row++) {
    for (int k = 0; k < block; k++) memory.set(row, k, blocks[static_cast<std::size_t>(row)] * block + k);
  }
  TracedGrid table = t.table("cache", line_names(lines, shown_ways), {"tag", "words", "last use"});
  TracedGrid counts = t.table("misses", names, {"hits", "compulsory", "capacity", "conflict"});
  std::vector<std::array<int, 4>> tally(static_cast<std::size_t>(rows), {0, 0, 0, 0});
  for (int row = 0; row < rows; row++) {
    for (int column = 0; column < 4; column++) counts.set(row, column, 0);
  }
  std::set<int> seen;  // blocks read at least once
  std::array<bool, 4> explained = {false, false, false, false};
  const int count = static_cast<int>(addresses.size());
  for (int now = 0; now < count; now++) {
    const int address = addresses[static_cast<std::size_t>(now)];
    const Cache& view = caches[static_cast<std::size_t>(shown)];
    const int tag = view.tag_of(address);
    const int index = view.set_of(address);
    t.set("address", std::to_string(address) + " = tag " + std::to_string(tag) + ", set " + std::to_string(index) +
                         ", offset " + std::to_string(view.offset_of(address)));
    const int number = address / block;
    const bool first_time = seen.insert(number).second;
    std::vector<Access> results;
    for (Cache& cache : caches) results.push_back(cache.access(address, now));
    const bool held = results.back().hit;  // did the fully associative cache, the last, still hold the block?
    std::vector<int> kinds;
    for (int row = 0; row < rows; row++) {
      int kind;
      if (results[static_cast<std::size_t>(row)].hit) {
        kind = kHits;
      } else if (first_time) {
        kind = kCompulsory;
      } else if (!held) {
        kind = kCapacity;
      } else {
        kind = kConflict;
      }
      kinds.push_back(kind);
      auto& cell = tally[static_cast<std::size_t>(row)][static_cast<std::size_t>(kind)];
      cell++;
      counts.set(row, kind, cell);
    }
    const Access& result = results[static_cast<std::size_t>(shown)];
    const int kind = kinds[static_cast<std::size_t>(shown)];
    const std::string state = kStates[static_cast<std::size_t>(kind)];
    if (!result.hit) {
      table.set(result.line, kTag, tag);
      table.set_text(result.line, kWords, std::to_string(number * block) + "-" + std::to_string(number * block + block - 1));
    }
    table.set(result.line, kUsed, now);
    table.mark(result.line, kTag, state);
    const int block_row = static_cast<int>(std::find(blocks.begin(), blocks.end(), number) - blocks.begin());
    memory.mark(block_row, view.offset_of(address), state);
    if (kind != kHits && !explained[static_cast<std::size_t>(kind)]) {
      explained[static_cast<std::size_t>(kind)] = true;
      const std::string name = std::to_string(number);
      if (kind == kCompulsory) {
        t.note("Block " + name + " has never been read: a compulsory miss brings in all " + std::to_string(block) +
               " words, " + std::to_string(number * block) + " to " + std::to_string(number * block + block - 1));
      } else if (kind == kCapacity) {
        t.note("Block " + name + " was read before and evicted: even a fully associative cache of " +
               std::to_string(lines) + " lines would have lost it. A capacity miss");
      } else {
        t.note("Block " + name + " was pushed out of set " + std::to_string(index) +
               " by other blocks that map to it, though a fully associative cache of the same size still holds it: "
               "a conflict miss. It replaces tag " + std::to_string(result.evicted));
      }
    }
  }
  std::string summary;
  for (int row = 0; row < rows; row++) {
    if (row > 0) summary += ", ";
    summary += names[static_cast<std::size_t>(row)] + " " + std::to_string(tally[static_cast<std::size_t>(row)][kHits]);
  }
  t.note("Hits out of " + std::to_string(count) + ": " + summary);
}

ALGOVIZ_TOPIC("systems/cache-simulator", run)

}  // namespace
