// A cuckoo filter: a few bits per word answer "was this word added?" with "definitely not"
// or "probably yes". It keeps a short fingerprint of each word in one of two buckets, and unlike
// a Bloom filter it can remove a word again.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// A multiset of words stored as fingerprints in buckets of <c>slots</c> entries each.
/// The number of buckets must be a power of two, at least 2, so that <c>i xor Offset(f)</c> always
/// names another bucket and applying it twice leads back to <c>i</c>.
/// </summary>
public sealed class CuckooFilter(Tracer t, int buckets, int slots, ulong seed)
{
    /// <summary>Fingerprints run from 1 to 15: four bits, with 0 kept for "empty".</summary>
    public const int Fingerprints = 15;
    /// <summary>Fingerprints one insert may push out before the filter counts as full.</summary>
    public const int MaxKicks = 8;

    private readonly Prng _prng = new(seed);
    private readonly TracedBuckets _table = t.Buckets("filter", buckets);
    private int _stash; // a fingerprint with no bucket after a failed insert; 0 when there is none
    private int _stashBucket;

    /// <summary>A number computed from every letter of the word. Each multiplier gives a different function.</summary>
    public static int HashOf(string word, int multiplier)
    {
        long h = 0;
        foreach (char letter in word)
        {
            h = (h * multiplier + letter) & 0x7FFFFFFF; // keep 31 bits: the same in every language
        }
        return (int)h;
    }

    /// <summary>A hash of the fingerprint alone, so that either bucket can be found from the other.</summary>
    public static int FingerprintHash(int fingerprint) => (int)(fingerprint * 2654435761L % 4294967296L / 65536);

    public int Fingerprint(string word) => HashOf(word, 37) % Fingerprints + 1;

    public int FirstBucket(string word) => HashOf(word, 31) % _table.Count;

    /// <summary>What to xor a bucket number with to reach the other bucket: from 1 to buckets - 1, never 0.</summary>
    public int Offset(int fingerprint) => 1 + FingerprintHash(fingerprint) % (_table.Count - 1);

    /// <summary>The fingerprint's other bucket, worked out from this one and the fingerprint alone.</summary>
    public int OtherBucket(int bucket, int fingerprint) => bucket ^ Offset(fingerprint);

    /// <summary>The word's fingerprint and its two buckets, shown in the variables panel.</summary>
    private (int Fingerprint, int First, int Second) Locate(string word)
    {
        int fingerprint = Fingerprint(word);
        int first = FirstBucket(word);
        int second = OtherBucket(first, fingerprint);
        t.Set("fingerprint", $"{word}: {fingerprint}");
        t.Set("buckets", $"i1 = {first}, i2 = {first} xor {Offset(fingerprint)} = {second}");
        return (fingerprint, first, second);
    }

    /// <summary>Where the fingerprint is in the bucket, or -1.</summary>
    private int Find(int bucket, int fingerprint)
    {
        _table.Probe(bucket);
        for (int i = 0; i < _table.Size(bucket); i++)
        {
            if (_table.Key(bucket, i) == fingerprint)
            {
                return i;
            }
        }
        return -1;
    }

    /// <summary>Store the word's fingerprint. Returns false if the filter is already full.</summary>
    public bool Add(string word)
    {
        if (_stash != 0)
        {
            t.Note("The filter is full: a fingerprint is already waiting in the stash");
            return false;
        }
        var (fingerprint, first, second) = Locate(word);
        foreach (int home in new[] { first, second })
        {
            _table.Probe(home);
            if (_table.Size(home) < slots)
            {
                _table.Put(home, fingerprint);
                return true;
            }
        }
        // Both buckets are full: push a fingerprint out and send it to its other bucket.
        int bucket = _prng.NextInt(2) == 0 ? first : second;
        for (int kick = 0; kick < MaxKicks; kick++)
        {
            int victimSlot = _prng.NextInt(slots);
            int victim = _table.Key(bucket, victimSlot);
            _table.Remove(bucket, victimSlot);
            _table.Put(bucket, fingerprint);
            fingerprint = victim;
            bucket = OtherBucket(bucket, fingerprint);
            t.Note($"Fingerprint {fingerprint} is pushed out and goes to its other bucket, {bucket}");
            _table.Probe(bucket);
            if (_table.Size(bucket) < slots)
            {
                _table.Put(bucket, fingerprint);
                return true;
            }
        }
        t.Note($"{MaxKicks} fingerprints moved and {fingerprint} still has no room: keep it in the stash");
        _stash = fingerprint;
        _stashBucket = bucket;
        t.Set("stash", $"{fingerprint} (bucket {bucket})");
        return true;
    }

    private bool InStash(int fingerprint, int first, int second) =>
        _stash == fingerprint && (_stashBucket == first || _stashBucket == second);

    /// <summary>False means the word was never added. True means it probably was.</summary>
    public bool MightContain(string word)
    {
        var (fingerprint, first, second) = Locate(word);
        if (Find(first, fingerprint) != -1 || Find(second, fingerprint) != -1)
        {
            t.Note($"{word}: probably added, because fingerprint {fingerprint} is in one of its buckets");
            return true;
        }
        if (InStash(fingerprint, first, second))
        {
            t.Note($"{word}: probably added, because fingerprint {fingerprint} is in the stash");
            return true;
        }
        t.Note($"{word}: definitely not added, because neither bucket holds fingerprint {fingerprint}");
        return false;
    }

    /// <summary>Remove one copy of the word's fingerprint. Only remove words that were added.</summary>
    public bool Remove(string word)
    {
        var (fingerprint, first, second) = Locate(word);
        foreach (int bucket in new[] { first, second })
        {
            int i = Find(bucket, fingerprint);
            if (i != -1)
            {
                _table.Remove(bucket, i);
                return true;
            }
        }
        if (InStash(fingerprint, first, second))
        {
            _stash = 0;
            t.Set("stash", null);
            return true;
        }
        return false;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var words = new CuckooFilter(t, input.GetProperty("buckets").GetInt32(), input.GetProperty("slots").GetInt32(),
            input.GetProperty("seed").GetUInt64());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string word = operation[1].GetString()!;
            switch (operation[0].GetString())
            {
                case "add":
                    words.Add(word);
                    break;
                case "query":
                    words.MightContain(word);
                    break;
                case "remove":
                    words.Remove(word);
                    break;
            }
        }
    }
}
