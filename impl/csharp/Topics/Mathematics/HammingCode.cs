// Hamming code: four data bits protected by three parity bits, so that any single flipped bit can be
// found and put right. The parity bits sit at positions 1, 2 and 4; parity bit p covers every position
// whose number has p in its binary form. The checks that fail on arrival add up to the position of the
// flipped bit. An eighth bit, the parity of all the others, tells one flipped bit from two.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

/// <summary>One codeword on its way from sender to receiver. Positions count from 1; column c is position c + 1.</summary>
public sealed class HammingCode
{
    private static readonly int[] Parity = [1, 2, 4]; // positions of the parity bits: the powers of two
    private static readonly int[] Data = [3, 5, 6, 7]; // positions of the data bits: all the others
    private const int Overall = 8; // position of the extra parity bit of the extended code
    private const int Binary = 0, Sent = 1, Received = 2, Decoded = 3; // rows of the codeword table

    private readonly bool _extended;
    private readonly Tracer _t;
    private readonly int _length;
    private readonly TracedGrid _word;
    private readonly TracedGrid _checks;

    public HammingCode(bool extended, Tracer t)
    {
        _extended = extended;
        _t = t;
        _length = extended ? 8 : 7;
        List<string> labels = ["1 p1", "2 p2", "3 d1", "4 p4", "5 d2", "6 d3", "7 d4"];
        List<string> checks = ["check 1", "check 2", "check 4"];
        if (extended)
        {
            labels.Add("8 p8");
            checks.Add("check all");
        }
        _word = t.Table("codeword", ["binary", "sent", "received", "decoded"], labels);
        _checks = t.Table("checks", checks, ["fails"]);
        for (int position = 1; position < 8; position++)
        {
            string digits = "";
            foreach (int p in new[] { 4, 2, 1 })
            {
                digits += (position & p) != 0 ? "1" : "0";
            }
            _word.SetText(Binary, position - 1, digits);
        }
    }

    /// <summary>1 if an odd number of the given positions hold a 1.</summary>
    private int ParityOf(int row, IEnumerable<int> positions)
    {
        int odd = 0;
        foreach (int position in positions)
        {
            odd ^= _word.Get(row, position - 1);
        }
        return odd;
    }

    /// <summary>Place the data bits, then set each parity bit so that the positions it covers hold an even
    /// number of 1s.</summary>
    public int[] Encode(IReadOnlyList<int> data)
    {
        for (int k = 0; k < Data.Length; k++)
        {
            _word.Set(Sent, Data[k] - 1, data[k]);
        }
        foreach (int p in Parity)
        {
            List<int> covered = Enumerable.Range(1, 7).Where(position => (position & p) != 0 && position != p).ToList();
            int bit = ParityOf(Sent, covered);
            _word.Set(Sent, p - 1, bit);
        }
        if (_extended)
        {
            int bit = ParityOf(Sent, Enumerable.Range(1, 7));
            _word.Set(Sent, Overall - 1, bit);
        }
        return Enumerable.Range(0, _length).Select(c => _word.Value(Sent, c)).ToArray();
    }

    /// <summary>Copy the codeword to the receiver, flipping the bits at the given positions on the way.</summary>
    public void Transmit(IEnumerable<int> flips)
    {
        for (int c = 0; c < _length; c++)
        {
            _word.Set(Received, c, _word.Value(Sent, c));
        }
        foreach (int position in flips)
        {
            _word.Set(Received, position - 1, 1 - _word.Value(Received, position - 1));
            _word.Mark(Received, position - 1, "target");
        }
    }

    /// <summary>Run the three checks on the received word. The numbers of the checks that fail, added up.</summary>
    private int Syndrome()
    {
        int total = 0;
        for (int i = 0; i < Parity.Length; i++)
        {
            int p = Parity[i];
            List<int> covered = Enumerable.Range(1, 7).Where(position => (position & p) != 0).ToList();
            int fails = ParityOf(Received, covered);
            _checks.Set(i, 0, fails);
            if (fails != 0)
            {
                _checks.Mark(i, 0, "target");
                total += p;
            }
        }
        _t.Set("syndrome", total);
        return total;
    }

    /// <summary>The data bits the receiver settles on, or null if it can tell that it cannot correct the word.</summary>
    public int[]? Decode()
    {
        int syndrome = Syndrome();
        int wrong = syndrome; // the position the decoder will flip back; 0 for none
        if (_extended)
        {
            int odd = ParityOf(Received, Enumerable.Range(1, 8));
            _checks.Set(3, 0, odd);
            if (odd != 0)
            {
                _checks.Mark(3, 0, "target");
                if (syndrome == 0)
                {
                    wrong = Overall; // the three checks pass: the extra parity bit itself was hit
                }
            }
            else if (syndrome != 0)
            {
                _t.Note($"The checks point at position {syndrome}, but the parity of all eight bits is even: "
                    + "two bits were flipped. Detected, not corrected");
                return null;
            }
        }
        if (wrong == 0)
        {
            _t.Note("Every check passes: the word is accepted as it is");
        }
        else if (wrong == Overall)
        {
            _t.Note("Only the parity of all eight bits is odd: bit 8 itself was flipped");
        }
        else
        {
            List<string> failed = Parity.Where(p => (syndrome & p) != 0).Select(p => p.ToString()).ToList();
            if (failed.Count == 1)
            {
                _t.Note($"Only check {syndrome} fails: flip bit {syndrome} back");
            }
            else
            {
                _t.Note($"The failing checks add up to {string.Join(" + ", failed)} = {syndrome}: flip bit {syndrome} back");
            }
        }
        for (int c = 0; c < _length; c++)
        {
            int bit = _word.Value(Received, c);
            _word.Set(Decoded, c, c == wrong - 1 ? 1 - bit : bit);
        }
        if (wrong != 0)
        {
            _word.Mark(Decoded, wrong - 1, "done");
        }
        return Data.Select(position => _word.Value(Decoded, position - 1)).ToArray();
    }

    private static string Bits(IEnumerable<int> values) => string.Concat(values);

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Flipped, or a failing check");
        t.Legend("done", "Corrected");
        int[] data = input.GetProperty("data").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        int[] flips = input.GetProperty("flips").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var code = new HammingCode(input.GetProperty("extended").GetBoolean(), t);
        t.Set("data", Bits(data));
        t.Note("Data bits go to positions 3, 5, 6 and 7. Each parity bit makes the positions it covers hold an even number of 1s");
        code.Encode(data);
        if (flips.Length > 0)
        {
            t.Note("In transit, noise flips " + string.Join(" and ", flips.Select(p => $"bit {p}")));
        }
        else
        {
            t.Note("The word arrives as it was sent");
        }
        code.Transmit(flips);
        int[]? decoded = code.Decode();
        if (decoded is not null)
        {
            t.Set("decoded data", Bits(decoded));
            if (!decoded.SequenceEqual(data))
            {
                t.Note($"Decoded {Bits(decoded)}, but {Bits(data)} was sent: with two flips the checks point at a third bit, "
                    + "and the decoder cannot know");
            }
        }
    }
}
