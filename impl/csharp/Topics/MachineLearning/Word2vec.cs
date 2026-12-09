// Word embeddings by skip-gram with negative sampling: words that appear in the same contexts end up near each other.
//
// Every word has two short vectors: an embedding v, drawn on the plane, used when the word is in the centre,
// and a context vector u, used when it is a neighbour. For each word in the corpus and each neighbour within
// the window, training raises sigmoid(u_neighbour . v_word) towards 1, and for a few words drawn at random from
// the corpus (negative samples) lowers sigmoid(u_sample . v_word) towards 0. Two words that keep the same
// company are pulled towards the same context vectors, so their embeddings move together.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Word2vec
{
    /// <summary>An embedding and a context vector, each two numbers, for every word of the vocabulary.</summary>
    public sealed class Embeddings
    {
        public readonly double[][] Vectors;
        public readonly double[][] Contexts;

        public Embeddings(int words, Prng prng)
        {
            // Small random starting vectors: identical vectors would get identical updates for ever.
            Vectors = new double[words][];
            Contexts = new double[words][];
            for (int w = 0; w < words; w++)
            {
                double x = prng.NextDouble() - 0.5;
                double y = prng.NextDouble() - 0.5;
                Vectors[w] = [x, y];
            }
            for (int w = 0; w < words; w++)
            {
                double x = prng.NextDouble() - 0.5;
                double y = prng.NextDouble() - 0.5;
                Contexts[w] = [x, y];
            }
        }

        /// <summary>sigmoid(u_context . v_word): the model's belief that <paramref name="context"/> appears near <paramref name="word"/>.</summary>
        public double Score(int word, int context)
        {
            double[] v = Vectors[word];
            double[] u = Contexts[context];
            return Fmath.Sigmoid(u[0] * v[0] + u[1] * v[1]);
        }

        /// <summary>
        /// One logistic-regression step on the pair: label 1 for a true neighbour, 0 for a negative sample.
        /// Moves the context vector now and adds the embedding's share to <paramref name="step"/>. Returns the pair's loss.
        /// </summary>
        public double Update(int word, int context, double label, double rate, double[] step)
        {
            double p = Score(word, context);
            double error = p - label; // the slope of the cross-entropy with respect to u . v
            double[] v = Vectors[word];
            double[] u = Contexts[context];
            step[0] -= rate * error * u[0];
            step[1] -= rate * error * u[1];
            u[0] -= rate * error * v[0];
            u[1] -= rate * error * v[1];
            if (label == 1.0)
            {
                return -Fmath.Log(Math.Max(p, 1e-12));
            }
            return -Fmath.Log(Math.Max(1.0 - p, 1e-12));
        }
    }

    /// <summary>Every (centre, neighbour) pair within <paramref name="window"/> places of each other in the same sentence, in reading order.</summary>
    public static List<(int Word, int Context)> Pairs(List<List<int>> sentences, int window)
    {
        var result = new List<(int, int)>();
        foreach (List<int> sentence in sentences)
        {
            for (int i = 0; i < sentence.Count; i++)
            {
                for (int j = i - window; j <= i + window; j++)
                {
                    if (j != i && j >= 0 && j < sentence.Count)
                    {
                        result.Add((sentence[i], sentence[j]));
                    }
                }
            }
        }
        return result;
    }

    /// <summary>One pass over every pair. Returns the average loss per pair.</summary>
    public static double Epoch(Embeddings model, List<(int Word, int Context)> training, List<int> corpus, int negatives,
        double rate, TracedPlane plane, List<int> points, Prng prng)
    {
        double total = 0.0;
        foreach (var (word, context) in training)
        {
            plane.Pair(points[word], points[context]);
            double[] step = [0.0, 0.0];
            total += model.Update(word, context, 1.0, rate, step);
            for (int n = 0; n < negatives; n++)
            {
                // A negative sample is a word drawn from the corpus, so frequent words are drawn more often.
                int sample = corpus[prng.NextInt(corpus.Count)];
                if (sample != context)
                {
                    total += model.Update(word, sample, 0.0, rate, step);
                }
            }
            double[] v = model.Vectors[word];
            v[0] += step[0];
            v[1] += step[1];
            plane.Move(points[word], v[0], v[1]);
        }
        return total / training.Count;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var vocabulary = new List<string>();
        var sentences = new List<List<int>>();
        foreach (JsonElement text in input.GetProperty("sentences").EnumerateArray())
        {
            var sentence = new List<int>();
            foreach (string token in text.GetString()!.Split(' '))
            {
                if (!vocabulary.Contains(token))
                {
                    vocabulary.Add(token);
                }
                sentence.Add(vocabulary.IndexOf(token));
            }
            sentences.Add(sentence);
        }
        List<int> corpus = sentences.SelectMany(sentence => sentence).ToList();
        List<(int Word, int Context)> training = Pairs(sentences, input.GetProperty("window").GetInt32());
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var model = new Embeddings(vocabulary.Count, prng);

        TracedPlane plane = t.Plane("embeddings", input.GetProperty("plane"));
        var points = new List<int>();
        for (int w = 0; w < vocabulary.Count; w++)
        {
            int point = plane.Add(model.Vectors[w][0], model.Vectors[w][1], vocabulary[w]);
            plane.Group(point, input.GetProperty("groups")[w].GetInt32());
            points.Add(point);
        }
        TracedPlot chart = t.Plot("loss", ["loss"], "epoch", "loss per pair");
        t.Set("pairs", training.Count);
        int negatives = input.GetProperty("negatives").GetInt32();
        double rate = input.GetProperty("rate").GetDouble();
        int epochs = input.GetProperty("epochs").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        for (int e = 1; e <= epochs; e++)
        {
            double loss = Epoch(model, training, corpus, negatives, rate, plane, points, prng);
            if (e == 1)
            {
                t.Note("Later epochs repeat exactly these steps. From here on the words are redrawn every few epochs");
                t.Pause(); // training goes on, but its steps are no longer recorded
            }
            if (e % every == 0 || e == epochs)
            {
                t.Resume();
                t.Set("epoch", e);
                for (int w = 0; w < vocabulary.Count; w++)
                {
                    plane.Move(points[w], model.Vectors[w][0], model.Vectors[w][1]);
                }
                chart.Add("loss", e, loss);
                t.Pause();
            }
        }
        t.Resume();
    }
}
