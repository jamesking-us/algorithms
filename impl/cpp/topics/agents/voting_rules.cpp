// Voting rules for aggregating judges: several judges each rank the same candidate answers, and a
// rule turns the rankings into one winner. Plurality counts first choices. The Borda count gives a
// candidate m - 1 points for each first place, m - 2 for each second, and so on. Instant runoff removes
// the candidate with the fewest first choices until one has a majority. The Condorcet winner beats every
// other candidate head to head; there may be none, when the majorities run in a cycle. Ties go to the
// candidate listed first.
//
// No language model runs here: the judges' rankings are given in the input.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int PLURALITY = 0, BORDA = 1, RUNOFF = 2, PAIRWISE = 3;  // columns of the scores table
const std::vector<std::string> kOrdinals = {"1st", "2nd", "3rd", "4th", "5th", "6th"};

bool contains(const std::vector<int>& items, int x) { return std::find(items.begin(), items.end(), x) != items.end(); }

int position(const std::vector<int>& ranking, int c) {
  return static_cast<int>(std::find(ranking.begin(), ranking.end(), c) - ranking.begin());
}

// The candidate with the highest score among those given; ties go to the one listed first.
int best(const std::vector<int>& scores, const std::vector<int>& candidates) {
  int winner = candidates[0];
  for (int c : candidates) {
    if (scores[static_cast<std::size_t>(c)] > scores[static_cast<std::size_t>(winner)]) winner = c;
  }
  return winner;
}

std::vector<std::string> ballot_labels(const std::vector<int>& counts) {
  std::vector<std::string> out;
  for (int n : counts) out.push_back(std::to_string(n) + (n > 1 ? " judges" : " judge"));
  return out;
}

std::vector<std::string> score_columns(const std::vector<std::string>& extra) {
  std::vector<std::string> out = {"plurality", "Borda", "runoff", "pairwise wins"};
  out.insert(out.end(), extra.begin(), extra.end());
  return out;
}

// The ballots table, filled in with every ballot's ranking.
TracedGrid ballot_table(const std::vector<std::string>& names, const std::vector<int>& counts,
                        const std::vector<std::vector<int>>& rankings, Tracer& t) {
  TracedGrid ballots = t.table("ballots", ballot_labels(counts),
                               std::vector<std::string>(kOrdinals.begin(), kOrdinals.begin() + static_cast<long>(names.size())));
  for (std::size_t b = 0; b < rankings.size(); b++) {
    for (std::size_t place = 0; place < rankings[b].size(); place++) {
      ballots.set_text(static_cast<int>(b), static_cast<int>(place), names[static_cast<std::size_t>(rankings[b][place])]);
    }
  }
  return ballots;
}

class Election {
 public:
  Election(const std::vector<std::string>& names, const std::vector<int>& counts,
           const std::vector<std::vector<int>>& rankings, const std::vector<std::string>& extra, Tracer& t)
      : t_(t),
        names_(names),
        counts_(counts),
        rankings_(rankings),
        ballots_(ballot_table(names, counts, rankings, t)),
        scores_(t.table("scores", names, score_columns(extra))) {
    for (int n : counts) judges_ += n;
  }

  int plurality(const std::vector<int>& remaining, int column) {
    std::vector<int> tally = first_choices(remaining, column);
    int winner = best(tally, remaining);
    scores_.mark(winner, column, "done");
    return winner;
  }

  int borda() {
    int m = static_cast<int>(names_.size());
    std::vector<int> points(names_.size(), 0);
    for (int c = 0; c < m; c++) scores_.set(c, BORDA, 0);
    for (std::size_t b = 0; b < rankings_.size(); b++) {
      for (int place = 0; place < m - 1; place++) {  // the last place earns nothing
        int c = rankings_[b][static_cast<std::size_t>(place)];
        points[static_cast<std::size_t>(c)] += counts_[b] * (m - 1 - place);
        scores_.set(c, BORDA, points[static_cast<std::size_t>(c)]);
      }
    }
    std::vector<int> everyone;
    for (int c = 0; c < m; c++) everyone.push_back(c);
    int winner = best(points, everyone);
    scores_.mark(winner, BORDA, "done");
    return winner;
  }

  int instant_runoff() {
    std::vector<int> remaining;
    for (int c = 0; c < static_cast<int>(names_.size()); c++) remaining.push_back(c);
    int round_number = 1;
    while (true) {
      t_.set("runoff round", round_number);
      std::vector<int> tally = first_choices(remaining, RUNOFF);
      int leader = best(tally, remaining);
      int votes = tally[static_cast<std::size_t>(leader)];
      if (2 * votes > judges_ || remaining.size() == 1) {
        scores_.mark(leader, RUNOFF, "done");
        t_.note("Runoff round " + std::to_string(round_number) + ": " + names_[static_cast<std::size_t>(leader)] +
                " has " + std::to_string(votes) + " of " + std::to_string(judges_) + " first choices, a majority");
        return leader;
      }
      int loser = remaining[0];
      for (int c : remaining) {
        // the fewest first choices; a tie removes the one listed last
        if (tally[static_cast<std::size_t>(c)] <= tally[static_cast<std::size_t>(loser)]) loser = c;
      }
      remaining.erase(std::find(remaining.begin(), remaining.end(), loser));
      scores_.set_text(loser, RUNOFF, "out " + std::to_string(round_number));
      scores_.mark(loser, RUNOFF, "rejected");
      for (std::size_t b = 0; b < rankings_.size(); b++) mark_ballot(static_cast<int>(b), position(rankings_[b], loser), "rejected");
      t_.note("Runoff round " + std::to_string(round_number) + ": no majority, so " +
              names_[static_cast<std::size_t>(loser)] + ", with the fewest first choices (" +
              std::to_string(tally[static_cast<std::size_t>(loser)]) +
              "), is removed and its ballots go to their next choice");
      round_number++;
    }
  }

  // Fill in the head-to-head table and return the candidate who beats every other, or -1.
  int condorcet(TracedGrid& pairwise) {
    int m = static_cast<int>(names_.size());
    std::vector<int> wins(names_.size(), 0);
    beaten.assign(names_.size(), false);
    for (int a = 0; a < m; a++) {
      for (int b = 0; b < m; b++) {
        if (a == b) {
          pairwise.set_text(a, b, "-");
          continue;
        }
        int prefer = 0;
        for (std::size_t k = 0; k < rankings_.size(); k++) {
          if (position(rankings_[k], a) < position(rankings_[k], b)) prefer += counts_[k];
        }
        pairwise.set(a, b, prefer);
        if (2 * prefer > judges_) {
          pairwise.mark(a, b, "done");
          wins[static_cast<std::size_t>(a)]++;
          beaten[static_cast<std::size_t>(b)] = true;
        }
      }
      scores_.set(a, PAIRWISE, wins[static_cast<std::size_t>(a)]);
    }
    for (int a = 0; a < m; a++) {
      if (wins[static_cast<std::size_t>(a)] == m - 1) {
        scores_.mark(a, PAIRWISE, "done");
        return a;
      }
    }
    return -1;
  }

  void clear_ballot_marks() {
    for (const auto& cell : marked_) ballots_.mark(cell.first, cell.second, "idle");
    marked_.clear();
  }

  std::vector<bool> beaten;  // has some candidate beaten this one head to head?

 private:
  // Count each ballot for its highest-ranked candidate still in the running.
  std::vector<int> first_choices(const std::vector<int>& remaining, int column) {
    std::vector<int> tally(names_.size(), 0);
    for (int c : remaining) scores_.set(c, column, 0);
    for (std::size_t b = 0; b < rankings_.size(); b++) {
      std::size_t place = 0;
      while (!contains(remaining, rankings_[b][place])) place++;
      int top = rankings_[b][place];
      mark_ballot(static_cast<int>(b), static_cast<int>(place), "frontier");
      tally[static_cast<std::size_t>(top)] += counts_[b];
      scores_.set(top, column, tally[static_cast<std::size_t>(top)]);
    }
    return tally;
  }

  void mark_ballot(int b, int place, const std::string& state) {
    ballots_.mark(b, place, state);
    std::pair<int, int> cell(b, place);
    if (std::find(marked_.begin(), marked_.end(), cell) == marked_.end()) marked_.push_back(cell);
  }

  Tracer& t_;
  std::vector<std::string> names_;
  std::vector<int> counts_;                // how many judges cast each kind of ballot
  std::vector<std::vector<int>> rankings_;  // each ballot's candidates, best first
  int judges_ = 0;
  TracedGrid ballots_;
  TracedGrid scores_;
  std::vector<std::pair<int, int>> marked_;  // ballot cells that carry a mark
};

// Find the plurality, Borda, instant-runoff and Condorcet winners (-1 for none). With a spoiler, first
// find the plurality winner as if that candidate had not stood.
std::vector<int> elect(const std::vector<std::string>& names, const std::vector<int>& counts,
                       const std::vector<std::vector<int>>& rankings, int spoiler, Tracer& t) {
  std::vector<std::string> extra;
  if (spoiler >= 0) extra.push_back("plurality without " + names[static_cast<std::size_t>(spoiler)]);
  Election election(names, counts, rankings, extra, t);
  std::vector<int> everyone;
  for (int c = 0; c < static_cast<int>(names.size()); c++) everyone.push_back(c);
  int before = -1;
  if (spoiler >= 0) {
    std::vector<int> without;
    for (int c : everyone) {
      if (c != spoiler) without.push_back(c);
    }
    before = election.plurality(without, PAIRWISE + 1);
    t.set("plurality winner", names[static_cast<std::size_t>(before)]);
    t.note("Without " + names[static_cast<std::size_t>(spoiler)] + ", plurality elects " +
           names[static_cast<std::size_t>(before)]);
    election.clear_ballot_marks();
  }
  int plurality = election.plurality(everyone, PLURALITY);
  t.set("plurality winner", names[static_cast<std::size_t>(plurality)]);
  if (spoiler >= 0 && plurality != before) {
    t.note("With " + names[static_cast<std::size_t>(spoiler)] + " standing, plurality elects " +
           names[static_cast<std::size_t>(plurality)] +
           ": a candidate who cannot win has changed the winner by splitting first choices");
  }
  election.clear_ballot_marks();
  int borda = election.borda();
  t.set("Borda winner", names[static_cast<std::size_t>(borda)]);
  int runoff = election.instant_runoff();
  t.set("runoff winner", names[static_cast<std::size_t>(runoff)]);
  election.clear_ballot_marks();
  TracedGrid pairwise = t.table("head to head", names, names);
  int condorcet = election.condorcet(pairwise);
  std::string summary = "Plurality elects " + names[static_cast<std::size_t>(plurality)] + ", the Borda count " +
                        names[static_cast<std::size_t>(borda)] + ", instant runoff " +
                        names[static_cast<std::size_t>(runoff)];
  if (condorcet >= 0) {
    t.set("Condorcet winner", names[static_cast<std::size_t>(condorcet)]);
    t.note(summary + "; " + names[static_cast<std::size_t>(condorcet)] + " beats every other candidate head to head");
  } else if (std::all_of(election.beaten.begin(), election.beaten.end(), [](bool b) { return b; })) {
    t.set("Condorcet winner", "none");
    t.note(summary +
           ". Every candidate loses to some other head to head: the majorities form a cycle and there is no "
           "Condorcet winner");
  } else {
    t.set("Condorcet winner", "none");
    t.note(summary + ". No candidate beats every other head to head, since some pairs tie, so there is no "
                     "Condorcet winner");
  }
  return {plurality, borda, runoff, condorcet};
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Counted");
  t.legend("done", "Wins");
  t.legend("rejected", "Eliminated");
  std::vector<std::string> names;
  for (const Json& c : input["candidates"].as_array()) names.push_back(c.as_string());
  auto index_of = [&names](const std::string& name) {
    return static_cast<int>(std::find(names.begin(), names.end(), name) - names.begin());
  };
  std::vector<int> counts;
  std::vector<std::vector<int>> rankings;
  for (const Json& ballot : input["ballots"].as_array()) {
    counts.push_back(static_cast<int>(ballot["count"].as_int()));
    std::vector<int> ranking;
    for (char ch : ballot["ranking"].as_string()) ranking.push_back(index_of(std::string(1, ch)));
    rankings.push_back(ranking);
  }
  int spoiler = input.contains("spoiler") ? index_of(input["spoiler"].as_string()) : -1;
  elect(names, counts, rankings, spoiler, t);
}

ALGOVIZ_TOPIC("agents/voting-rules", run)

}  // namespace
