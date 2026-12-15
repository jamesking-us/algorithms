## The idea

A large model is accurate and expensive to run. **Distillation** trains a small model,
the *student*, to imitate a large one, the *teacher*, so that the student can do the
teacher's job at a fraction of the cost. Many **small language models** are made this
way.

The obvious way to imitate is to ask the teacher for its answer on many examples and train
the student on those answers as labels. These are **hard labels**: the top class and
nothing else. Distillation uses more of what the teacher knows. For every example the
teacher has a score for each class, and the scores say not only which class wins but how
close the others came. The student is trained to match the teacher's whole probability
distribution, the **soft targets**.

A confident teacher gives the winner a probability near 1, which is almost a hard label
again. So both sides are softened with a **temperature** T: teacher and student
probabilities are computed from scores / T. With T above 1 the losing classes get visible
shares, and the student is pulled towards the same ratios between classes.

What is real and what is a stand-in: the teacher here is a table. Each point comes with
three teacher scores, written into the input; they were produced by a fixed linear formula
and no large model is involved. The student is softmax regression with nine weights,
nowhere near a language model. The training rule is the real one: the same student is
trained twice from zero, once on hard labels and once on soft targets at temperature T.

On screen the round dots are the training points and the diamonds are held-out points the
student never trains on, all coloured by the teacher's top class. Outlines show the
regions where the student puts each class, and a held-out point on which a finished
student's top class differs from the teacher's is marked *Disagrees with the teacher*.
After the first run its regions stay on screen in one colour (*Hard-label student*) for
comparison. The chart follows each student's distance from the teacher on the held-out points
(the cross-entropy between the teacher's probabilities and the student's), and the
*results* table gives the final distance and the number of disagreements.

## Why it works

A hard label carries the answer to one question: which class? A soft target carries a
number per class. A point the teacher calls "class 3, but 30% class 1" tells the student
that the boundary between classes 1 and 3 is near; a point called "class 3, 99%" tells it
the boundary is far. With few examples that extra information decides where the student
draws its lines.

In **Seven labelled points: soft targets recover the teacher's boundaries** both students
see the same seven points. The hard-label student fits them, and its boundaries run
somewhere between the groups: 3 of the 12 held-out points land on the wrong side. The
soft-target student, at T = 2, ends with 0 disagreements and a smaller distance (0.29
against 0.41).

The slope used for training is the same as for ordinary softmax regression with the
target probabilities in place of 0s and 1s: (student probability − target) for each class,
times the point's features. Softening divides every score by T, which makes the slopes
1/T as large; the factor T² in the loss, shown in the code as one multiplication by T,
restores the step size.

## Cost

| Measure | Cost |
|---|---|
| Teacher scores | one run of the teacher per example, once |
| One epoch of the student | O(n · K · d): n examples, K classes, d features |
| Memory | the student's weights, plus K teacher scores per example |
| Running the student afterwards | the student's own cost; the teacher is no longer needed |

The expensive part in practice is the first row: the teacher has to label the whole
training set.

## Pitfalls

- **Temperature too low.** In **A confident teacher at temperature 1: soft targets are
  nearly hard labels** the teacher's scores are four times as large, its probabilities are
  close to 0 and 1, and the soft-target student also ends with 3 disagreements, like
  the hard-label one. **The same confident teacher at temperature 4** softens the same
  scores and the disagreements disappear.
- **Temperature too high.** Very large T pushes every target towards equal shares and the
  differences between classes shrink to the size of noise.
- **Enough labels make it moot.** In **Twenty-four points: hard labels catch up** both
  students agree with the teacher on every held-out point. Soft targets help most when
  examples are few compared with what the student has to learn.
- **The student inherits the teacher's errors.** It is trained to agree with the teacher,
  right or wrong, and is measured here only against the teacher.
- **A smaller model has limits.** This student has the same form as the formula behind the
  teacher's scores, so in principle it can match the teacher exactly. A real student is
  far smaller than its teacher and stops short of it.
- **These numbers are illustrations.** The points and scores were chosen to show the
  effect on a dozen held-out points. They say nothing about the gain on a real model.

## In practice

Small models that answer quickly on cheap hardware are commonly distilled from larger
ones. For language models the classes are the tokens of the vocabulary: the student is
trained to match the teacher's distribution over the next token, or more simply on text
the teacher generated, which is the hard-label version. The soft loss is often mixed with
the ordinary loss on true labels where those exist, and a distilled model is evaluated on
real tasks, not only on agreement with its teacher.
