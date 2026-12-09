// SplitMix64, as specified in spec/trace-v1.md.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

namespace algoviz {

class Prng {
 public:
  explicit Prng(std::uint64_t seed) : state_(seed) {}

  std::uint64_t next_u64() {
    state_ += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = state_;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
  }

  // Uniform-enough integer in [0, bound).
  int next_int(int bound) { return static_cast<int>(next_u64() % static_cast<std::uint64_t>(bound)); }

  // Double in [0, 1).
  double next_double() { return static_cast<double>(next_u64() >> 11) * (1.0 / 9007199254740992.0); }

  // Approximately standard normal: the sum of twelve uniform numbers, minus six.
  double next_gaussian() {
    double total = 0.0;
    for (int k = 0; k < 12; ++k) total += next_double();
    return total - 6.0;
  }

  template <typename T>
  void shuffle(std::vector<T>& items) {
    for (int i = static_cast<int>(items.size()) - 1; i > 0; --i) {
      int j = next_int(i + 1);
      std::swap(items[i], items[j]);
    }
  }

 private:
  std::uint64_t state_;
};

}  // namespace algoviz
