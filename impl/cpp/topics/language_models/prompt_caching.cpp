// Prompt caching: every request of an agent session re-sends the whole prompt, block after block.
// The cache remembers the prefixes of earlier requests by their hash. The longest prefix found there
// is billed at the cheap read rate, the rest at the write rate, and the new prefix is stored for the
// next request. An entry that is not read again within the time to live expires.
//
// No language model runs here: the requests are scripted, and a block's text is a short label that
// stands for its content. The prices are illustrative.
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr std::uint32_t kFnvOffset = 2166136261u;
constexpr std::uint32_t kFnvPrime = 16777619u;

constexpr int kKey = 0, kTokens = 1, kExpires = 2, kReads = 3;         // the columns of the cache table
constexpr int kRead = 0, kWritten = 1, kCost = 2, kUncached = 3;      // the rows of the bill

struct Block {
  std::string name;
  std::string text;
  int tokens = 0;
};

struct Request {
  int at = 0;
  std::vector<Block> blocks;
};

struct Prices {
  int input = 0;
  int cache_write = 0;
  int cache_read = 0;
};

// Carry the 32-bit FNV-1a hash `h` on over the characters of `text`.
std::uint32_t fnv1a(std::uint32_t h, const std::string& text) {
  for (unsigned char ch : text) {
    h ^= ch;
    h *= kFnvPrime;
  }
  return h;
}

// keys[k] is the hash of blocks 0..k together: change one block and every later key changes.
std::vector<std::uint32_t> prefix_keys(const std::vector<Block>& blocks) {
  std::vector<std::uint32_t> keys;
  std::uint32_t h = kFnvOffset;
  for (const Block& block : blocks) {
    h = fnv1a(h, block.name + ":" + block.text + "\n");
    keys.push_back(h);
  }
  return keys;
}

// The last four hexadecimal digits of a key, to show in a cell.
std::string short_key(std::uint32_t key) {
  const std::string digits = "0123456789abcdef";
  std::string text;
  for (int shift = 12; shift >= 0; shift -= 4) {
    text += digits[(key >> shift) & 15u];
  }
  return text;
}

// Stored prefixes by key. Each lives `ttl` minutes after it was last written or read.
class PromptCache {
 public:
  PromptCache(int ttl, Tracer& t) : ttl_(ttl), entries_(t.table("cache", {}, {"key", "tokens", "expires", "reads"})) {}

  // Drop every entry whose time has run out.
  void expire(int now) {
    for (std::size_t row = 0; row < keys_.size(); row++) {
      auto live = row_of_.find(keys_[row]);
      if (live != row_of_.end() && live->second == static_cast<int>(row) && expires_[row] <= now) {
        row_of_.erase(live);
        entries_.mark(static_cast<int>(row), kExpires, "rejected");
      }
    }
  }

  // Is this prefix stored? Reading it keeps it alive for another `ttl`.
  bool read(std::uint32_t key, int now) {
    auto found = row_of_.find(key);
    if (found == row_of_.end()) return false;
    int row = found->second;
    expires_[static_cast<std::size_t>(row)] = now + ttl_;
    reads_[static_cast<std::size_t>(row)]++;
    entries_.set(row, kExpires, expires_[static_cast<std::size_t>(row)]);
    entries_.set(row, kReads, reads_[static_cast<std::size_t>(row)]);
    return true;
  }

  // Store a new prefix.
  void write(std::uint32_t key, int tokens, int now, const std::string& label) {
    int row = entries_.add_row(label);
    row_of_[key] = row;
    keys_.push_back(key);
    expires_.push_back(now + ttl_);
    reads_.push_back(0);
    entries_.set_text(row, kKey, short_key(key));
    entries_.set(row, kTokens, tokens);
    entries_.set(row, kExpires, now + ttl_);
    entries_.set(row, kReads, 0);
  }

 private:
  int ttl_;
  TracedGrid entries_;
  std::map<std::uint32_t, int> row_of_;  // key -> row of the live entry
  std::vector<std::uint32_t> keys_;      // by row
  std::vector<int> expires_;             // by row
  std::vector<int> reads_;               // by row
};

// Bill every request with the cache. Return the total cost with it and without it.
std::pair<int, int> serve(const std::vector<Request>& requests, const Prices& prices, int ttl, Tracer& t) {
  const std::vector<Block>* longest = &requests[0].blocks;
  for (const Request& request : requests) {
    if (request.blocks.size() > longest->size()) longest = &request.blocks;
  }
  std::vector<std::string> positions;
  for (std::size_t k = 0; k < longest->size(); k++) {
    positions.push_back(std::to_string(k + 1) + " " + (*longest)[k].name);
  }
  std::vector<std::string> numbers;
  for (std::size_t c = 0; c < requests.size(); c++) numbers.push_back(std::to_string(c + 1));
  TracedGrid prompt = t.table("prompt", positions, numbers);
  TracedGrid bill = t.table("bill", {"tokens read", "tokens written", "cost", "cost uncached"}, numbers);
  PromptCache cache(ttl, t);
  TracedPlot chart = t.plot("total cost", {"with cache", "without cache"}, "request", "cost");
  int total = 0;
  int total_uncached = 0;
  int tokens_read = 0;
  int tokens_sent = 0;
  for (int c = 0; c < static_cast<int>(requests.size()); c++) {
    const Request& request = requests[static_cast<std::size_t>(c)];
    int now = request.at;
    const std::vector<Block>& blocks = request.blocks;
    int count = static_cast<int>(blocks.size());
    t.set("minute", now);
    cache.expire(now);
    for (int k = 0; k < count; k++) {
      prompt.set(k, c, blocks[static_cast<std::size_t>(k)].tokens);
    }
    std::vector<std::uint32_t> keys = prefix_keys(blocks);

    // The longest stored prefix: try the whole request first, then one block fewer each time.
    int hit = count;
    while (hit > 0) {
      prompt.get(hit - 1, c);
      if (cache.read(keys[static_cast<std::size_t>(hit - 1)], now)) break;
      hit--;
    }
    int read = 0;
    int written = 0;
    for (int k = 0; k < count; k++) {
      if (k < hit) {
        read += blocks[static_cast<std::size_t>(k)].tokens;
        prompt.mark(k, c, "done");
      } else {
        written += blocks[static_cast<std::size_t>(k)].tokens;
        prompt.mark(k, c, "frontier");
      }
    }
    if (hit < count) {
      cache.write(keys.back(), read + written, now, "request " + std::to_string(c + 1));
    }
    if (hit == 0 && c > 0) {
      t.note("Request " + std::to_string(c + 1) + ": no stored prefix matches, not even the first block alone. All " +
             std::to_string(written) + " tokens are written again");
    }

    int cost = read * prices.cache_read + written * prices.cache_write;
    int uncached = (read + written) * prices.input;
    bill.set(kRead, c, read);
    bill.set(kWritten, c, written);
    bill.set(kCost, c, cost);
    bill.set(kUncached, c, uncached);
    total += cost;
    total_uncached += uncached;
    tokens_read += read;
    tokens_sent += read + written;
    chart.add("with cache", c + 1, total);
    chart.add("without cache", c + 1, total_uncached);
    t.set("cache hit rate", std::to_string(100 * tokens_read / tokens_sent) + "%");
  }
  t.set("total cost", total);
  t.set("total cost uncached", total_uncached);
  return {total, total_uncached};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Cache read");
  t.legend("frontier", "Cache write");
  t.legend("rejected", "Expired");
  std::vector<Request> requests;
  for (const Json& item : input["requests"].as_array()) {
    Request request;
    request.at = static_cast<int>(item["at"].as_int());
    for (const Json& block : item["blocks"].as_array()) {
      request.blocks.push_back({block[0].as_string(), block[1].as_string(), static_cast<int>(block[2].as_int())});
    }
    requests.push_back(request);
  }
  Prices prices;
  prices.input = static_cast<int>(input["prices"]["input"].as_int());
  prices.cache_write = static_cast<int>(input["prices"]["cache_write"].as_int());
  prices.cache_read = static_cast<int>(input["prices"]["cache_read"].as_int());
  serve(requests, prices, static_cast<int>(input["ttl"].as_int()), t);
}

ALGOVIZ_TOPIC("language-models/prompt-caching", run)

}  // namespace
