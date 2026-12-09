// Lamport's bakery algorithm: mutual exclusion for n threads from plain reads and writes. A thread
// takes a number one larger than any it can see, then waits until every thread with a smaller
// (number, thread) pair is done. The `choosing` flag makes a thread wait for anyone still picking
// a number. A seeded scheduler interleaves the threads one atomic step at a time.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kChoosing = 0;  // columns of the shared table
constexpr int kNumber = 1;
// Where each thread is in its loop.
enum At { kOutside, kReading, kTaking, kChosen, kWaitChoosing, kWaitNumber, kInside, kDone };
constexpr int kMaxSteps = 400;  // the scheduler stops here even if some thread has not finished

// The next thread from j on that is not thread i itself.
int after(int i, int j) { return j == i ? j + 1 : j; }

// Does thread j, holding `other`, go before thread i, holding `mine`? Lower numbers go
// first, and equal numbers are ordered by thread.
bool goes_first(int other, int j, int mine, int i) { return other != 0 && (other < mine || (other == mine && j < i)); }

void mark_row(TracedGrid& shared, int i, std::string_view state) {
  shared.mark(i, kChoosing, state);
  shared.mark(i, kNumber, state);
}

// Run n threads that each enter the critical section `rounds` times. Return the most threads
// that were ever inside it at once.
int simulate(int n, int rounds, std::uint64_t seed, bool use_choosing, Tracer& t) {
  std::vector<std::string> names;
  for (int i = 0; i < n; i++) names.push_back("T" + std::to_string(i));
  TracedGrid shared = t.table("shared", names, {"choosing", "number"});
  TracedPlot chart = t.plot("critical section", {"threads inside"}, "step", "threads");
  for (int i = 0; i < n; i++) {
    shared.set(i, kChoosing, 0);
    shared.set(i, kNumber, 0);
  }
  Prng prng(seed);
  const auto count = static_cast<std::size_t>(n);
  std::vector<At> at(count, kOutside);
  std::vector<int> j(count, 0);        // the thread each one is reading or waiting for
  std::vector<int> largest(count, 0);  // the largest number each has seen while choosing
  std::vector<int> entered(count, 0);
  int inside = 0;
  int most = 0;
  int running = -1;
  chart.add("threads inside", 0, 0);
  for (int step = 1; step <= kMaxSteps; step++) {
    std::vector<int> ready;
    for (int k = 0; k < n; k++) {
      if (at[static_cast<std::size_t>(k)] != kDone) ready.push_back(k);
    }
    if (ready.empty()) break;
    int i = ready[static_cast<std::size_t>(prng.next_int(static_cast<int>(ready.size())))];
    const auto me = static_cast<std::size_t>(i);
    if (i != running) {
      running = i;
      t.set("running", names[me]);
    }

    if (at[me] == kOutside) {  // the doorway: announce, then look at every number
      mark_row(shared, i, "active");
      if (use_choosing) shared.set(i, kChoosing, 1);
      largest[me] = 0;
      j[me] = after(i, 0);
      at[me] = kReading;
    } else if (at[me] == kReading) {
      int seen = shared.get(j[me], kNumber);
      largest[me] = std::max(largest[me], seen);
      j[me] = after(i, j[me] + 1);
      if (j[me] == n) at[me] = kTaking;
    } else if (at[me] == kTaking) {
      int number = largest[me] + 1;
      shared.set(i, kNumber, number);
      for (int k = 0; k < n; k++) {
        if (k != i && shared.value(k, kNumber) == number) {
          t.note(names[me] + " takes number " + std::to_string(number) + ", the same as " +
                 names[static_cast<std::size_t>(k)] + ": a tie goes to the lower thread");
        }
      }
      at[me] = kChosen;
    } else if (at[me] == kChosen) {  // leave the doorway and start waiting for the others in turn
      if (use_choosing) shared.set(i, kChoosing, 0);
      mark_row(shared, i, "frontier");
      j[me] = after(i, 0);
      at[me] = use_choosing ? kWaitChoosing : kWaitNumber;
    } else if (at[me] == kWaitChoosing) {
      if (shared.get(j[me], kChoosing) == 0) at[me] = kWaitNumber;  // otherwise spin: j is still choosing
    } else if (at[me] == kWaitNumber) {
      int other = shared.get(j[me], kNumber);
      if (!goes_first(other, j[me], shared.value(i, kNumber), i)) {  // otherwise spin: j goes first
        j[me] = after(i, j[me] + 1);
        at[me] = use_choosing ? kWaitChoosing : kWaitNumber;
        if (j[me] == n) {  // nobody goes first: enter
          at[me] = kInside;
          mark_row(shared, i, "path");
          chart.add("threads inside", step, inside);
          inside++;
          chart.add("threads inside", step, inside);
          most = std::max(most, inside);
          if (inside > 1) {
            t.note(std::to_string(inside) + " threads are in the critical section at once: mutual exclusion is broken");
          }
        }
      }
    } else if (at[me] == kInside) {  // leave the critical section
      shared.set(i, kNumber, 0);
      chart.add("threads inside", step, inside);
      inside--;
      chart.add("threads inside", step, inside);
      entered[me]++;
      if (entered[me] == rounds) {
        at[me] = kDone;
        mark_row(shared, i, "done");
      } else {
        at[me] = kOutside;
        mark_row(shared, i, "idle");
      }
    }
  }
  t.set("most inside at once", most);
  return most;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Choosing");
  t.legend("frontier", "Waiting");
  t.legend("path", "In critical section");
  t.legend("done", "Finished");
  simulate(static_cast<int>(input["threads"].as_int()), static_cast<int>(input["rounds"].as_int()),
           static_cast<std::uint64_t>(input["seed"].as_int()), input["choosing"].as_bool(), t);
}

ALGOVIZ_TOPIC("systems/bakery-algorithm", run)

}  // namespace
