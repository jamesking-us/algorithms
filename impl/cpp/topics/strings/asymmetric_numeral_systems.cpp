// Asymmetric numeral systems (rANS): the whole message lives in one integer, the state. Coding a
// symbol of frequency f out of a total M multiplies the state by about M / f, so it gains about
// log2(M / f) bits; renormalising shifts low bits out to a stream so the state stays small.
//
// The encoder works through the message backwards and the decoder pops the symbols off forwards,
// reading the shifted-out bits back in the opposite order, like a stack. Everything is integer
// arithmetic: frequencies out of a small total, a state below 2 * LOWER.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int FREQ = 0, START = 1, HUFFMAN = 2;  // the rows of the model
const int SCALE = 2;  // the state is kept in [LOWER, 2 * LOWER) with LOWER = SCALE * total

// The value in binary digits, most significant first.
std::string binary(int value) {
  std::string digits;
  while (value > 0) {
    digits.insert(digits.begin(), static_cast<char>('0' + value % 2));
    value /= 2;
  }
  return digits.empty() ? "0" : digits;
}

// The code length of each symbol in a Huffman code for these frequencies, for comparison.
//
// Merge the two lightest groups until one is left; every merge adds a bit to each symbol in
// them. Ties go to the group that comes first.
std::vector<int> huffman_lengths(const std::vector<int>& freqs) {
  std::vector<std::vector<int>> groups;
  for (int s = 0; s < static_cast<int>(freqs.size()); s++) groups.push_back({s});
  std::vector<int> weights = freqs;
  std::vector<int> lengths(freqs.size(), 0);
  while (groups.size() > 1) {
    int a = 0;
    for (int g = 1; g < static_cast<int>(groups.size()); g++) {
      if (weights[g] < weights[a]) a = g;
    }
    int b = a == 0 ? 1 : 0;
    for (int g = 0; g < static_cast<int>(groups.size()); g++) {
      if (g != a && weights[g] < weights[b]) b = g;
    }
    int first = std::min(a, b), second = std::max(a, b);
    for (int s : groups[a]) lengths[s]++;
    for (int s : groups[b]) lengths[s]++;
    groups[first].insert(groups[first].end(), groups[second].begin(), groups[second].end());
    weights[first] += weights[second];
    groups.erase(groups.begin() + second);
    weights.erase(weights.begin() + second);
  }
  for (int& length : lengths) length = std::max(length, 1);
  return lengths;
}

// Each symbol's frequency, where its slots start, and its Huffman code length.
TracedGrid build_model(const std::string& symbols, const std::vector<int>& freqs, Tracer& t) {
  std::vector<std::string> labels;
  for (char ch : symbols) labels.emplace_back(1, ch);
  TracedGrid model = t.table("model", {"freq", "start", "Huffman bits"}, labels);
  std::vector<int> lengths = huffman_lengths(freqs);
  int below = 0;
  for (int column = 0; column < static_cast<int>(symbols.size()); column++) {
    model.set(FREQ, column, freqs[column]);
    model.set(START, column, below);
    model.set(HUFFMAN, column, lengths[column]);
    below += freqs[column];
  }
  return model;
}

// Push the symbols onto the state, last symbol first. Returns the final state.
int encode(TracedText& message, const std::string& symbols, TracedGrid& model, int total, TracedText& slots,
           TracedText& state, TracedText& bits, Tracer& t) {
  int lower = SCALE * total;
  int x = lower;
  for (int i = message.size() - 1; i >= 0; i--) {
    int column = static_cast<int>(symbols.find(message.get(i)));
    int f = model.get(FREQ, column);
    int start = model.get(START, column);
    // Renormalise: shift bits out until coding the symbol will land in [lower, 2 * lower).
    while (x >= 2 * SCALE * f) {
      int bit = x % 2;
      x /= 2;
      state.remove(state.size() - 1);
      bits.append(std::to_string(bit));
    }
    // The symbol's x-th slot: x / f full rounds of the total, then slot x % f of its own.
    x = (x / f) * total + start + x % f;
    state.splice(0, state.size(), binary(x));
    slots.pointer("slot", x % total);
    t.set("state", x);
    message.mark(i, "done");
  }
  return x;
}

// Pop the symbols off the state, first symbol first, reading bits back in from the end of the stream.
int decode(int x, int count, const std::string& symbols, TracedGrid& model, int total, TracedText& slots,
           TracedText& state, TracedText& bits, TracedText& decoded, Tracer& t) {
  int lower = SCALE * total;
  for (int k = 0; k < count; k++) {
    int slot = x % total;
    slots.pointer("slot", slot);
    char symbol = slots.get(slot);  // the slot says which symbol was pushed last
    int column = static_cast<int>(symbols.find(symbol));
    int f = model.get(FREQ, column);
    int start = model.get(START, column);
    x = f * (x / total) + slot - start;
    state.splice(0, state.size(), binary(x));
    decoded.append(std::string(1, symbol));
    while (x < lower) {
      int bit = bits.peek(bits.size() - 1) - '0';
      bits.remove(bits.size() - 1);
      x = 2 * x + bit;
      state.append(std::to_string(bit));
    }
    t.set("state", x);
  }
  return x;
}

// The number to two decimal places, written the same way in every language.
std::string decimal(double value) {
  int hundredths = static_cast<int>(value * 100.0 + 0.5);
  return std::to_string(hundredths / 100) + "." + std::to_string(hundredths % 100 / 10) +
         std::to_string(hundredths % 10);
}

void run(const Json& input, Tracer& t) {
  std::string symbols = input["symbols"].as_string();
  std::vector<int> freqs = input["freqs"].as_int_vector();
  t.legend("done", "Coded");
  TracedGrid model = build_model(symbols, freqs, t);
  int total = 0;
  for (int f : freqs) total += f;
  std::string all_slots;
  for (int s = 0; s < static_cast<int>(symbols.size()); s++) {
    all_slots += std::string(static_cast<std::size_t>(freqs[s]), symbols[s]);
  }
  TracedText slots = t.text("slots", all_slots);
  TracedText message = t.text("message", input["message"].as_string());
  TracedText state = t.text("state", binary(SCALE * total));
  TracedText bits = t.text("bits", "");
  t.set("state", SCALE * total);
  int x = encode(message, symbols, model, total, slots, state, bits, t);

  // Sizes: the bits shifted out, plus the final state without its leading 1, which is always there.
  int state_bits = static_cast<int>(binary(SCALE * total).size()) - 1;
  int ans = bits.size() + state_bits;
  int huffman = 0;
  double entropy = 0.0;
  for (char ch : message.str()) {
    int column = static_cast<int>(symbols.find(ch));
    huffman += model.value(HUFFMAN, column);
    entropy += (fmath::log(total) - fmath::log(freqs[column])) / fmath::log(2.0);
  }
  t.set("rANS bits", ans);
  t.set("Huffman bits", huffman);
  t.set("entropy", decimal(entropy));
  t.note(std::to_string(message.size()) + " symbols: " + std::to_string(bits.size()) + " bits shifted out and " +
         std::to_string(state_bits) + " for the state, " + std::to_string(ans) + " in all; Huffman needs " +
         std::to_string(huffman) + ", the entropy is " + decimal(entropy));

  TracedText decoded = t.text("decoded", "");
  x = decode(x, message.size(), symbols, model, total, slots, state, bits, decoded, t);
  t.note("The state is back at " + std::to_string(x) + ", where encoding began, and every bit has been read back");
}

ALGOVIZ_TOPIC("strings/asymmetric-numeral-systems", run)

}  // namespace
