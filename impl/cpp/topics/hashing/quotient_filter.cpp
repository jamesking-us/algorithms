// A quotient filter: a compact table of hash fingerprints that answers "was this word added?"
// with "definitely not" or "probably yes". Each fingerprint is split into a quotient, which picks
// a slot, and a remainder, which is stored; three bits per slot say where each remainder belongs.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kOccupied = 0;  // the rows of the table
constexpr int kContinuation = 1;
constexpr int kShifted = 2;
constexpr int kRemainder = 3;

// A number computed from every letter of the word.
std::int64_t hash_of(const std::string& word) {
  std::int64_t h = 0;
  for (char letter : word) {
    h = (h * 31 + static_cast<unsigned char>(letter)) & 0x7FFFFFFF;  // keep 31 bits: the same in every language
  }
  return h;
}

// The top `bits` bits of the word's hash, multiplied by a constant to mix the letters together.
int fingerprint_of(const std::string& word, int bits) {
  std::uint64_t mixed = static_cast<std::uint64_t>(hash_of(word)) * 2654435761ULL % 4294967296ULL;
  return static_cast<int>(mixed >> (32 - bits));
}

// x written in `width` binary digits.
std::string binary(int x, int width) {
  std::string digits;
  for (int k = width - 1; k >= 0; k--) {
    digits += ((x >> k) & 1) == 1 ? "1" : "0";
  }
  return digits;
}

std::vector<std::string> slot_labels(int size) {
  std::vector<std::string> labels;
  for (int slot = 0; slot < size; slot++) {
    labels.push_back(std::to_string(slot));
  }
  return labels;
}

// A set of words kept as fingerprints of q + r bits in 2^q slots.
//
// The top q bits of a fingerprint, its quotient, name its home slot; the slot stores only
// the low r bits, its remainder. Remainders with the same quotient sit together in a run, runs
// sit in order of quotient, and a run is pushed right when the slots it wants are taken. In each
// slot, `occupied` says some fingerprint has this slot as its home, `continuation` that the
// remainder here is not the first of its run, and `shifted` that it is not in its home slot.
class QuotientFilter {
 public:
  QuotientFilter(Tracer& t, int quotient_bits, int remainder_bits)
      : t_(&t),
        q_(quotient_bits),
        r_(remainder_bits),
        size_(1 << quotient_bits),
        slots_(t.table("slots", {"occupied", "continuation", "shifted", "remainder"}, slot_labels(1 << quotient_bits))) {
    t.legend("target", "Home slot");
    t.legend("path", "Run");
    t.legend("done", "Match");
  }

  // The word's quotient and remainder, shown in binary.
  std::pair<int, int> split(const std::string& word) {
    int fingerprint = fingerprint_of(word, q_ + r_);
    int quotient = fingerprint >> r_;
    int remainder = fingerprint & ((1 << r_) - 1);
    t_->set("fingerprint", word + ": " + binary(quotient, q_) + " " + binary(remainder, r_) + ", quotient " +
                               std::to_string(quotient) + ", remainder " + std::to_string(remainder));
    return {quotient, remainder};
  }

  // False means the word was never added. True means it probably was.
  bool might_contain(const std::string& word) {
    clear_marks();
    auto [quotient, remainder] = split(word);
    mark(kOccupied, quotient, "target");
    if (!bit(kOccupied, quotient)) {
      t_->note(word + ": definitely not added, because no fingerprint has slot " + std::to_string(quotient) +
               " as its home");
      return false;
    }
    int s = run_start(quotient);
    while (true) {
      mark(kRemainder, s, "path");
      if (slots_.get(kRemainder, s) == remainder) {
        mark(kRemainder, s, "done");
        t_->note(word + ": probably added, because its run holds remainder " + std::to_string(remainder));
        return true;
      }
      s = next(s);
      if (!bit(kContinuation, s)) {
        break;
      }
    }
    t_->note(word + ": definitely not added, because its run has no remainder " + std::to_string(remainder));
    return false;
  }

  // Store the word's fingerprint. Returns false if it is already there or no slot is free.
  bool add(const std::string& word) {
    clear_marks();
    auto [quotient, remainder] = split(word);
    mark(kOccupied, quotient, "target");
    if (count_ == size_) {
      t_->note("Every slot is taken: the filter is full");
      return false;
    }
    if (is_empty(quotient)) {
      slots_.set(kRemainder, quotient, remainder);
      write_bit(kOccupied, quotient, true);
      count_++;
      t_->note("Slot " + std::to_string(quotient) + " is empty: the remainder goes straight into its home");
      return true;
    }
    bool has_run = bit(kOccupied, quotient);
    write_bit(kOccupied, quotient, true);  // set first, so the walk below stops at this slot
    int s = run_start(quotient);
    if (has_run) {
      t_->note("Slot " + std::to_string(quotient) + " already has a run, starting at slot " + std::to_string(s) +
               ": the remainder joins its end");
      // Look along the run for the remainder, and add it after the run's last remainder.
      while (true) {
        mark(kRemainder, s, "path");
        if (slots_.get(kRemainder, s) == remainder) {
          t_->note("Remainder " + std::to_string(remainder) + " is already in the run: nothing to add");
          return false;
        }
        s = next(s);
        if (!bit(kContinuation, s)) {
          break;
        }
      }
    } else {
      t_->note("Slot " + std::to_string(quotient) + " gets a new run, at slot " + std::to_string(s) +
               ": after the runs of the home slots before it");
    }
    insert_at(s, remainder, has_run, s != quotient);
    count_++;
    return true;
  }

 private:
  bool bit(int row, int slot) { return slots_.get(row, slot) == 1; }

  // Set or clear one bit, writing only if it changes. A clear bit is shown empty.
  void write_bit(int row, int slot, bool on) {
    if (on && slots_.value(row, slot) == 0) {
      slots_.set(row, slot, 1);
    } else if (!on && slots_.value(row, slot) == 1) {
      slots_.clear(row, slot);
    }
  }

  // A slot holds no remainder exactly when all three of its bits are clear.
  bool is_empty(int slot) { return !bit(kOccupied, slot) && !bit(kContinuation, slot) && !bit(kShifted, slot); }

  int next(int slot) const { return (slot + 1) % size_; }

  // The slot where the run of `quotient` starts, or would start. Its occupied bit must be set.
  //
  // Walk back to the start of the cluster, the nearest slot whose remainder is not shifted.
  // From there, runs come in order of quotient: skip one run for each occupied slot passed
  // on the way forward to the home slot.
  int run_start(int quotient) {
    int b = quotient;
    while (bit(kShifted, b)) {
      b = (b + size_ - 1) % size_;
    }
    t_->set("cluster start", b);
    int s = b;
    while (b != quotient) {
      s = next(s);  // skip the rest of the run that starts at s
      while (bit(kContinuation, s)) {
        s = next(s);
      }
      b = next(b);  // and go on to the next home slot that has a run
      while (!bit(kOccupied, b)) {
        b = next(b);
      }
    }
    t_->set("run start", s);
    walked_ = true;
    return s;
  }

  // Put a remainder in slot s, first moving everything from s up to the next empty slot one to the right.
  void insert_at(int s, int remainder, bool continuation, bool shifted) {
    int e = s;
    while (!is_empty(e)) {
      e = next(e);
    }
    int last = (e + size_ - 1) % size_;
    if (last == s) {
      t_->note("Make room: move the remainder in slot " + std::to_string(s) + " one slot right");
    } else if (e != s) {
      t_->note("Make room: move the remainders in slots " + std::to_string(s) + " to " + std::to_string(last) +
               " one slot right");
    }
    int j = e;
    while (j != s) {
      int i = (j + size_ - 1) % size_;
      int moved = slots_.get(kRemainder, i);
      slots_.set(kRemainder, j, moved);
      write_bit(kContinuation, j, slots_.value(kContinuation, i) == 1);
      write_bit(kShifted, j, true);  // one slot further from its home than before
      j = i;
    }
    slots_.set(kRemainder, s, remainder);
    write_bit(kContinuation, s, continuation);
    write_bit(kShifted, s, shifted);
  }

  void mark(int row, int slot, std::string_view state) {
    slots_.mark(row, slot, state);
    int cell = row * size_ + slot;
    if (std::find(marked_.begin(), marked_.end(), cell) == marked_.end()) {
      marked_.push_back(cell);
    }
  }

  // Clear what the last operation marked and showed.
  void clear_marks() {
    for (int cell : marked_) {
      slots_.mark(cell / size_, cell % size_, "idle");
    }
    marked_.clear();
    if (walked_) {
      t_->set("cluster start", Json());
      t_->set("run start", Json());
      walked_ = false;
    }
  }

  Tracer* t_;
  int q_;
  int r_;
  int size_;
  TracedGrid slots_;
  int count_ = 0;
  std::vector<int> marked_;  // cells the last operation marked, as row * size + slot
  bool walked_ = false;      // whether the last operation showed where a cluster and a run start
};

void run(const Json& input, Tracer& t) {
  int quotient_bits = static_cast<int>(input["quotient_bits"].as_int());
  int remainder_bits = static_cast<int>(input["remainder_bits"].as_int());
  QuotientFilter words(t, quotient_bits, remainder_bits);
  std::vector<std::string> added;
  int width = quotient_bits + remainder_bits;
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    const std::string& word = operation[1].as_string();
    if (name == "add") {
      words.add(word);
      added.push_back(word);
    } else if (name == "query") {
      if (words.might_contain(word) && std::find(added.begin(), added.end(), word) == added.end()) {
        for (const std::string& other : added) {
          if (fingerprint_of(other, width) == fingerprint_of(word, width)) {
            t.note("A false positive: " + word + " was never added, but " + other + " has the same fingerprint");
            break;
          }
        }
      }
    }
  }
}

ALGOVIZ_TOPIC("hashing/quotient-filter", run)

}  // namespace
