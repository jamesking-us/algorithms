## The idea

Two copies of one model have been fine-tuned, each on its own task. Can they be combined into a
single model that does both, without training it again? **Model merging** says: often yes, by
arithmetic on the weights alone.

The useful quantity is the **task vector**: the fine-tuned weights minus the weights of the
model both copies started from (the **base**). It is what fine-tuning added. Merging adds both
task vectors to the base, multiplied by one scale λ:

    merged = base + λ · ((tuned on A − base) + (tuned on B − base))

With λ = ½ this is exactly the plain average of the two fine-tuned copies. With λ = 1 each
task gets its whole vector back. The scale is a single number to choose, and here it is chosen
by accuracy on the training points, so that the test points judge the result fairly.

The network has two inputs, twelve hidden neurons shared by both tasks, and two outputs (heads),
one per task. Each task asks which points of the square are class 1: a cross (x and y of the
same sign), a corner, a circle. The base is trained on two general tasks, a vertical band and a
horizontal stripe, so its hidden neurons already detect edges. Fine-tuning on task A trains head
A and the shared hidden layer, and leaves head B alone.

On screen the **models** table lists every model with its test accuracy on each task. The two
planes show, for the model of the moment, the output of head A and of head B over the square,
with the training points coloured by each task. The **scaled task vectors** chart shows test
accuracy as λ runs from 0 (the base) to 1.5, against dashed lines for each fine-tuned copy on its
own task.

**What is real and what is a stand-in.** Training, the task vectors, the merge and every
accuracy are computed as shown. The model is a toy of 62 weights trained on 30 points; real
merging is done on networks with billions of weights fine-tuned on real data, where the base was
trained on far more than two simple shapes.

## Why it works

Fine-tuning from a good base moves the weights only a little, and the two fine-tunings mostly
move different weights or move shared ones in compatible directions. The cosine between the two
task vectors measures this; here it is close to zero, the vectors nearly at right angles. When
each task's change barely disturbs what the other relies on, adding both changes keeps both
skills.

**A shared base: the merged weights keep both tasks.** The base scores 53% on the cross and 60%
on the corner: it was never trained on them. Fine-tuned copies reach 87% and 92%. Their plain
average, the row λ = ½, gets 67% and 87%: each task vector is only half there. The chart shows
accuracy rising with λ; the training points pick λ = 1.00, which gives 82% and 92% in one set of
weights, within five points of each specialist.

**Two tasks that pull on the same neurons: the merge costs accuracy.** Task A is now the circle.
Its fine-tuned copy reaches 81% and the corner copy 98%. Merged with λ = 1.00 the model gets 66%
and 90%. The circle and the corner want different things from the same twelve hidden neurons,
and adding both changes bends them into something neither task wanted. The table marks the merge as failed. Fifteen points is the price of interference.

**No shared base: the average of two separately trained networks fails.** Two networks are
trained on the same general task from different random starts, then fine-tuned, one on each
task. Averaging their weights gives 54% and 75%, against 87% and 93%. The general task did not
make them alike: hidden neuron 3 of one network may do the work of neuron 7 of the other, or
of no single neuron. There is no common base, hence no task vectors, and an average of unrelated
weights is a third, broken network.

## Cost

| Measure | Cost |
|---|---|
| Computing a task vector | O(w) for w weights: one subtraction each |
| Merging | O(w) |
| Trying s scales | s merges and s evaluations on held-out data |
| Training | none beyond the fine-tunings that already exist |

That is the whole attraction: a merge costs about as much as reading the weights once, while
training one model on both tasks costs a full fine-tuning on the combined data.

## Pitfalls

- **Merging needs a common ancestor.** Weights from separately trained networks do not line up,
  as the third input shows. Methods that first match neurons between the two networks
  (permuting one to resemble the other) can help, but plain averaging cannot.
- **Interference is the normal failure.** The second input loses fifteen points. Methods that
  trim small changes from each task vector and resolve sign conflicts between them before adding
  reduce it; none removes it in general.
- **The scale must be chosen on held-out data.** Too small and each task is only partly there;
  too large and the base's own skills are overwritten. Here λ = 1.5 is already worse than 1.
- **Head and body.** Here each task has its own output head, untouched by the other task's
  fine-tuning. In a model where tasks share every weight, interference is harder to avoid.
- **A stand-in model.** Sixty-two weights, 30 training points, shapes in a square. Nothing here
  measures how often merging works for real fine-tuned models.

## In practice

Averaging the weights of models that share a starting point was studied by Wortsman and
colleagues (2022) as "model soups", which average copies fine-tuned with different settings;
Ilharco and colleagues (2023) introduced task vectors and task arithmetic, including adding
several and subtracting one to remove a behaviour. Later methods such as TIES-merging (Yadav and
colleagues, 2023) trim and align task vectors before adding them, and work on permutation
alignment (Ainsworth and colleagues, 2023) merges networks without a shared base by first
matching their neurons. Merging is now common for combining fine-tuned variants of open models.
The topic on low-rank adaptation shows another way to keep task-specific changes small and
separable, and the topic on the multilayer perceptron shows the network trained here.
