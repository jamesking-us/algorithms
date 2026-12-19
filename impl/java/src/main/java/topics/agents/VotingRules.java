// Voting rules for aggregating judges: several judges each rank the same candidate answers, and a
// rule turns the rankings into one winner. Plurality counts first choices. The Borda count gives a
// candidate m - 1 points for each first place, m - 2 for each second, and so on. Instant runoff removes
// the candidate with the fewest first choices until one has a majority. The Condorcet winner beats every
// other candidate head to head; there may be none, when the majorities run in a cycle. Ties go to the
// candidate listed first.
//
// No language model runs here: the judges' rankings are given in the input.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class VotingRules {
    private VotingRules() {}

    private static final int PLURALITY = 0, BORDA = 1, RUNOFF = 2, PAIRWISE = 3; // columns of the scores table
    private static final List<String> ORDINALS = List.of("1st", "2nd", "3rd", "4th", "5th", "6th");

    /** The candidate with the highest score among those given; ties go to the one listed first. */
    private static int best(int[] scores, List<Integer> candidates) {
        int winner = candidates.get(0);
        for (int c : candidates) {
            if (scores[c] > scores[winner]) {
                winner = c;
            }
        }
        return winner;
    }

    public static final class Election {
        private final Tracer t;
        private final List<String> names;
        private final List<Integer> counts; // how many judges cast each kind of ballot
        private final List<List<Integer>> rankings; // each ballot's candidates, best first
        private final int judges;
        private final TracedGrid ballots;
        private final TracedGrid scores;
        private List<int[]> marked = new ArrayList<>(); // ballot cells that carry a mark
        boolean[] beaten = new boolean[0]; // has some candidate beaten this one head to head?

        public Election(List<String> names, List<Integer> counts, List<List<Integer>> rankings, List<String> extra, Tracer t) {
            this.t = t;
            this.names = names;
            this.counts = counts;
            this.rankings = rankings;
            int total = 0;
            List<String> rows = new ArrayList<>();
            for (int n : counts) {
                total += n;
                rows.add(n + (n > 1 ? " judges" : " judge"));
            }
            this.judges = total;
            this.ballots = t.table("ballots", rows, ORDINALS.subList(0, names.size()));
            for (int b = 0; b < rankings.size(); b++) {
                for (int place = 0; place < rankings.get(b).size(); place++) {
                    ballots.setText(b, place, names.get(rankings.get(b).get(place)));
                }
            }
            List<String> columns = new ArrayList<>(List.of("plurality", "Borda", "runoff", "pairwise wins"));
            columns.addAll(extra);
            this.scores = t.table("scores", names, columns);
        }

        /** Count each ballot for its highest-ranked candidate still in the running. */
        private int[] firstChoices(List<Integer> remaining, int column) {
            int[] tally = new int[names.size()];
            for (int c : remaining) {
                scores.set(c, column, 0);
            }
            for (int b = 0; b < rankings.size(); b++) {
                List<Integer> ranking = rankings.get(b);
                int place = 0;
                while (!remaining.contains(ranking.get(place))) {
                    place++;
                }
                int top = ranking.get(place);
                markBallot(b, place, "frontier");
                tally[top] += counts.get(b);
                scores.set(top, column, tally[top]);
            }
            return tally;
        }

        public int plurality(List<Integer> remaining, int column) {
            int[] tally = firstChoices(remaining, column);
            int winner = best(tally, remaining);
            scores.mark(winner, column, "done");
            return winner;
        }

        public int borda() {
            int m = names.size();
            int[] points = new int[m];
            for (int c = 0; c < m; c++) {
                scores.set(c, BORDA, 0);
            }
            for (int b = 0; b < rankings.size(); b++) {
                for (int place = 0; place < m - 1; place++) { // the last place earns nothing
                    int c = rankings.get(b).get(place);
                    points[c] += counts.get(b) * (m - 1 - place);
                    scores.set(c, BORDA, points[c]);
                }
            }
            List<Integer> everyone = new ArrayList<>();
            for (int c = 0; c < m; c++) {
                everyone.add(c);
            }
            int winner = best(points, everyone);
            scores.mark(winner, BORDA, "done");
            return winner;
        }

        public int instantRunoff() {
            List<Integer> remaining = new ArrayList<>();
            for (int c = 0; c < names.size(); c++) {
                remaining.add(c);
            }
            int round = 1;
            while (true) {
                t.set("runoff round", round);
                int[] tally = firstChoices(remaining, RUNOFF);
                int leader = best(tally, remaining);
                if (2 * tally[leader] > judges || remaining.size() == 1) {
                    scores.mark(leader, RUNOFF, "done");
                    t.note("Runoff round " + round + ": " + names.get(leader) + " has " + tally[leader] + " of " + judges
                            + " first choices, a majority");
                    return leader;
                }
                int loser = remaining.get(0);
                for (int c : remaining) {
                    if (tally[c] <= tally[loser]) {
                        loser = c; // the fewest first choices; a tie removes the one listed last
                    }
                }
                remaining.remove(Integer.valueOf(loser));
                scores.setText(loser, RUNOFF, "out " + round);
                scores.mark(loser, RUNOFF, "rejected");
                for (int b = 0; b < rankings.size(); b++) {
                    markBallot(b, rankings.get(b).indexOf(loser), "rejected");
                }
                t.note("Runoff round " + round + ": no majority, so " + names.get(loser) + ", with the fewest first choices ("
                        + tally[loser] + "), is removed and its ballots go to their next choice");
                round++;
            }
        }

        /** Fill in the head-to-head table and return the candidate who beats every other, or -1. */
        public int condorcet(TracedGrid pairwise) {
            int m = names.size();
            int[] wins = new int[m];
            beaten = new boolean[m];
            for (int a = 0; a < m; a++) {
                for (int b = 0; b < m; b++) {
                    if (a == b) {
                        pairwise.setText(a, b, "-");
                        continue;
                    }
                    int prefer = 0;
                    for (int k = 0; k < rankings.size(); k++) {
                        if (rankings.get(k).indexOf(a) < rankings.get(k).indexOf(b)) {
                            prefer += counts.get(k);
                        }
                    }
                    pairwise.set(a, b, prefer);
                    if (2 * prefer > judges) {
                        pairwise.mark(a, b, "done");
                        wins[a]++;
                        beaten[b] = true;
                    }
                }
                scores.set(a, PAIRWISE, wins[a]);
            }
            for (int a = 0; a < m; a++) {
                if (wins[a] == m - 1) {
                    scores.mark(a, PAIRWISE, "done");
                    return a;
                }
            }
            return -1;
        }

        private void markBallot(int b, int place, String state) {
            ballots.mark(b, place, state);
            for (int[] cell : marked) {
                if (cell[0] == b && cell[1] == place) {
                    return;
                }
            }
            marked.add(new int[] {b, place});
        }

        public void clearBallotMarks() {
            for (int[] cell : marked) {
                ballots.mark(cell[0], cell[1], "idle");
            }
            marked = new ArrayList<>();
        }
    }

    /**
     * Find the plurality, Borda, instant-runoff and Condorcet winners (-1 for none). With a spoiler, first find the
     * plurality winner as if that candidate had not stood.
     */
    public static int[] elect(List<String> names, List<Integer> counts, List<List<Integer>> rankings, int spoiler, Tracer t) {
        List<String> extra = spoiler >= 0 ? List.of("plurality without " + names.get(spoiler)) : List.of();
        Election election = new Election(names, counts, rankings, extra, t);
        List<Integer> everyone = new ArrayList<>();
        for (int c = 0; c < names.size(); c++) {
            everyone.add(c);
        }
        int before = -1;
        if (spoiler >= 0) {
            List<Integer> without = new ArrayList<>();
            for (int c : everyone) {
                if (c != spoiler) {
                    without.add(c);
                }
            }
            before = election.plurality(without, PAIRWISE + 1);
            t.set("plurality winner", names.get(before));
            t.note("Without " + names.get(spoiler) + ", plurality elects " + names.get(before));
            election.clearBallotMarks();
        }
        int plurality = election.plurality(everyone, PLURALITY);
        t.set("plurality winner", names.get(plurality));
        if (spoiler >= 0 && plurality != before) {
            t.note("With " + names.get(spoiler) + " standing, plurality elects " + names.get(plurality)
                    + ": a candidate who cannot win has changed the winner by splitting first choices");
        }
        election.clearBallotMarks();
        int borda = election.borda();
        t.set("Borda winner", names.get(borda));
        int runoff = election.instantRunoff();
        t.set("runoff winner", names.get(runoff));
        election.clearBallotMarks();
        TracedGrid pairwise = t.table("head to head", names, names);
        int condorcet = election.condorcet(pairwise);
        String summary = "Plurality elects " + names.get(plurality) + ", the Borda count " + names.get(borda) + ", instant runoff "
                + names.get(runoff);
        if (condorcet >= 0) {
            t.set("Condorcet winner", names.get(condorcet));
            t.note(summary + "; " + names.get(condorcet) + " beats every other candidate head to head");
        } else if (allBeaten(election.beaten)) {
            t.set("Condorcet winner", "none");
            t.note(summary + ". Every candidate loses to some other head to head: the majorities form a cycle and there is no "
                    + "Condorcet winner");
        } else {
            t.set("Condorcet winner", "none");
            t.note(summary + ". No candidate beats every other head to head, since some pairs tie, so there is no "
                    + "Condorcet winner");
        }
        return new int[] {plurality, borda, runoff, condorcet};
    }

    static boolean allBeaten(boolean[] beaten) {
        for (boolean b : beaten) {
            if (!b) {
                return false;
            }
        }
        return true;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Counted");
        t.legend("done", "Wins");
        t.legend("rejected", "Eliminated");
        List<String> names = new ArrayList<>();
        for (Json c : input.get("candidates").asList()) {
            names.add(c.asString());
        }
        List<Integer> counts = new ArrayList<>();
        List<List<Integer>> rankings = new ArrayList<>();
        for (Json ballot : input.get("ballots").asList()) {
            counts.add(ballot.get("count").asInt());
            List<Integer> ranking = new ArrayList<>();
            for (char ch : ballot.get("ranking").asString().toCharArray()) {
                ranking.add(names.indexOf(String.valueOf(ch)));
            }
            rankings.add(ranking);
        }
        int spoiler = input.has("spoiler") ? names.indexOf(input.get("spoiler").asString()) : -1;
        elect(names, counts, rankings, spoiler, t);
    }
}
