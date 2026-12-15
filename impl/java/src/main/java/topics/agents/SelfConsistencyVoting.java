// Parallelization, two ways. Voting: ask the same question several times and keep the most common
// answer, which helps exactly when the right answer is more likely than any single wrong one. Sectioning:
// split a job into independent parts, give each to its own worker, and join the results. The model is a
// stand-in: a noisy answerer that is right with a fixed probability, drawn from the shared generator.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedList;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SelfConsistencyVoting {
    private SelfConsistencyVoting() {}

    /**
     * The stand-in for one model call: the right answer truth p times in 100, otherwise one of the other
     * answers, chosen in proportion to weights (one weight per wrong answer, in order).
     */
    public static int noisyAnswer(Prng prng, int truth, int p, int[] weights) {
        if (prng.nextInt(100) < p) {
            return truth;
        }
        int total = 0;
        for (int weight : weights) {
            total += weight;
        }
        int pick = prng.nextInt(total);
        int k = 0;
        while (pick >= weights[k]) {
            pick -= weights[k];
            k++;
        }
        return k < truth ? k : k + 1; // the k-th answer that is not the right one
    }

    /** The answer given most often. Among equals, the one that was given first. */
    public static int plurality(int[] answers, int options) {
        int[] count = new int[options];
        for (int answer : answers) {
            count[answer]++;
        }
        int best = 0;
        for (int c : count) {
            best = Math.max(best, c);
        }
        for (int answer : answers) {
            if (count[answer] == best) {
                return answer;
            }
        }
        return -1; // no answers at all
    }

    /** Ask the question n times, tally the answers as they arrive, and return the winner. */
    public static int vote(TracedArray tally, TracedList samples, Prng prng, int n, int truth, int p, int[] weights) {
        tally.mark(truth, "target");
        int[] answers = new int[n];
        for (int i = 0; i < n; i++) {
            int answer = noisyAnswer(prng, truth, p, weights);
            answers[i] = answer;
            samples.append(answer);
            tally.set(answer, tally.peek(answer) + 1);
        }
        int winner = plurality(answers, tally.size());
        tally.mark(winner, winner == truth ? "done" : "rejected");
        return winner;
    }

    /** How many of trials separate votes of n answers each come out right. */
    public static int measure(Prng prng, int n, int trials, int options, int truth, int p, int[] weights) {
        int right = 0;
        int[] answers = new int[n];
        for (int trial = 0; trial < trials; trial++) {
            for (int i = 0; i < n; i++) {
                answers[i] = noisyAnswer(prng, truth, p, weights);
            }
            if (plurality(answers, options) == truth) {
                right++;
            }
        }
        return right;
    }

    /**
     * Measure the vote's accuracy for every p in ps and every number of votes in sizes, and chart it in
     * percent. Return the counts of right outcomes, by p and then by size.
     */
    public static int[][] accuracyChart(TracedPlot chart, Prng prng, int[] sizes, int trials, int options, int truth, int[] ps,
            int[] weights) {
        int[][] counts = new int[ps.length][sizes.length];
        for (int a = 0; a < ps.length; a++) {
            for (int b = 0; b < sizes.length; b++) {
                int right = measure(prng, sizes[b], trials, options, truth, ps[a], weights);
                chart.add("p = " + ps[a] + "%", sizes[b], 100.0 * right / trials);
                counts[a][b] = right;
            }
        }
        return counts;
    }

    /**
     * Sectioning: cut the job into as many runs of neighbouring items as there are result slots, let one
     * worker total each run, and join the totals. A worker's time is the size of its part. Return the
     * joined total and the time taken when the workers run side by side.
     */
    public static int[] section(TracedArray job, TracedArray results, Tracer t) {
        int n = job.size();
        int workers = results.size();
        int longest = 0;
        for (int w = 0; w < workers; w++) {
            int lo = w * n / workers;
            int hi = (w + 1) * n / workers - 1;
            job.range("part", lo, hi);
            int subtotal = 0;
            for (int i = lo; i <= hi; i++) {
                subtotal += job.get(i);
            }
            results.set(w, subtotal);
            longest = Math.max(longest, subtotal);
        }
        job.range("part", 0, -1);
        int total = 0;
        for (int w = 0; w < workers; w++) { // the join
            total += results.get(w);
        }
        t.set("joined result", total);
        t.set("time in parallel", longest);
        return new int[] {total, longest};
    }

    public static void run(Json input, Tracer t) {
        if (input.has("items")) {
            int workers = input.get("workers").asInt();
            TracedArray job = t.array("job", input.get("items"));
            TracedArray results = t.array("results", new int[workers]);
            int[] joined = section(job, results, t);
            t.note("One worker doing every part in turn would take " + joined[0] + " units of time; " + workers
                    + " side by side take as long as the largest part, " + joined[1]);
            return;
        }
        t.legend("target", "Right answer");
        t.legend("done", "Winner, right");
        t.legend("rejected", "Winner, wrong");
        Prng prng = new Prng(input.get("seed").asLong());
        int options = input.get("options").asInt();
        int truth = input.get("truth").asInt();
        int wanted = input.get("samples").asInt();
        int trials = input.get("trials").asInt();
        int[] ps = input.get("p").asIntArray();
        int[] weights = input.get("weights").asIntArray();
        TracedArray tally = t.array("tally", new int[options]);
        TracedList samples = t.list("answers");
        int winner = vote(tally, samples, prng, wanted, truth, ps[0], weights);
        t.note("Answer " + truth + " is the right one, and " + tally.peek(truth) + " of the " + wanted
                + " answers gave it: the vote picks answer " + winner + ", which is " + (winner == truth ? "right" : "wrong"));
        List<String> series = new ArrayList<>();
        for (int p : ps) {
            series.add("p = " + p + "%");
        }
        TracedPlot chart = t.plot("accuracy", series, "answers per vote", "votes that are right, %");
        t.note("Now measure: for each size of vote, " + trials + " separate votes, for each chance p of a single right answer");
        accuracyChart(chart, prng, input.get("sizes").asIntArray(), trials, options, truth, ps, weights);
    }
}
