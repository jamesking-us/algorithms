// Asymmetric numeral systems (rANS): the whole message lives in one integer, the state. Coding a
// symbol of frequency f out of a total M multiplies the state by about M / f, so it gains about
// log2(M / f) bits; renormalising shifts low bits out to a stream so the state stays small.
//
// The encoder works through the message backwards and the decoder pops the symbols off forwards,
// reading the shifted-out bits back in the opposite order, like a stack. Everything is integer
// arithmetic: frequencies out of a small total, a state below 2 * LOWER.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class AsymmetricNumeralSystems
{
    private const int Freq = 0, Start = 1, Huffman = 2; // the rows of the model
    private const int Scale = 2; // the state is kept in [LOWER, 2 * LOWER) with LOWER = Scale * total

    /// <summary>The value in binary digits, most significant first.</summary>
    public static string Binary(int value)
    {
        string digits = "";
        while (value > 0)
        {
            digits = (value % 2).ToString() + digits;
            value /= 2;
        }
        return digits != "" ? digits : "0";
    }

    /// <summary>The code length of each symbol in a Huffman code for these frequencies, for comparison.
    /// Merge the two lightest groups until one is left; every merge adds a bit to each symbol in
    /// them. Ties go to the group that comes first.</summary>
    public static int[] HuffmanLengths(IReadOnlyList<int> freqs)
    {
        var groups = new List<List<int>>();
        for (int s = 0; s < freqs.Count; s++) groups.Add([s]);
        var weights = new List<int>(freqs);
        int[] lengths = new int[freqs.Count];
        while (groups.Count > 1)
        {
            int a = 0;
            for (int g = 1; g < groups.Count; g++)
            {
                if (weights[g] < weights[a]) a = g;
            }
            int b = a == 0 ? 1 : 0;
            for (int g = 0; g < groups.Count; g++)
            {
                if (g != a && weights[g] < weights[b]) b = g;
            }
            int first = Math.Min(a, b), second = Math.Max(a, b);
            foreach (int s in groups[a]) lengths[s]++;
            foreach (int s in groups[b]) lengths[s]++;
            groups[first].AddRange(groups[second]);
            weights[first] += weights[second];
            groups.RemoveAt(second);
            weights.RemoveAt(second);
        }
        return lengths.Select(length => Math.Max(length, 1)).ToArray();
    }

    /// <summary>Each symbol's frequency, where its slots start, and its Huffman code length.</summary>
    public static TracedGrid BuildModel(string symbols, IReadOnlyList<int> freqs, Tracer t)
    {
        TracedGrid model = t.Table("model", ["freq", "start", "Huffman bits"], symbols.Select(ch => ch.ToString()).ToList());
        int[] lengths = HuffmanLengths(freqs);
        int below = 0;
        for (int column = 0; column < symbols.Length; column++)
        {
            model.Set(Freq, column, freqs[column]);
            model.Set(Start, column, below);
            model.Set(Huffman, column, lengths[column]);
            below += freqs[column];
        }
        return model;
    }

    /// <summary>Push the symbols onto the state, last symbol first. Returns the final state.</summary>
    public static int Encode(TracedText message, string symbols, TracedGrid model, int total, TracedText slots,
        TracedText state, TracedText bits, Tracer t)
    {
        int lower = Scale * total;
        int x = lower;
        for (int i = message.Length - 1; i >= 0; i--)
        {
            int column = symbols.IndexOf(message.Get(i));
            int f = model.Get(Freq, column);
            int start = model.Get(Start, column);
            // Renormalise: shift bits out until coding the symbol will land in [lower, 2 * lower).
            while (x >= 2 * Scale * f)
            {
                int bit = x % 2;
                x /= 2;
                state.Remove(state.Length - 1);
                bits.Append(bit.ToString());
            }
            // The symbol's x-th slot: x / f full rounds of the total, then slot x % f of its own.
            x = (x / f) * total + start + x % f;
            state.Splice(0, state.Length, Binary(x));
            slots.Pointer("slot", x % total);
            t.Set("state", x);
            message.Mark(i, "done");
        }
        return x;
    }

    /// <summary>Pop the symbols off the state, first symbol first, reading bits back in from the end of the stream.</summary>
    public static int Decode(int x, int count, string symbols, TracedGrid model, int total, TracedText slots,
        TracedText state, TracedText bits, TracedText decoded, Tracer t)
    {
        int lower = Scale * total;
        for (int k = 0; k < count; k++)
        {
            int slot = x % total;
            slots.Pointer("slot", slot);
            char symbol = slots.Get(slot); // the slot says which symbol was pushed last
            int column = symbols.IndexOf(symbol);
            int f = model.Get(Freq, column);
            int start = model.Get(Start, column);
            x = f * (x / total) + slot - start;
            state.Splice(0, state.Length, Binary(x));
            decoded.Append(symbol.ToString());
            while (x < lower)
            {
                int bit = bits.Peek(bits.Length - 1) - '0';
                bits.Remove(bits.Length - 1);
                x = 2 * x + bit;
                state.Append(bit.ToString());
            }
            t.Set("state", x);
        }
        return x;
    }

    /// <summary>The number to two decimal places, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        int hundredths = (int)(value * 100.0 + 0.5);
        return $"{hundredths / 100}.{hundredths % 100 / 10}{hundredths % 10}";
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string symbols = input.GetProperty("symbols").GetString()!;
        var freqs = input.GetProperty("freqs").EnumerateArray().Select(f => f.GetInt32()).ToList();
        t.Legend("done", "Coded");
        TracedGrid model = BuildModel(symbols, freqs, t);
        int total = freqs.Sum();
        string allSlots = "";
        for (int s = 0; s < symbols.Length; s++) allSlots += new string(symbols[s], freqs[s]);
        TracedText slots = t.Text("slots", allSlots);
        TracedText message = t.Text("message", input.GetProperty("message").GetString()!);
        TracedText state = t.Text("state", Binary(Scale * total));
        TracedText bits = t.Text("bits", "");
        t.Set("state", Scale * total);
        int x = Encode(message, symbols, model, total, slots, state, bits, t);

        // Sizes: the bits shifted out, plus the final state without its leading 1, which is always there.
        int stateBits = Binary(Scale * total).Length - 1;
        int ans = bits.Length + stateBits;
        int huffman = 0;
        double entropy = 0.0;
        foreach (char ch in message.ToString())
        {
            int column = symbols.IndexOf(ch);
            huffman += model.Value(Huffman, column);
            entropy += (Fmath.Log(total) - Fmath.Log(freqs[column])) / Fmath.Log(2.0);
        }
        t.Set("rANS bits", ans);
        t.Set("Huffman bits", huffman);
        t.Set("entropy", Decimal(entropy));
        t.Note($"{message.Length} symbols: {bits.Length} bits shifted out and {stateBits} for the state, " +
               $"{ans} in all; Huffman needs {huffman}, the entropy is {Decimal(entropy)}");

        TracedText decoded = t.Text("decoded", "");
        x = Decode(x, message.Length, symbols, model, total, slots, state, bits, decoded, t);
        t.Note($"The state is back at {x}, where encoding began, and every bit has been read back");
    }
}
