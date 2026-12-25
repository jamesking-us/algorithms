## The idea

**Linear discriminant analysis** (LDA), in Fisher's two-class form, looks for the line onto
which two labelled classes project as far apart as possible relative to their own spread.
Project every point onto a direction w; each class becomes a set of numbers with a mean and a
spread. Fisher's criterion is

    J(w) = (difference of the projected means)² / (sum of the projected spreads)

and the w that maximises it has a closed form:

    w = S_w⁻¹ (m_B − m_A)

where m_A and m_B are the class means and S_w, the **within-class scatter**, adds up the
outer products (x − m)(x − m)ᵀ of every point's offset from its own class mean. A new point
is put in class B when its projection lies past the midpoint of the two projected means.

On screen the two classes are coloured, and the first steps add a diamond for each **mean**.
The **within-class scatter** table then fills in its four entries (it is symmetric). The
**LDA direction** is drawn through the midpoint of the means, with the **boundary** at right
angles to it: one side is A, the other B. Points on the wrong side are marked
**misclassified**. For comparison the **PCA direction**, the direction of greatest spread of
all the points with the labels ignored, is drawn through the same midpoint and its errors
counted with the same threshold rule. Finally every point slides onto the LDA line: what is
left is the one number per point that LDA keeps.

## Why it works

Moving along w changes the projected means by w · (m_B − m_A) and the projected spread by
wᵀ S_w w. Maximising their ratio is a generalised eigenvalue problem, and with two classes its
answer is the single vector S_w⁻¹ (m_B − m_A). Multiplying by S_w⁻¹ turns the plain difference
of the means away from directions in which the classes are spread out: if the classes are
long in some direction, distance along it is cheap and does not count for much.

**Two long parallel clouds: PCA follows them, LDA cuts across** is the case that shows the
difference. Each class is a long thin cloud along the diagonal, the two side by side. PCA's
direction lies along the clouds (42.7°), where both classes project onto the same stretch of
line: with the midpoint threshold, 10 of the 18 points land on the wrong side. LDA's direction
(−45.8°) runs across them. Along it the classes are narrow and apart, and no point is
misclassified; after the final projection the two classes sit in two separate groups on the
line. The scatter table shows why: its off-diagonal entry 43.7 is nearly as large as its
diagonal ones, so S_w⁻¹ strongly penalises the diagonal.

**Classes apart along their spread: both directions agree** puts two round clouds side by
side along x. Here the greatest spread of all the data is the gap between the classes, so PCA
(8.7°) and LDA (0.4°) nearly coincide and both classify every point correctly. When the
classes are what makes the data spread out, the unsupervised method finds them too.

**Overlapping classes: the best line still misclassifies some** has two clouds that overlap.
No line separates them, and LDA's direction (−35.9°) still leaves 4 of 20 points on the wrong
side; PCA's (61.6°) leaves 7. LDA is optimal for its criterion, and for two Gaussian classes
with the same covariance it is the best possible linear rule, but it cannot separate what
overlaps.

## Cost

| Step | Cost |
|---|---|
| Class means | O(n · d) |
| Within-class scatter | O(n · d²) |
| Solving S_w w = m_B − m_A | O(d³) |
| Projecting a point | O(d) |

Here d = 2, so the inverse is written out: [[a, b], [b, c]]⁻¹ = [[c, −b], [−b, a]] / (ac − b²).
With k classes LDA finds up to k − 1 directions from an eigenproblem of S_w⁻¹ S_b, where S_b
is the between-class scatter.

## Pitfalls

- **Singular scatter.** If there are fewer points than dimensions, or a class lies exactly on
  a line, S_w has no inverse. This implementation falls back to the difference of the means;
  in practice a small multiple of the identity is added (regularised or shrinkage LDA).
- **Unequal shapes.** The midpoint threshold assumes both classes have the same spread and
  equal prior probability. If one class is much wider or much more common, the best threshold
  moves; quadratic discriminant analysis drops the shared-covariance assumption altogether.
- **Not PCA.** PCA ignores labels and finds where the data varies; LDA uses labels and finds
  where the classes differ. The first input is the standard example of PCA keeping exactly the
  wrong direction for classification.
- **Linear only.** Classes arranged as a ring and its centre, or as interleaved spirals, have
  no separating line at all.

## In practice

R. A. Fisher introduced the discriminant in 1936 on Edgar Anderson's iris measurements. LDA remains a
strong, fast baseline classifier and a common supervised dimensionality reduction before
another model: face recognition's "Fisherfaces" (1997) used PCA followed by LDA. scikit-learn's
`LinearDiscriminantAnalysis` offers both classification and projection, with a shrinkage
option for small samples; it is widely used for brain-computer interfaces, credit scoring and
in chemometrics, where there are many correlated measurements and few samples.
