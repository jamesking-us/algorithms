// Sprague-Grundy theory for a subtraction game: a move takes one of a fixed set of amounts from a
// heap. The Grundy number of a heap is the mex (minimum excluded value) of the Grundy numbers one
// move away, and a sum of heaps is lost for the player to move exactly when the XOR of their Grundy
// numbers is 0.
#include "algoviz/topic.h"

// The Grundy number of every heap size from 0 to `largest`. Row n of the `reached` table
// shows which Grundy numbers the moves from a heap of n reach, and by which move.
static AvArray *grundy_numbers(const int *moves, int move_count, int largest, AvTracer *t) {
  AvArray *grundy = av_array(t, "grundy", AV_NEW(int, largest + 1), largest + 1);
  // A heap has at most move_count options, so its Grundy number is at most move_count.
  const int options = move_count;
  const char **rows = AV_NEW(const char *, largest + 1);
  const char **cols = AV_NEW(const char *, options + 1);
  for (int n = 0; n <= largest; n++) rows[n] = av_format("%d", n);
  for (int g = 0; g <= options; g++) cols[g] = av_format("%d", g);
  AvGrid *reached = av_table(t, "reached", rows, largest + 1, cols, options + 1);
  for (int n = 0; n <= largest; n++) {
    av_array_pointer(grundy, "n", n);
    bool *seen = AV_NEW(bool, options + 1);
    for (int k = 0; k < move_count; k++) {
      const int s = moves[k];
      if (s <= n) {
        const int g = av_array_get(grundy, n - s);  // the heap left after taking s
        if (!seen[g]) {
          seen[g] = true;
          av_grid_set_text(reached, n, g, av_format("-%d", s));
        }
      }
    }
    int mex = 0;
    while (seen[mex]) mex++;
    av_grid_mark(reached, n, mex, "target");
    av_array_set(grundy, n, mex);
    if (mex == 0) av_array_mark(grundy, n, "rejected");  // every move from here reaches a heap with Grundy number > 0
  }
  av_array_pointer(grundy, "n", -1);
  return grundy;
}

// XOR the Grundy numbers of the heaps. If the XOR is not 0, make a move that brings it to 0
// and return the heap it was made on; otherwise return -1: every move loses.
static int winning_move(const int *moves, int move_count, AvArray *heaps, AvArray *grundy, AvTracer *t) {
  int total = 0;
  for (int i = 0; i < av_array_size(heaps); i++) {
    const int size = av_array_get(heaps, i);
    const int g = av_array_get(grundy, size);
    total ^= g;
    av_set(t, "XOR", av_int(total));
  }
  if (total == 0) {
    av_note(t, "The XOR is 0: whatever the player to move does, the opponent can bring it back to 0. This is lost");
    return -1;
  }
  for (int i = 0; i < av_array_size(heaps); i++) {
    const int size = av_array_peek(heaps, i);
    const int g = av_array_peek(grundy, size);
    const int want = g ^ total;  // the Grundy number this heap must have to make the XOR 0
    if (want < g) {              // the mex property guarantees a move to every smaller Grundy number
      for (int k = 0; k < move_count; k++) {
        const int s = moves[k];
        if (s <= size && av_array_get(grundy, size - s) == want) {
          av_array_set(heaps, i, size - s);
          av_array_mark(heaps, i, "path");
          av_set(t, "XOR", av_int(0));
          av_notef(t, "Take %d from heap %d: its Grundy number goes from %d to %d and the XOR to 0", s, i, g, want);
          return i;
        }
      }
    }
  }
  return -1;  // unreachable when the XOR is not 0
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Mex");
  av_legend(t, "rejected", "Lost for the mover");
  av_legend(t, "path", "Winning move");
  const int *moves = av_as_ints(av_get(input, "moves"));
  const int move_count = av_len(av_get(input, "moves"));
  const int *sizes = av_as_ints(av_get(input, "heaps"));
  const int heap_count = av_len(av_get(input, "heaps"));
  AvArray *heaps = av_array(t, "heaps", sizes, heap_count);
  int largest = sizes[0];
  for (int i = 1; i < heap_count; i++) {
    if (sizes[i] > largest) largest = sizes[i];
  }
  AvArray *grundy = grundy_numbers(moves, move_count, largest, t);
  winning_move(moves, move_count, heaps, grundy, t);
}

ALGOVIZ_TOPIC("game-search/sprague-grundy", run);
