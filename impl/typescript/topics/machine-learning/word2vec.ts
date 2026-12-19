// Word embeddings by skip-gram with negative sampling: words that appear in the same contexts end up near each other.
//
// Every word has two short vectors: an embedding v, drawn on the plane, used when the word is in the centre,
// and a context vector u, used when it is a neighbour. For each word in the corpus and each neighbour within
// the window, training raises sigmoid(u_neighbour . v_word) towards 1, and for a few words drawn at random from
// the corpus (negative samples) lowers sigmoid(u_sample . v_word) towards 0. Two words that keep the same
// company are pulled towards the same context vectors, so their embeddings move together.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

/** An embedding and a context vector, each two numbers, for every word of the vocabulary. */
class Embeddings {
  readonly vectors: number[][] = [];
  readonly contexts: number[][] = [];

  constructor(words: number, prng: Prng) {
    // Small random starting vectors: identical vectors would get identical updates for ever.
    for (let w = 0; w < words; w++) {
      const x = prng.nextDouble() - 0.5;
      const y = prng.nextDouble() - 0.5;
      this.vectors.push([x, y]);
    }
    for (let w = 0; w < words; w++) {
      const x = prng.nextDouble() - 0.5;
      const y = prng.nextDouble() - 0.5;
      this.contexts.push([x, y]);
    }
  }

  /** sigmoid(u_context . v_word): the model's belief that `context` appears near `word`. */
  score(word: number, context: number): number {
    const v = this.vectors[word];
    const u = this.contexts[context];
    return fmath.sigmoid(u[0] * v[0] + u[1] * v[1]);
  }

  /** One logistic-regression step on the pair: label 1 for a true neighbour, 0 for a negative sample.
   *
   * Moves the context vector now and adds the embedding's share to `step`. Returns the pair's loss. */
  update(word: number, context: number, label: number, rate: number, step: number[]): number {
    const p = this.score(word, context);
    const error = p - label; // the slope of the cross-entropy with respect to u . v
    const v = this.vectors[word];
    const u = this.contexts[context];
    step[0] -= rate * error * u[0];
    step[1] -= rate * error * u[1];
    u[0] -= rate * error * v[0];
    u[1] -= rate * error * v[1];
    if (label === 1.0) {
      return -fmath.log(Math.max(p, 1e-12));
    }
    return -fmath.log(Math.max(1.0 - p, 1e-12));
  }
}

/** Every (centre, neighbour) pair within `window` places of each other in the same sentence, in reading order. */
function pairs(sentences: number[][], window: number): [number, number][] {
  const result: [number, number][] = [];
  for (const sentence of sentences) {
    for (let i = 0; i < sentence.length; i++) {
      for (let j = i - window; j < i + window + 1; j++) {
        if (j !== i && 0 <= j && j < sentence.length) {
          result.push([sentence[i], sentence[j]]);
        }
      }
    }
  }
  return result;
}

/** One pass over every pair. Returns the average loss per pair. */
function epoch(
  model: Embeddings,
  training: [number, number][],
  corpus: number[],
  negatives: number,
  rate: number,
  plane: TracedPlane,
  points: number[],
  prng: Prng,
): number {
  let total = 0.0;
  for (const [word, context] of training) {
    plane.pair(points[word], points[context]);
    const step = [0.0, 0.0];
    total += model.update(word, context, 1.0, rate, step);
    for (let n = 0; n < negatives; n++) {
      // A negative sample is a word drawn from the corpus, so frequent words are drawn more often.
      const sample = corpus[prng.nextInt(corpus.length)];
      if (sample !== context) {
        total += model.update(word, sample, 0.0, rate, step);
      }
    }
    const v = model.vectors[word];
    v[0] += step[0];
    v[1] += step[1];
    plane.move(points[word], v[0], v[1]);
  }
  return total / training.length;
}

interface Input {
  sentences: string[];
  window: number;
  seed: number;
  plane: PlaneSpec;
  groups: number[];
  negatives: number;
  rate: number;
  epochs: number;
  every: number;
}

export function run(input: Input, t: Tracer): void {
  const vocabulary: string[] = [];
  const sentences: number[][] = [];
  for (const text of input.sentences) {
    const sentence: number[] = [];
    for (const token of text.split(' ')) {
      if (!vocabulary.includes(token)) {
        vocabulary.push(token);
      }
      sentence.push(vocabulary.indexOf(token));
    }
    sentences.push(sentence);
  }
  const corpus = sentences.flat();
  const training = pairs(sentences, input.window);
  const prng = new Prng(input.seed);
  const model = new Embeddings(vocabulary.length, prng);

  const plane = t.plane('embeddings', input.plane);
  const points: number[] = [];
  for (let w = 0; w < vocabulary.length; w++) {
    const point = plane.add(model.vectors[w][0], model.vectors[w][1], vocabulary[w]);
    plane.group(point, input.groups[w]);
    points.push(point);
  }
  const chart = t.plot('loss', ['loss'], 'epoch', 'loss per pair');
  t.set('pairs', training.length);
  const negatives = input.negatives;
  const rate = input.rate;
  const epochs = input.epochs;
  const every = input.every;
  for (let e = 1; e <= epochs; e++) {
    const loss = epoch(model, training, corpus, negatives, rate, plane, points, prng);
    if (e === 1) {
      t.note('Later epochs repeat exactly these steps. From here on the words are redrawn every few epochs');
      t.pause(); // training goes on, but its steps are no longer recorded
    }
    if (e % every === 0 || e === epochs) {
      t.resume();
      t.set('epoch', e);
      for (let w = 0; w < vocabulary.length; w++) {
        plane.move(points[w], model.vectors[w][0], model.vectors[w][1]);
      }
      chart.add('loss', e, loss);
      t.pause();
    }
  }
  t.resume();
}
