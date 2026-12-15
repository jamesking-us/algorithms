// Secret scanning by entropy: split each line into tokens and look for the ones that could be a key or a
// password. Two rules flag a token: it starts with a prefix that known kinds of key carry, or it is long
// and its characters are spread so evenly (high Shannon entropy per character) that it looks random.
// English words and identifiers repeat a few letters; random keys do not.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double LN2 = 0.6931471805599453;
const std::string SEPARATORS = " \t=:,;\"'()[]{}<>";  // what ends a token
constexpr int LENGTH = 0;  // the columns of the table
constexpr int DISTINCT = 1;
constexpr int ENTROPY = 2;
constexpr int PREFIX = 3;
constexpr int FLAGGED = 4;

// Shannon entropy in bits per character: the sum over the distinct characters of -p * log2(p), where p is
// the share of the token's characters that are that one.
double entropy(const std::string& token) {
  std::vector<int> counts(128, 0);
  for (const char ch : token) counts[static_cast<unsigned char>(ch)]++;
  double bits = 0.0;
  for (std::size_t code = 0; code < 128; code++) {
    if (counts[code] > 0) {
      const double p = static_cast<double>(counts[code]) / static_cast<double>(token.size());
      bits -= p * (fmath::log(p) / LN2);
    }
  }
  return bits;
}

// How many different characters the token uses.
int distinct(const std::string& token) {
  std::vector<bool> seen(128, false);
  int count = 0;
  for (const char ch : token) {
    if (!seen[static_cast<unsigned char>(ch)]) {
      seen[static_cast<unsigned char>(ch)] = true;
      count++;
    }
  }
  return count;
}

// The tokens of a line as (start, end) positions, end exclusive.
std::vector<std::pair<int, int>> tokens(const std::string& line) {
  std::vector<std::pair<int, int>> found;
  const int length = static_cast<int>(line.size());
  int start = -1;
  for (int i = 0; i <= length; i++) {
    if (i < length && SEPARATORS.find(line[static_cast<std::size_t>(i)]) == std::string::npos) {
      if (start < 0) start = i;
    } else if (start >= 0) {
      found.push_back({start, i});
      start = -1;
    }
  }
  return found;
}

class Scanner {
 public:
  Scanner(const std::string& first_line, std::vector<std::string> prefixes, int min_length, double threshold,
          Tracer& t)
      : prefixes_(std::move(prefixes)),
        min_length_(min_length),
        threshold_(threshold),
        t_(t),
        view_(t.text("line", first_line)),
        table_(t.table("candidates", std::vector<std::string>{}, {"length", "distinct", "entropy", "prefix", "flagged"})) {}

  int flagged() const { return static_cast<int>(flagged_.size()); }

  // Show the line, step through its tokens, and judge each one long enough to be a secret.
  void scan_line(int number, const std::string& line) {
    t_.set("line number", number);
    if (number > 1) view_.splice(0, view_.size(), line);
    for (const auto& [start, end] : tokens(line)) {
      const std::string token = line.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(end - start));
      const int length = end - start;
      view_.range("token", start, end - 1);
      if (length < min_length_) continue;
      const int row = table_.add_row(length <= 10 ? token : token.substr(0, 8) + "..");
      const double bits = entropy(token);
      table_.set(row, LENGTH, length);
      table_.set(row, DISTINCT, distinct(token));
      table_.set_real(row, ENTROPY, bits);
      const std::string reason = judge(token, bits);
      table_.set_text(row, PREFIX, reason == "prefix" ? "yes" : "no");
      if (reason == "pass") {
        table_.set_text(row, FLAGGED, "no");
        table_.mark(row, FLAGGED, "done");
      } else {
        table_.set_text(row, FLAGGED, "yes");
        table_.mark(row, FLAGGED, "rejected");
        for (int i = start; i < end; i++) view_.mark(i, "rejected");
        flagged_.push_back(token);
        t_.set("flagged", flagged());
      }
    }
    view_.range("token", 0, -1);
  }

  // Why the token is flagged ("prefix" or "entropy"), or "pass".
  std::string judge(const std::string& token, double bits) const {
    for (const std::string& prefix : prefixes_) {
      if (token.compare(0, prefix.size(), prefix) == 0) return "prefix";
    }
    if (bits >= threshold_) return "entropy";
    return "pass";
  }

 private:
  std::vector<std::string> prefixes_;
  int min_length_;    // shorter tokens are not looked at
  double threshold_;  // bits per character at which a long token is flagged
  Tracer& t_;
  TracedText view_;
  TracedGrid table_;
  std::vector<std::string> flagged_;
};

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Flagged");
  t.legend("done", "Passed");
  std::vector<std::string> lines;
  for (const Json& line : input["lines"].as_array()) lines.push_back(line.as_string());
  std::vector<std::string> prefixes;
  for (const Json& prefix : input["prefixes"].as_array()) prefixes.push_back(prefix.as_string());
  Scanner scanner(lines[0], prefixes, static_cast<int>(input["min_length"].as_int()), input["threshold"].as_double(),
                  t);
  t.set("flagged", 0);
  for (int number = 0; number < static_cast<int>(lines.size()); number++) {
    scanner.scan_line(number + 1, lines[static_cast<std::size_t>(number)]);
  }
  const int count = scanner.flagged();
  if (count == 0) {
    t.note("Nothing is flagged: the commit goes through");
  } else if (count == 1) {
    t.note("1 token is flagged: the commit is stopped until someone looks at it");
  } else {
    t.note(std::to_string(count) + " tokens are flagged: the commit is stopped until someone looks at them");
  }
}

ALGOVIZ_TOPIC("agents/secret-scanning", run)

}  // namespace
