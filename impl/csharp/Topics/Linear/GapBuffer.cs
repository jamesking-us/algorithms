// Gap buffer: the text of an editor in one array with a gap of free slots at the cursor. Typing
// fills the gap, deleting widens it, and moving the cursor carries characters across it.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// Characters in slots[0..gapStart-1] come before the cursor, those in slots[gapEnd..] after it.
/// The slots between are the gap, free for typing. Each slot holds one character, stored as its
/// character code and shown as the character.
/// </summary>
public sealed class GapBuffer
{
    private readonly Tracer _t;
    private readonly TracedBuckets _slots;

    /// <summary>The cursor: the first free slot.</summary>
    public int GapStart { get; private set; }

    /// <summary>One past the last free slot.</summary>
    public int GapEnd { get; private set; }

    public GapBuffer(Tracer t, int capacity, string text)
    {
        _t = t;
        _slots = t.Buckets("buffer", capacity);
        GapStart = text.Length;
        GapEnd = capacity;
        for (int i = 0; i < text.Length; i++)
        {
            _slots.Put(i, text[i], label: text[i].ToString());
        }
        for (int i = GapStart; i < GapEnd; i++)
        {
            _slots.Mark(i, "frontier");
        }
        Show();
    }

    /// <summary>Type one character at the cursor: it fills the first slot of the gap.</summary>
    public void Insert(char ch)
    {
        if (GapStart == GapEnd)
        {
            Grow();
        }
        _slots.Put(GapStart, ch, label: ch.ToString());
        _slots.Mark(GapStart, "idle");
        GapStart++;
    }

    /// <summary>Delete the character before the cursor: its slot joins the gap. Nothing is moved.</summary>
    public void Backspace()
    {
        if (GapStart == 0)
        {
            return;
        }
        GapStart--;
        _slots.Remove(GapStart, 0);
        _slots.Mark(GapStart, "frontier");
    }

    /// <summary>Put the cursor before character <paramref name="position"/>, carrying each character it passes across the gap.</summary>
    public void MoveTo(int position)
    {
        while (GapStart > position)
        {
            // Left: the character before the gap moves to the far end of the gap.
            GapStart--;
            GapEnd--;
            int code = _slots.PeekKey(GapStart, 0);
            _slots.Remove(GapStart, 0);
            _slots.Put(GapEnd, code, label: ((char)code).ToString());
            _slots.Mark(GapEnd, "idle");
            _slots.Mark(GapStart, "frontier");
        }
        while (GapStart < position)
        {
            // Right: the character after the gap moves to its near end.
            int code = _slots.PeekKey(GapEnd, 0);
            _slots.Remove(GapEnd, 0);
            _slots.Put(GapStart, code, label: ((char)code).ToString());
            _slots.Mark(GapStart, "idle");
            _slots.Mark(GapEnd, "frontier");
            GapStart++;
            GapEnd++;
        }
    }

    /// <summary>The gap is used up: move to an array twice the size, with the new gap at the cursor.</summary>
    private void Grow()
    {
        int capacity = _slots.Count;
        var before = new List<int>();
        var after = new List<int>();
        for (int i = 0; i < GapStart; i++)
        {
            before.Add(_slots.PeekKey(i, 0));
        }
        for (int i = GapEnd; i < capacity; i++)
        {
            after.Add(_slots.PeekKey(i, 0));
        }
        _t.Note($"The gap is used up: copy the text into {2 * capacity} slots");
        capacity *= 2;
        _slots.Resize(capacity);
        for (int i = 0; i < before.Count; i++)
        {
            _slots.Put(i, before[i], label: ((char)before[i]).ToString());
        }
        GapEnd = capacity - after.Count;
        for (int i = 0; i < after.Count; i++)
        {
            _slots.Put(GapEnd + i, after[i], label: ((char)after[i]).ToString());
        }
        for (int i = GapStart; i < GapEnd; i++)
        {
            _slots.Mark(i, "frontier");
        }
    }

    /// <summary>The number of characters in the text.</summary>
    public int Length => _slots.Count - (GapEnd - GapStart);

    /// <summary>The text, untraced.</summary>
    public override string ToString()
    {
        var text = new StringBuilder();
        for (int i = 0; i < GapStart; i++)
        {
            text.Append((char)_slots.PeekKey(i, 0));
        }
        for (int i = GapEnd; i < _slots.Count; i++)
        {
            text.Append((char)_slots.PeekKey(i, 0));
        }
        return text.ToString();
    }

    /// <summary>Show the text with a bar at the cursor, and where the gap is.</summary>
    public void Show()
    {
        string text = ToString();
        _t.Set("text", text[..GapStart] + "|" + text[GapStart..]);
        _t.Set("gap", GapStart < GapEnd ? $"{GapStart}..{GapEnd - 1}" : "none");
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Gap");
        var buffer = new GapBuffer(t, input.GetProperty("capacity").GetInt32(), input.GetProperty("text").GetString()!);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            switch (operation[0].GetString())
            {
                case "insert":
                    foreach (char ch in operation[1].GetString()!)
                    {
                        buffer.Insert(ch);
                    }
                    break;
                case "backspace":
                    for (int k = 0; k < operation[1].GetInt32(); k++)
                    {
                        buffer.Backspace();
                    }
                    break;
                case "move":
                    buffer.MoveTo(Math.Min(operation[1].GetInt32(), buffer.Length));
                    break;
            }
            buffer.Show();
        }
    }
}
