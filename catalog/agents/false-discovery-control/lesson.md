## The idea

A new version of an agent is compared with the old one on twenty metrics at once: twenty
task suites, or twenty slices of one. Each comparison gives a **p-value**, the chance of a
gap at least this large if nothing had changed. The usual rule declares a difference when
the p-value is below 5%. Applied twenty times, that rule expects one false alarm even when
no metric moved, and the report says "the new version is better at X" about noise.

Three rules are applied to the same twenty p-values.

- **Uncorrected**: declare every p-value at or below α = 5%.
- **Bonferroni**: divide the threshold by the number of tests, m. Declare p ≤ α / m, here
  0.25%. The chance of even one false declaration is then at most α.
- **Benjamini-Hochberg**: sort the p-values. Compare the k-th smallest with k × α / m, a
  line that rises from 0.25% at rank 1 to 5% at rank 20. Find the **largest** rank whose
  p-value is at or under the line, and declare everything up to that rank. This bounds the
  **false discovery rate**: the expected share of false ones among those declared.

The `metrics` table has a column per metric. Its upper rows show which metrics really
changed, how many tasks only the old or only the new version passed, the p-value in percent
and its rank. Its lower rows show what each rule declares: `yes` for a declaration, coloured
by whether it is real or false, and `miss` for a real change left out. The plane
`sorted p-values` draws each p-value against its rank with the three lines: flat at 5%,
flat at 0.25%, and sloping. P-values above 12% sit on the top edge. The step-up search walks
down from rank 20 and stops at the first point under the sloping line.

The results are illustrative, not measurements. For each metric both versions run 100
tasks with invented skills, and the new version is given extra skill on the metrics marked
`really changed`; that row is known only because the data are made up. The p-value is the
exact sign test on the tasks where the versions disagree, and the three rules are the real
procedures.

## Why it works

Under "nothing changed" a p-value is equally likely to fall anywhere between 0 and 1, so
each test has a 5% chance of landing under 5%. Bonferroni spends the 5% once across all m
tests: the chances of the m possible false alarms add up to at most m × α / m.
Benjamini-Hochberg asks for less. If k metrics are declared at threshold k × α / m, about
m × (k × α / m) = k × α unchanged metrics would be expected under that threshold by luck,
which is a share α of the k declared. The more real effects there are, the more
declarations the same share of false ones can pay for, so the threshold rises with the
rank.

- **three-real-changes**: three metrics really changed. Uncorrected testing declares five:
  the three, and two unchanged metrics with p-values of 2.1% and 2.7%. Both corrections
  declare exactly the three.
- **no-real-changes**: nothing changed, and one metric still has a p-value under 5%.
  Uncorrected testing reports it. Bonferroni and Benjamini-Hochberg declare nothing.
- **many-real-changes**: thirteen metrics changed by a modest amount. Bonferroni's 0.25%
  finds 7 and misses 6. Benjamini-Hochberg's line has risen to 2.75% by rank 11 and declares
  11, none of them false. Uncorrected testing declares 12, one of them false.
- **around-the-line**: p-values typed in to sit near the lines. The smallest is 0.30%, just
  above 0.25%, so Bonferroni declares nothing. The step-up stops at rank 7 (1.70% against a
  line of 1.75%) and declares all seven, including the ones at ranks 1 and 6, which are
  above the line at their own rank. That is the rule working as designed: a rank is
  declared when some later rank qualifies.

## Cost

Sorting m p-values takes O(m log m); the code on screen uses an insertion sort, O(m²), which
is nothing for twenty. Each rule is then one pass. The expensive part is upstream: every
p-value here costs 200 task runs.

## Pitfalls

- **Illustrative data.** The pass and fail counts come from a stated rule and a random
  generator, and "really changed" is known only because of that. With real results nobody
  hands you that row.
- **A false discovery rate is an average.** Five percent of what is declared is expected to
  be false over many repetitions. In one report it can be none or several, and the method
  does not say which ones.
- **Metrics are rarely independent.** Slices of one task set rise and fall together.
  Benjamini-Hochberg stays valid when the dependence is positive, which is the usual case;
  for arbitrary dependence the Benjamini-Yekutieli variant divides the threshold further.
- **The family of tests must be fixed first.** Dropping the metrics that "obviously did not
  matter" after seeing the p-values makes m smaller than the number of looks taken.
- **Bonferroni is not wrong, it answers a different question.** When a single false claim
  is costly, such as "this change is safe", controlling the chance of any false claim is
  the right target, and the lost power is the price.
- **No correction repairs a bad p-value.** Looking at the results while they come in and
  stopping when they look good breaks the p-value before any of these rules sees it; the
  **Sequential testing** topic covers that.
- **Significant is not large.** A declared metric can have moved by very little. Report the
  size with an interval, as the **Paired bootstrap: is the difference real?** topic does.

## In practice

Bonferroni's correction rests on an inequality from the 1930s; Holm's step-down version
from 1979 is never worse and is the usual choice when any false claim must be avoided.
Yoav Benjamini and Yosef Hochberg published the step-up rule in 1995, and it became the
standard in genomics, where thousands of genes are tested at once and a list with a known
share of false leads is far more useful than an empty one. Experiment platforms apply the
same corrections to dashboards of many metrics. Model and agent reports have the same
shape: many benchmarks, many slices, many variants. The honest version of "better on 5 of
20" says which rule was applied to all twenty.
