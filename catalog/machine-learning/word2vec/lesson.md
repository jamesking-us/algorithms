## The idea

**Word embeddings** give every word a short vector of numbers, so that words used in similar
ways get similar vectors. The idea behind them is the **distributional hypothesis**: "you
shall know a word by the company it keeps". **Skip-gram** (word2vec, 2013) learns the
vectors by trying to predict, from a word, the words around it.

Every word has two vectors: an **embedding** v, used when the word is in the centre, and a
**context vector** u, used when it is a neighbour. Here both have two numbers, so the
embeddings can be drawn on a plane. The model's belief that word c appears near word w is
sigmoid(u_c · v_w).

Training walks through the **sentences**. Each word and each neighbour within **window**
places of it form a **pair**, and for each pair:

1. **Pull**: raise sigmoid(u_c · v_w) towards 1 for the true neighbour c.
2. **Push**: draw **negatives** words at random from the corpus (so frequent words are drawn
   more often), skip any that is the neighbour itself, and lower sigmoid(u_s · v_w) towards 0
   for each of them.

Each of these is one step of logistic regression at the **rate** from the input: the context
vector moves at once, and the embedding moves by the sum of its steps at the end of the pair.

On screen the **embeddings** plane shows each word's v, coloured by the **groups** given in
the input (these colours are only for reading the picture; training never sees them). The
first epoch is shown pair by pair: a line joins the word to its neighbour, then the word
moves. Later epochs run unseen; every `every` epochs all words are redrawn and the **loss**
chart gets the average loss per pair for that epoch. The context vectors are not drawn.

## Why it works

Two words that keep the same company are pulled towards the same context vectors, so their
embeddings are pushed in the same directions and end up close. Negative sampling keeps the
picture from collapsing: without it, the cheapest way to make every u · v large is to point
every vector the same way.

**Animals, verbs, colours and fruits: four groups gather** uses twelve two-word sentences:
"cat sleeps", "dog runs", "red apple", "green pear", and so on, 24 pairs in all. Cat, dog and
cow all appear next to sleeps and runs; apple, cherry and pear next to red and green. After
60 epochs the four groups sit in four separate places: the animals near (0.7, 0.7), the verbs
near (−0.4, −1.0), the fruits near (2.5, 0.2) and the colours near (0.9, −2.6). The loss
falls from 1.93 to about 1.2 but stays noisy: the negatives are random, and a negative can
be a word that really is a neighbour in another sentence.

**No negative samples: colours and fruits collapse together** trains on the same pairs with
only the pull. The loss falls smoothly to 0.005, which looks perfect, but it only measures
the pulls. The colours and fruits end up in one clump, red at (1.71, −1.91) among apple,
cherry and pear: nothing told the model that a colour is not a fruit. (The animals and verbs
happen to stay apart here because of where they started, not because of anything learnt.)

**Five negatives from ten words: real neighbours get pushed away** draws five negatives per
pair. With only ten different words, about one draw in eight for an animal is the other verb,
which really is its neighbour; the pushes outweigh the single pull. The loss stays above 2,
and the animals and the verbs end in one clump around (0.9, 0).

**Animals and foods both sit beside verbs, so they mix** uses three-word sentences such as
"cat drinks milk". With a window of 1, the only neighbours of cat are drinks and eats, and
the only neighbour of milk is drinks. Animals and foods keep the same company, so the method
puts them together: all seven nouns end in one clump on the left, and only the two verbs
stand apart. The embedding measures how words are used, not what they mean.

## Cost

| Measure | Cost |
|---|---|
| One pair | O(k · d): one pull and k pushes on d-number vectors |
| One epoch | O(N · w · k · d) for N words in the corpus and a window of w |
| Memory | O(V · d): two vectors for each of V words |

The full softmax over the vocabulary would cost O(V · d) per pair; negative sampling
replaces it with k random words, which is what made training on billions of words practical.

## Pitfalls

- **The window decides what "similar" means.** A small window groups words that can replace
  each other (cat, dog); a large one groups words about the same topic (cat, milk, purr).
  The last input shows a small window grouping words with the same neighbours, which here
  are animals and foods alike.
- **Negatives must be unlikely neighbours.** Real vocabularies have tens of thousands of
  words, so a random word is almost never a true neighbour. In a toy corpus it often is, as
  the five-negative input shows; real word2vec also draws by frequency to the power 3/4 and
  drops very frequent words.
- **The loss is not the goal.** Without negatives the loss reaches nearly 0 and the
  embeddings are worse. Judge embeddings by what they are used for.
- **Two dimensions are very few.** Real embeddings use 100 to 1000 numbers. In two, unrelated
  groups often have to share space.
- **Random start.** The vectors start between −0.5 and 0.5 from the seeded generator; if
  they started equal they would receive the same updates for ever.

## In practice

Mikolov and colleagues published word2vec in 2013, with skip-gram and its mirror image CBOW,
and it made pretrained embeddings a standard first layer for language tasks. GloVe (2014)
reaches similar vectors from co-occurrence counts, and fastText (2016) adds pieces of words
so that unseen words get vectors. Famous properties such as king − man + woman ≈ queen come
from these embeddings. Contextual models such as BERT and GPT now give each occurrence of a
word its own vector, but the same skip-gram with negative sampling is still used to embed
items that are not words: products in shopping sessions, nodes in graphs (DeepWalk,
node2vec) and songs in playlists.
