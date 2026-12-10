// Sprague-Grundy theory for a subtraction game: a move takes one of a fixed set of amounts from a
// heap. The Grundy number of a heap is the mex (minimum excluded value) of the Grundy numbers one
// move away, and a sum of heaps is lost for the player to move exactly when the XOR of their Grundy
// numbers is 0.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The Grundy number of every heap size from 0 to `largest`. Row n of the `reached` table
// shows which Grundy numbers the moves from a heap of n reach, and by which move.
TracedArray grundy_numbers(const std::vector<int>& moves, int largest, Tracer& t) {
  TracedArray grundy = t.array("grundy", std::vector<int>(static_cast<std::size_t>(largest + 1), 0));
  // A heap has at most moves.size() options, so its Grundy number is at most moves.size().
  const int options = static_cast<int>(moves.size());
  std::vector<std::string> rows;
  std::vector<std::string> cols;
  for (int n = 0; n <= largest; n++) rows.push_back(std::to_string(n));
  for (int g = 0; g <= options; g++) cols.push_back(std::to_string(g));
  TracedGrid reached = t.table("reached", rows, cols);
  for (int n = 0; n <= largest; n++) {
    grundy.pointer("n", n);
    std::vector<bool> seen(static_cast<std::size_t>(options + 1), false);
    for (int s : moves) {
      if (s <= n) {
        int g = grundy.get(n - s);  // the heap left after taking s
        if (!seen[static_cast<std::size_t>(g)]) {
          seen[static_cast<std::size_t>(g)] = true;
          reached.set_text(n, g, "-" + std::to_string(s));
        }
      }
    }
    int mex = 0;
    while (seen[static_cast<std::size_t>(mex)]) mex++;
    reached.mark(n, mex, "target");
    grundy.set(n, mex);
    if (mex == 0) grundy.mark(n, "rejected");  // every move from here reaches a heap with Grundy number > 0
  }
  grundy.pointer("n", -1);
  return grundy;
}

// XOR the Grundy numbers of the heaps. If the XOR is not 0, make a move that brings it to 0
// and return the heap it was made on; otherwise return -1: every move loses.
int winning_move(const std::vector<int>& moves, TracedArray& heaps, TracedArray& grundy, Tracer& t) {
  int total = 0;
  for (int i = 0; i < heaps.size(); i++) {
    int size = heaps.get(i);
    int g = grundy.get(size);
    total ^= g;
    t.set("XOR", total);
  }
  if (total == 0) {
    t.note("The XOR is 0: whatever the player to move does, the opponent can bring it back to 0. This is lost");
    return -1;
  }
  for (int i = 0; i < heaps.size(); i++) {
    int size = heaps.peek(i);
    int g = grundy.peek(size);
    int want = g ^ total;  // the Grundy number this heap must have to make the XOR 0
    if (want < g) {        // the mex property guarantees a move to every smaller Grundy number
      for (int s : moves) {
        if (s <= size && grundy.get(size - s) == want) {
          heaps.set(i, size - s);
          heaps.mark(i, "path");
          t.set("XOR", 0);
          t.note("Take " + std::to_string(s) + " from heap " + std::to_string(i) + ": its Grundy number goes from " +
                 std::to_string(g) + " to " + std::to_string(want) + " and the XOR to 0");
          return i;
        }
      }
    }
  }
  return -1;  // unreachable when the XOR is not 0
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Mex");
  t.legend("rejected", "Lost for the mover");
  t.legend("path", "Winning move");
  std::vector<int> moves = input["moves"].as_int_vector();
  std::vector<int> sizes = input["heaps"].as_int_vector();
  TracedArray heaps = t.array("heaps", sizes);
  TracedArray grundy = grundy_numbers(moves, *std::max_element(sizes.begin(), sizes.end()), t);
  winning_move(moves, heaps, grundy, t);
}

ALGOVIZ_TOPIC("game-search/sprague-grundy", run)

}  // namespace
