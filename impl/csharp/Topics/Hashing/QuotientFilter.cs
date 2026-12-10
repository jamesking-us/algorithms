// A quotient filter: a compact table of hash fingerprints that answers "was this word added?"
// with "definitely not" or "probably yes". Each fingerprint is split into a quotient, which picks
// a slot, and a remainder, which is stored; three bits per slot say where each remainder belongs.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// A set of words kept as fingerprints of q + r bits in 2^q slots.
/// The top q bits of a fingerprint, its quotient, name its home slot; the slot stores only
/// the low r bits, its remainder. Remainders with the same quotient sit together in a run, runs
/// sit in order of quotient, and a run is pushed right when the slots it wants are taken. In each
/// slot, <c>occupied</c> says some fingerprint has this slot as its home, <c>continuation</c> that the
/// remainder here is not the first of its run, and <c>shifted</c> that it is not in its home slot.
/// </summary>
public sealed class QuotientFilter
{
    private const int Occupied = 0; // the rows of the table
    private const int Continuation = 1;
    private const int Shifted = 2;
    private const int Remainder = 3;

    private readonly Tracer _t;
    private readonly int _q;
    private readonly int _r;
    private readonly int _size;
    private readonly TracedGrid _slots;
    private readonly List<int> _marked = []; // cells the last operation marked, as row * size + slot
    private bool _walked; // whether the last operation showed where a cluster and a run start

    /// <summary>The number of fingerprints stored.</summary>
    public int Count { get; private set; }

    public QuotientFilter(Tracer t, int quotientBits, int remainderBits)
    {
        _t = t;
        _q = quotientBits;
        _r = remainderBits;
        _size = 1 << quotientBits;
        var columns = new List<string>();
        for (int slot = 0; slot < _size; slot++)
        {
            columns.Add(slot.ToString());
        }
        _slots = t.Table("slots", ["occupied", "continuation", "shifted", "remainder"], columns);
        t.Legend("target", "Home slot");
        t.Legend("path", "Run");
        t.Legend("done", "Match");
    }

    /// <summary>A number computed from every letter of the word.</summary>
    public static long HashOf(string word)
    {
        long h = 0;
        foreach (char letter in word)
        {
            h = (h * 31 + letter) & 0x7FFFFFFF; // keep 31 bits: the same in every language
        }
        return h;
    }

    /// <summary>The top <c>bits</c> bits of the word's hash, multiplied by a constant to mix the letters together.</summary>
    public static int FingerprintOf(string word, int bits)
    {
        long mixed = HashOf(word) * 2654435761L % 4294967296L;
        return (int)(mixed >> (32 - bits));
    }

    /// <summary>x written in <c>width</c> binary digits.</summary>
    private static string Binary(int x, int width)
    {
        var digits = new StringBuilder();
        for (int k = width - 1; k >= 0; k--)
        {
            digits.Append(((x >> k) & 1) == 1 ? '1' : '0');
        }
        return digits.ToString();
    }

    /// <summary>The word's quotient and remainder, shown in binary.</summary>
    public (int Quotient, int Remainder) Split(string word)
    {
        int fingerprint = FingerprintOf(word, _q + _r);
        int quotient = fingerprint >> _r;
        int remainder = fingerprint & ((1 << _r) - 1);
        _t.Set("fingerprint", $"{word}: {Binary(quotient, _q)} {Binary(remainder, _r)}, quotient {quotient}, remainder {remainder}");
        return (quotient, remainder);
    }

    private bool Bit(int row, int slot) => _slots.Get(row, slot) == 1;

    /// <summary>Set or clear one bit, writing only if it changes. A clear bit is shown empty.</summary>
    private void WriteBit(int row, int slot, bool on)
    {
        if (on && _slots.Value(row, slot) == 0)
        {
            _slots.Set(row, slot, 1);
        }
        else if (!on && _slots.Value(row, slot) == 1)
        {
            _slots.Clear(row, slot);
        }
    }

    /// <summary>A slot holds no remainder exactly when all three of its bits are clear.</summary>
    private bool IsEmpty(int slot) => !Bit(Occupied, slot) && !Bit(Continuation, slot) && !Bit(Shifted, slot);

    private int Next(int slot) => (slot + 1) % _size;

    /// <summary>
    /// The slot where the run of <c>quotient</c> starts, or would start. Its occupied bit must be set.
    /// Walk back to the start of the cluster, the nearest slot whose remainder is not shifted.
    /// From there, runs come in order of quotient: skip one run for each occupied slot passed
    /// on the way forward to the home slot.
    /// </summary>
    private int RunStart(int quotient)
    {
        int b = quotient;
        while (Bit(Shifted, b))
        {
            b = (b + _size - 1) % _size;
        }
        _t.Set("cluster start", b);
        int s = b;
        while (b != quotient)
        {
            s = Next(s); // skip the rest of the run that starts at s
            while (Bit(Continuation, s))
            {
                s = Next(s);
            }
            b = Next(b); // and go on to the next home slot that has a run
            while (!Bit(Occupied, b))
            {
                b = Next(b);
            }
        }
        _t.Set("run start", s);
        _walked = true;
        return s;
    }

    /// <summary>False means the word was never added. True means it probably was.</summary>
    public bool MightContain(string word)
    {
        ClearMarks();
        (int quotient, int remainder) = Split(word);
        Mark(Occupied, quotient, "target");
        if (!Bit(Occupied, quotient))
        {
            _t.Note($"{word}: definitely not added, because no fingerprint has slot {quotient} as its home");
            return false;
        }
        int s = RunStart(quotient);
        while (true)
        {
            Mark(Remainder, s, "path");
            if (_slots.Get(Remainder, s) == remainder)
            {
                Mark(Remainder, s, "done");
                _t.Note($"{word}: probably added, because its run holds remainder {remainder}");
                return true;
            }
            s = Next(s);
            if (!Bit(Continuation, s))
            {
                break;
            }
        }
        _t.Note($"{word}: definitely not added, because its run has no remainder {remainder}");
        return false;
    }

    /// <summary>Store the word's fingerprint. Returns false if it is already there or no slot is free.</summary>
    public bool Add(string word)
    {
        ClearMarks();
        (int quotient, int remainder) = Split(word);
        Mark(Occupied, quotient, "target");
        if (Count == _size)
        {
            _t.Note("Every slot is taken: the filter is full");
            return false;
        }
        if (IsEmpty(quotient))
        {
            _slots.Set(Remainder, quotient, remainder);
            WriteBit(Occupied, quotient, true);
            Count++;
            _t.Note($"Slot {quotient} is empty: the remainder goes straight into its home");
            return true;
        }
        bool hasRun = Bit(Occupied, quotient);
        WriteBit(Occupied, quotient, true); // set first, so the walk below stops at this slot
        int s = RunStart(quotient);
        if (hasRun)
        {
            _t.Note($"Slot {quotient} already has a run, starting at slot {s}: the remainder joins its end");
            // Look along the run for the remainder, and add it after the run's last remainder.
            while (true)
            {
                Mark(Remainder, s, "path");
                if (_slots.Get(Remainder, s) == remainder)
                {
                    _t.Note($"Remainder {remainder} is already in the run: nothing to add");
                    return false;
                }
                s = Next(s);
                if (!Bit(Continuation, s))
                {
                    break;
                }
            }
        }
        else
        {
            _t.Note($"Slot {quotient} gets a new run, at slot {s}: after the runs of the home slots before it");
        }
        InsertAt(s, remainder, hasRun, s != quotient);
        Count++;
        return true;
    }

    /// <summary>Put a remainder in slot s, first moving everything from s up to the next empty slot one to the right.</summary>
    private void InsertAt(int s, int remainder, bool continuation, bool shifted)
    {
        int e = s;
        while (!IsEmpty(e))
        {
            e = Next(e);
        }
        int last = (e + _size - 1) % _size;
        if (last == s)
        {
            _t.Note($"Make room: move the remainder in slot {s} one slot right");
        }
        else if (e != s)
        {
            _t.Note($"Make room: move the remainders in slots {s} to {last} one slot right");
        }
        int j = e;
        while (j != s)
        {
            int i = (j + _size - 1) % _size;
            int moved = _slots.Get(Remainder, i);
            _slots.Set(Remainder, j, moved);
            WriteBit(Continuation, j, _slots.Value(Continuation, i) == 1);
            WriteBit(Shifted, j, true); // one slot further from its home than before
            j = i;
        }
        _slots.Set(Remainder, s, remainder);
        WriteBit(Continuation, s, continuation);
        WriteBit(Shifted, s, shifted);
    }

    private void Mark(int row, int slot, string state)
    {
        _slots.Mark(row, slot, state);
        int cell = row * _size + slot;
        if (!_marked.Contains(cell))
        {
            _marked.Add(cell);
        }
    }

    /// <summary>Clear what the last operation marked and showed.</summary>
    private void ClearMarks()
    {
        foreach (int cell in _marked)
        {
            _slots.Mark(cell / _size, cell % _size, "idle");
        }
        _marked.Clear();
        if (_walked)
        {
            _t.Set("cluster start", null);
            _t.Set("run start", null);
            _walked = false;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int quotientBits = input.GetProperty("quotient_bits").GetInt32();
        int remainderBits = input.GetProperty("remainder_bits").GetInt32();
        var words = new QuotientFilter(t, quotientBits, remainderBits);
        var added = new List<string>();
        int width = quotientBits + remainderBits;
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            string word = operation[1].GetString()!;
            if (name == "add")
            {
                words.Add(word);
                added.Add(word);
            }
            else if (name == "query" && words.MightContain(word) && !added.Contains(word))
            {
                string twin = added.First(other => FingerprintOf(other, width) == FingerprintOf(word, width));
                t.Note($"A false positive: {word} was never added, but {twin} has the same fingerprint");
            }
        }
    }
}
