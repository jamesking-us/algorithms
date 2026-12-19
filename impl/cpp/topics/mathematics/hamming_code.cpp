// Hamming code: four data bits protected by three parity bits, so that any single flipped bit can be
// found and put right. The parity bits sit at positions 1, 2 and 4; parity bit p covers every position
// whose number has p in its binary form. The checks that fail on arrival add up to the position of the
// flipped bit. An eighth bit, the parity of all the others, tells one flipped bit from two.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<int> kParity = {1, 2, 4};   // positions of the parity bits: the powers of two
const std::vector<int> kData = {3, 5, 6, 7};  // positions of the data bits: all the others
constexpr int kOverall = 8;                   // position of the extra parity bit of the extended code
enum Row { kBinary, kSent, kReceived, kDecoded };  // rows of the codeword table

std::vector<std::string> position_labels(bool extended) {
  std::vector<std::string> labels = {"1 p1", "2 p2", "3 d1", "4 p4", "5 d2", "6 d3", "7 d4"};
  if (extended) labels.emplace_back("8 p8");
  return labels;
}

std::vector<std::string> check_labels(bool extended) {
  std::vector<std::string> labels = {"check 1", "check 2", "check 4"};
  if (extended) labels.emplace_back("check all");
  return labels;
}

// One codeword on its way from sender to receiver. Positions count from 1; column c is position c + 1.
class Hamming {
 public:
  Hamming(bool extended, Tracer& t)
      : extended_(extended),
        t_(&t),
        length_(extended ? 8 : 7),
        word_(t.table("codeword", {"binary", "sent", "received", "decoded"}, position_labels(extended))),
        checks_(t.table("checks", check_labels(extended), {"fails"})) {
    for (int position = 1; position < 8; position++) {
      std::string digits;
      for (int p : {4, 2, 1}) digits += (position & p) ? '1' : '0';
      word_.set_text(kBinary, position - 1, digits);
    }
  }

  // Place the data bits, then set each parity bit so that the positions it covers hold an even number of 1s.
  std::vector<int> encode(const std::vector<int>& data) {
    for (std::size_t k = 0; k < kData.size(); k++) {
      word_.set(kSent, kData[k] - 1, data[k]);
    }
    for (int p : kParity) {
      std::vector<int> covered;
      for (int position = 1; position < 8; position++) {
        if ((position & p) && position != p) covered.push_back(position);
      }
      const int bit = parity(kSent, covered);
      word_.set(kSent, p - 1, bit);
    }
    if (extended_) {
      const int bit = parity(kSent, {1, 2, 3, 4, 5, 6, 7});
      word_.set(kSent, kOverall - 1, bit);
    }
    std::vector<int> sent;
    for (int c = 0; c < length_; c++) sent.push_back(word_.value(kSent, c));
    return sent;
  }

  // Copy the codeword to the receiver, flipping the bits at the given positions on the way.
  void transmit(const std::vector<int>& flips) {
    for (int c = 0; c < length_; c++) {
      word_.set(kReceived, c, word_.value(kSent, c));
    }
    for (int position : flips) {
      word_.set(kReceived, position - 1, 1 - word_.value(kReceived, position - 1));
      word_.mark(kReceived, position - 1, "target");
    }
  }

  // The data bits the receiver settles on, or nothing if it can tell that it cannot correct the word.
  std::optional<std::vector<int>> decode() {
    const int syndrome = this->syndrome();
    int wrong = syndrome;  // the position the decoder will flip back; 0 for none
    if (extended_) {
      const int odd = parity(kReceived, {1, 2, 3, 4, 5, 6, 7, 8});
      checks_.set(3, 0, odd);
      if (odd) {
        checks_.mark(3, 0, "target");
        if (syndrome == 0) wrong = kOverall;  // the three checks pass: the extra parity bit itself was hit
      } else if (syndrome != 0) {
        t_->note("The checks point at position " + std::to_string(syndrome) +
                 ", but the parity of all eight bits is even: two bits were flipped. Detected, not corrected");
        return std::nullopt;
      }
    }
    if (wrong == 0) {
      t_->note("Every check passes: the word is accepted as it is");
    } else if (wrong == kOverall) {
      t_->note("Only the parity of all eight bits is odd: bit 8 itself was flipped");
    } else {
      std::vector<std::string> failed;
      for (int p : kParity) {
        if (syndrome & p) failed.push_back(std::to_string(p));
      }
      const std::string at = std::to_string(syndrome);
      if (failed.size() == 1) {
        t_->note("Only check " + at + " fails: flip bit " + at + " back");
      } else {
        std::string sum = failed[0];
        for (std::size_t k = 1; k < failed.size(); k++) sum += " + " + failed[k];
        t_->note("The failing checks add up to " + sum + " = " + at + ": flip bit " + at + " back");
      }
    }
    for (int c = 0; c < length_; c++) {
      const int bit = word_.value(kReceived, c);
      word_.set(kDecoded, c, c == wrong - 1 ? 1 - bit : bit);
    }
    if (wrong != 0) word_.mark(kDecoded, wrong - 1, "done");
    std::vector<int> data;
    for (int position : kData) data.push_back(word_.value(kDecoded, position - 1));
    return data;
  }

 private:
  // 1 if an odd number of the given positions hold a 1.
  int parity(int row, const std::vector<int>& positions) {
    int odd = 0;
    for (int position : positions) {
      odd ^= word_.get(row, position - 1);
    }
    return odd;
  }

  // Run the three checks on the received word. The numbers of the checks that fail, added up.
  int syndrome() {
    int total = 0;
    for (std::size_t i = 0; i < kParity.size(); i++) {
      const int p = kParity[i];
      std::vector<int> covered;
      for (int position = 1; position < 8; position++) {
        if (position & p) covered.push_back(position);
      }
      const int fails = parity(kReceived, covered);
      checks_.set(static_cast<int>(i), 0, fails);
      if (fails) {
        checks_.mark(static_cast<int>(i), 0, "target");
        total += p;
      }
    }
    t_->set("syndrome", total);
    return total;
  }

  bool extended_;
  Tracer* t_;
  int length_;
  TracedGrid word_;
  TracedGrid checks_;
};

std::string bits(const std::vector<int>& values) {
  std::string text;
  for (int v : values) text += std::to_string(v);
  return text;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Flipped, or a failing check");
  t.legend("done", "Corrected");
  const std::vector<int> data = input["data"].as_int_vector();
  const std::vector<int> flips = input["flips"].as_int_vector();
  Hamming code(input["extended"].as_bool(), t);
  t.set("data", bits(data));
  t.note("Data bits go to positions 3, 5, 6 and 7. Each parity bit makes the positions it covers hold an even number of 1s");
  code.encode(data);
  if (!flips.empty()) {
    std::string which = "bit " + std::to_string(flips[0]);
    for (std::size_t k = 1; k < flips.size(); k++) which += " and bit " + std::to_string(flips[k]);
    t.note("In transit, noise flips " + which);
  } else {
    t.note("The word arrives as it was sent");
  }
  code.transmit(flips);
  const std::optional<std::vector<int>> decoded = code.decode();
  if (decoded) {
    t.set("decoded data", bits(*decoded));
    if (*decoded != data) {
      t.note("Decoded " + bits(*decoded) + ", but " + bits(data) +
             " was sent: with two flips the checks point at a third bit, and the decoder cannot know");
    }
  }
}

ALGOVIZ_TOPIC("mathematics/hamming-code", run)

}  // namespace
