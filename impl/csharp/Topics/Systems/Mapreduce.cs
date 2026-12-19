// MapReduce, counting words. Each map task reads one split of the input and emits a pair (word, 1)
// for every word; a combiner, if used, adds up the pairs of one task before they leave it. A partition
// function, hash(word) mod R, sends every pair for a word to the same one of R reducers. Each reducer
// sorts the pairs it received by word, so equal words sit together, and adds up each word's counts. The
// job ends when the slowest reducer does. Near the end of the map phase the master starts a backup copy
// of a task that is still running, and takes whichever copy finishes first.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class Mapreduce
{
    private const int Input = 0, PerItem = 1, Start = 2, Finish = 3; // the columns of the tasks table

    /// <summary>The 32-bit FNV-1a hash of an ASCII string.</summary>
    public static uint Fnv1a(string text)
    {
        uint h = 2166136261;
        foreach (char ch in text)
        {
            h ^= ch;
            h = unchecked(h * 16777619);
        }
        return h;
    }

    public static int Partition(string word, int reducers) => (int)(Fnv1a(word) % (uint)reducers);

    public sealed class Job
    {
        private readonly Tracer _t;
        private readonly List<string> _documents;
        private readonly TracedText _split;
        private readonly TracedBuckets _shuffle;
        private readonly List<(string Word, int Count)>[] _received; // each bucket's pairs
        private readonly TracedGrid _counts;

        public int Maps { get; }

        public TracedGrid Tasks { get; }

        public List<(string Word, int Count)> Output { get; } = [];

        public Job(List<string> documents, int reducers, Tracer t)
        {
            _t = t;
            _documents = documents;
            Maps = documents.Count;
            _split = t.Text("split", "");
            _shuffle = t.Buckets("shuffle", reducers, Enumerable.Range(0, reducers).Select(r => $"reducer {r}").ToList());
            _received = Enumerable.Range(0, reducers).Select(_ => new List<(string Word, int Count)>()).ToArray();
            List<string> rowLabels = Enumerable.Range(0, Maps).Select(m => $"M{m + 1}")
                .Concat(Enumerable.Range(0, reducers).Select(r => $"R{r}")).ToList();
            Tasks = t.Table("tasks", rowLabels, ["input", "per item", "start", "finish"]);
            _counts = t.Table("counts", [], ["reducer", "count"]);
        }

        public int Received(int r) => _received[r].Count;

        /// <summary>Send a pair to the reducer its word belongs to. Its entry is keyed by the map task.</summary>
        private void Emit(int m, string word, int count)
        {
            int r = Partition(word, _shuffle.Count);
            _shuffle.Put(r, m + 1, count, label: word);
            _received[r].Add((word, count));
        }

        /// <summary>Read one split and emit its pairs. Return how many pairs left the task.</summary>
        public int MapTask(int m, bool combiner)
        {
            string document = _documents[m];
            _split.Clear();
            _split.Append(document);
            string[] words = document.Split(' ');
            var localWords = new List<string>(); // with a combiner: each word once, in order of first appearance
            var localCounts = new List<int>();
            int start = 0;
            foreach (string word in words)
            {
                _split.Range("word", start, start + word.Length - 1);
                start += word.Length + 1;
                if (!combiner)
                {
                    Emit(m, word, 1);
                }
                else if (localWords.Contains(word))
                {
                    localCounts[localWords.IndexOf(word)]++;
                }
                else
                {
                    localWords.Add(word);
                    localCounts.Add(1);
                }
            }
            _split.Range("word", 1, 0);
            if (!combiner)
            {
                return words.Length;
            }
            for (int k = 0; k < localWords.Count; k++)
            {
                Emit(m, localWords[k], localCounts[k]);
            }
            return localWords.Count;
        }

        /// <summary>Each map task runs on its own worker for words[m] * speeds[m] ticks. With backup tasks,
        /// once only one task is still running, the worker that finished first runs a second copy of it.
        /// Return the time the map phase ends.</summary>
        public int ScheduleMaps(int[] words, int[] speeds, bool backup)
        {
            int[] finish = Enumerable.Range(0, Maps).Select(m => words[m] * speeds[m]).ToArray();
            for (int m = 0; m < Maps; m++)
            {
                Tasks.Set(m, Finish, finish[m]);
            }
            int end = finish.Max();
            if (!backup || Maps < 2)
            {
                return end;
            }
            int last = Array.IndexOf(finish, end); // the task still running when every other has finished
            int launch = Enumerable.Range(0, Maps).Where(m => m != last).Max(m => finish[m]);
            int idle = 0; // the worker that has been idle longest
            for (int m = 1; m < Maps; m++)
            {
                if (finish[m] < finish[idle])
                {
                    idle = m;
                }
            }
            int copy = launch + words[last] * speeds[idle];
            int row = Tasks.AddRow($"backup of M{last + 1}");
            Tasks.Set(row, Input, words[last]);
            Tasks.Set(row, PerItem, speeds[idle]);
            Tasks.Set(row, Start, launch);
            Tasks.Set(row, Finish, copy);
            if (copy < end)
            {
                Tasks.Mark(last, Finish, "rejected");
                Tasks.Mark(row, Finish, "done");
                _t.Note($"At tick {launch} only M{last + 1} is still running: a backup copy on the worker that ran M{idle + 1} finishes at {copy}, before the original would at {end}, so the original is killed");
                return copy;
            }
            Tasks.Mark(row, Finish, "rejected");
            _t.Note($"The backup copy of M{last + 1} would finish at {copy}, no sooner than the original: it is wasted work");
            return end;
        }

        /// <summary>Sort reducer r's pairs by word and add up each word's counts, one tick per pair. Return
        /// when the reducer finishes.</summary>
        public int Reduce(int r, int start)
        {
            var pairs = _received[r];
            int row = Maps + r;
            _shuffle.Probe(r);
            Tasks.Set(row, Start, start);
            Tasks.Set(row, Finish, start + pairs.Count);
            int[] order = Enumerable.Range(0, pairs.Count).ToArray();
            for (int i = 1; i < order.Length; i++) // insertion sort by word: stable, so equal words keep their order
            {
                int j = i;
                while (j > 0 && string.CompareOrdinal(pairs[order[j - 1]].Word, pairs[order[j]].Word) > 0)
                {
                    (order[j - 1], order[j]) = (order[j], order[j - 1]);
                    j--;
                }
            }
            int k = 0;
            while (k < order.Length)
            {
                string word = pairs[order[k]].Word;
                int total = 0;
                while (k < order.Length && pairs[order[k]].Word == word)
                {
                    _shuffle.Key(r, order[k]);
                    total += pairs[order[k]].Count;
                    k++;
                }
                int output = _counts.AddRow(word);
                _counts.Set(output, 0, r);
                _counts.Set(output, 1, total);
                Output.Add((word, total));
            }
            _shuffle.Mark(r, "done");
            return start + pairs.Count;
        }
    }

    /// <summary>Count the words of the documents. Return (word, count) for every word, reducer by reducer,
    /// each reducer's words in sorted order.</summary>
    public static List<(string Word, int Count)> Count(List<string> documents, int reducers, bool combiner, int[] speeds,
        bool backup, Tracer t)
    {
        var job = new Job(documents, reducers, t);
        int[] words = documents.Select(document => document.Split(' ').Length).ToArray();
        int shuffled = 0;
        for (int m = 0; m < job.Maps; m++)
        {
            t.Set("task", $"M{m + 1}");
            job.Tasks.Set(m, Input, words[m]);
            job.Tasks.Set(m, PerItem, speeds[m]);
            job.Tasks.Set(m, Start, 0);
            shuffled += job.MapTask(m, combiner);
            t.Set("pairs shuffled", shuffled);
        }
        t.Set("task", null);
        if (combiner)
        {
            t.Note($"With the combiner {shuffled} pairs cross the network; without it there would be {words.Sum()}");
        }
        int mapEnd = job.ScheduleMaps(words, speeds, backup);
        t.Set("map phase ends", mapEnd);
        int heaviest = 0;
        for (int r = 0; r < reducers; r++)
        {
            job.Tasks.Set(job.Maps + r, Input, job.Received(r));
            job.Tasks.Set(job.Maps + r, PerItem, 1);
            if (job.Received(r) > job.Received(heaviest))
            {
                heaviest = r;
            }
        }
        if (2 * job.Received(heaviest) * reducers > 3 * shuffled) // more than half as much again as its fair share
        {
            t.Note($"Reducer {heaviest} receives {job.Received(heaviest)} of the {shuffled} pairs: the job must wait for it");
        }
        int jobEnd = mapEnd;
        for (int r = 0; r < reducers; r++)
        {
            jobEnd = Math.Max(jobEnd, job.Reduce(r, mapEnd));
        }
        t.Set("job ends", jobEnd);
        return job.Output;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Reduced");
        t.Legend("rejected", "Killed");
        List<string> documents = input.GetProperty("documents").EnumerateArray().Select(d => d.GetString()!).ToList();
        int[] speeds = input.GetProperty("speeds").EnumerateArray().Select(s => s.GetInt32()).ToArray();
        Count(documents, input.GetProperty("reducers").GetInt32(), input.GetProperty("combiner").GetBoolean(), speeds,
            input.GetProperty("backup").GetBoolean(), t);
    }
}
