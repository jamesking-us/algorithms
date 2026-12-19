// Parallelization, two ways. Voting: ask the same question several times and keep the most common
// answer, which helps exactly when the right answer is more likely than any single wrong one. Sectioning:
// split a job into independent parts, give each to its own worker, and join the results. The model is a
// stand-in: a noisy answerer that is right with a fixed probability, drawn from the shared generator.
#include "algoviz/topic.h"

// The stand-in for one model call: the right answer `truth` p times in 100, otherwise one of the other
// answers, chosen in proportion to weights (one weight per wrong answer, in order).
static int noisy_answer(AvPrng *prng, int truth, int p, const int *weights, int weight_count) {
  if (av_prng_next_int(prng, 100) < p) return truth;
  int total = 0;
  for (int k = 0; k < weight_count; k++) total += weights[k];
  int pick = av_prng_next_int(prng, total);
  int k = 0;
  while (pick >= weights[k]) {
    pick -= weights[k];
    k++;
  }
  return k < truth ? k : k + 1;  // the k-th answer that is not the right one
}

// The answer given most often. Among equals, the one that was given first.
static int plurality(const int *answers, int n, int options, int *count) {
  for (int c = 0; c < options; c++) count[c] = 0;
  for (int i = 0; i < n; i++) count[answers[i]]++;
  int best = 0;
  for (int c = 0; c < options; c++) {
    if (best < count[c]) best = count[c];
  }
  for (int i = 0; i < n; i++) {
    if (count[answers[i]] == best) return answers[i];
  }
  return -1;  // no answers at all
}

// Ask the question n times, tally the answers as they arrive, and return the winner.
static int vote(AvArray *tally, AvList *samples, AvPrng *prng, int n, int truth, int p, const int *weights,
                int weight_count) {
  av_array_mark(tally, truth, "target");
  int *answers = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    const int answer = noisy_answer(prng, truth, p, weights, weight_count);
    answers[i] = answer;
    av_list_append(samples, answer);
    av_array_set(tally, answer, av_array_peek(tally, answer) + 1);
  }
  const int winner = plurality(answers, n, av_array_size(tally), AV_NEW(int, av_array_size(tally)));
  av_array_mark(tally, winner, winner == truth ? "done" : "rejected");
  return winner;
}

// How many of `trials` separate votes of n answers each come out right.
static int measure(AvPrng *prng, int n, int trials, int options, int truth, int p, const int *weights,
                   int weight_count) {
  int right = 0;
  int *answers = AV_NEW(int, n);
  int *count = AV_NEW(int, options);
  for (int trial = 0; trial < trials; trial++) {
    for (int i = 0; i < n; i++) answers[i] = noisy_answer(prng, truth, p, weights, weight_count);
    if (plurality(answers, n, options, count) == truth) right++;
  }
  return right;
}

// Measure the vote's accuracy for every p in `ps` and every number of votes in `sizes`, and chart it in
// percent. Return the counts of right outcomes, by p and then by size, in one row-major array.
static int *accuracy_chart(AvPlot *chart, AvPrng *prng, const int *sizes, int size_count, int trials, int options,
                           int truth, const int *ps, int p_count, const int *weights, int weight_count) {
  int *counts = AV_NEW(int, p_count * size_count);
  for (int a = 0; a < p_count; a++) {
    const int p = ps[a];
    for (int b = 0; b < size_count; b++) {
      const int n = sizes[b];
      const int right = measure(prng, n, trials, options, truth, p, weights, weight_count);
      av_plot_add(chart, av_format("p = %d%%", p), n, 100.0 * right / trials);
      counts[a * size_count + b] = right;
    }
  }
  return counts;
}

// Sectioning: cut the job into as many runs of neighbouring items as there are result slots, let one
// worker total each run, and join the totals. A worker's time is the size of its part. Return the joined
// total, and the time taken when the workers run side by side in *time_taken.
static int section(AvArray *job, AvArray *results, AvTracer *t, int *time_taken) {
  const int n = av_array_size(job);
  const int workers = av_array_size(results);
  int longest = 0;
  for (int w = 0; w < workers; w++) {
    const int lo = w * n / workers;
    const int hi = (w + 1) * n / workers - 1;
    av_array_range(job, "part", lo, hi);
    int subtotal = 0;
    for (int i = lo; i <= hi; i++) subtotal += av_array_get(job, i);
    av_array_set(results, w, subtotal);
    if (longest < subtotal) longest = subtotal;
  }
  av_array_range(job, "part", 0, -1);
  int total = 0;
  for (int w = 0; w < workers; w++) total += av_array_get(results, w);  // the join
  av_set(t, "joined result", av_int(total));
  av_set(t, "time in parallel", av_int(longest));
  *time_taken = longest;
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  if (av_has(input, "items")) {
    const int workers = (int)av_get_int(input, "workers");
    AvArray *job = av_array_json(t, "job", av_get(input, "items"));
    AvArray *results = av_array(t, "results", AV_NEW(int, workers), workers);
    int longest = 0;
    const int total = section(job, results, t, &longest);
    av_notef(t,
             "One worker doing every part in turn would take %d units of time; %d side by side take as long as the "
             "largest part, %d",
             total, workers, longest);
    return;
  }
  av_legend(t, "target", "Right answer");
  av_legend(t, "done", "Winner, right");
  av_legend(t, "rejected", "Winner, wrong");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int options = (int)av_get_int(input, "options");
  const int truth = (int)av_get_int(input, "truth");
  const int samples_wanted = (int)av_get_int(input, "samples");
  const int trials = (int)av_get_int(input, "trials");
  const int *ps = av_as_ints(av_get(input, "p"));
  const int p_count = av_len(av_get(input, "p"));
  const int *weights = av_as_ints(av_get(input, "weights"));
  const int weight_count = av_len(av_get(input, "weights"));
  AvArray *tally = av_array(t, "tally", AV_NEW(int, options), options);
  AvList *samples = av_list(t, "answers", NULL);
  const int winner = vote(tally, samples, &prng, samples_wanted, truth, ps[0], weights, weight_count);
  av_notef(t, "Answer %d is the right one, and %d of the %d answers gave it: the vote picks answer %d, which is %s", truth,
           av_array_peek(tally, truth), samples_wanted, winner, winner == truth ? "right" : "wrong");
  const char **series = AV_NEW(const char *, p_count);
  for (int a = 0; a < p_count; a++) series[a] = av_format("p = %d%%", ps[a]);
  AvPlot *chart = av_plot(t, "accuracy", series, p_count, "answers per vote", "votes that are right, %");
  av_notef(t, "Now measure: for each size of vote, %d separate votes, for each chance p of a single right answer", trials);
  accuracy_chart(chart, &prng, av_as_ints(av_get(input, "sizes")), av_len(av_get(input, "sizes")), trials, options,
                 truth, ps, p_count, weights, weight_count);
}

ALGOVIZ_TOPIC("agents/self-consistency-voting", run);
