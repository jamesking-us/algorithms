// An XOR linked list: a doubly linked list in which each node keeps one link, the address of
// the node before it xor the address of the node after it.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// A list of integers stored in a small memory of numbered cells.
/// The node at address a keeps its value in memory[value][a] and, in memory[link][a],
/// prev xor next: the addresses of its two neighbours combined into one number. Address 0
/// means no node, so the ends of the list keep the address of their only neighbour.
/// </summary>
public sealed class XorLinkedList
{
    private const int ValueRow = 0; // the rows of the memory table
    private const int LinkRow = 1;
    private const int Null = 0; // the address of no node

    private readonly Tracer _t;
    private readonly int _capacity;
    private readonly int _width;
    private readonly TracedGrid _memory;
    private readonly List<int> _free; // the allocator hands out the first free address
    private readonly bool[] _used;
    private int _head = Null;
    private int _tail = Null;

    public int Count { get; private set; }

    public XorLinkedList(Tracer t, int capacity, IEnumerable<int> addresses)
    {
        _t = t;
        _capacity = capacity;
        _width = Math.Max(4, BitLength(capacity));
        var labels = new List<string>();
        for (int a = 1; a <= capacity; a++)
        {
            labels.Add(a.ToString());
        }
        _memory = t.Table("memory", ["value", "link"], labels);
        _free = [.. addresses];
        _used = new bool[capacity + 1];
        t.Legend("active", "Current node");
        t.Legend("visited", "Passed");
    }

    /// <summary>The number of binary digits in x.</summary>
    private static int BitLength(int x)
    {
        int length = 0;
        while (x > 0)
        {
            length++;
            x >>= 1;
        }
        return length;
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

    private int Allocate()
    {
        int address = _free[0];
        _free.RemoveAt(0);
        _used[address] = true;
        return address;
    }

    private void Release(int address)
    {
        _memory.Clear(ValueRow, address - 1);
        _memory.Clear(LinkRow, address - 1);
        _used[address] = false;
        _free.Insert(0, address);
    }

    private void ShowEnds()
    {
        _t.Set("relink", null);
        _t.Set("head", _head);
        _t.Set("tail", _tail);
    }

    /// <summary>Replace neighbour <c>old</c> by <c>fresh</c> in the link at <c>address</c>: link xor old xor fresh.</summary>
    private void Relink(int address, int old, int fresh)
    {
        int link = _memory.Get(LinkRow, address - 1);
        int w = _width;
        int changed = link ^ old ^ fresh;
        _t.Set("relink", $"{Binary(link, w)} xor {Binary(old, w)} xor {Binary(fresh, w)} = {Binary(changed, w)}");
        _memory.Set(LinkRow, address - 1, changed);
    }

    /// <summary>Add a value before the head. Returns false if memory is full.</summary>
    public bool PushFront(int value)
    {
        if (_free.Count == 0)
        {
            _t.Note("No free address: memory is full");
            return false;
        }
        int address = Allocate();
        _memory.Set(ValueRow, address - 1, value);
        _memory.Set(LinkRow, address - 1, Null ^ _head); // no node before it, the old head after it
        if (_head != Null)
        {
            Relink(_head, Null, address); // the old head's prev was 0 and is now the new node
        }
        else
        {
            _tail = address;
        }
        _head = address;
        Count++;
        ShowEnds();
        return true;
    }

    /// <summary>Add a value after the tail. Returns false if memory is full.</summary>
    public bool PushBack(int value)
    {
        if (_free.Count == 0)
        {
            _t.Note("No free address: memory is full");
            return false;
        }
        int address = Allocate();
        _memory.Set(ValueRow, address - 1, value);
        _memory.Set(LinkRow, address - 1, _tail ^ Null); // the old tail before it, no node after it
        if (_tail != Null)
        {
            Relink(_tail, Null, address); // the old tail's next was 0 and is now the new node
        }
        else
        {
            _head = address;
        }
        _tail = address;
        Count++;
        ShowEnds();
        return true;
    }

    /// <summary>Remove the head and return its value, or null if the list is empty.</summary>
    public int? PopFront()
    {
        if (_head == Null)
        {
            _t.Note("The list is empty");
            return null;
        }
        int address = _head;
        int value = _memory.Get(ValueRow, address - 1);
        int after = _memory.Get(LinkRow, address - 1) ^ Null; // the head has no node before it
        if (after != Null)
        {
            Relink(after, address, Null);
        }
        else
        {
            _tail = Null;
        }
        _head = after;
        Release(address);
        Count--;
        ShowEnds();
        return value;
    }

    /// <summary>Remove the tail and return its value, or null if the list is empty.</summary>
    public int? PopBack()
    {
        if (_tail == Null)
        {
            _t.Note("The list is empty");
            return null;
        }
        int address = _tail;
        int value = _memory.Get(ValueRow, address - 1);
        int before = _memory.Get(LinkRow, address - 1) ^ Null; // the tail has no node after it
        if (before != Null)
        {
            Relink(before, address, Null);
        }
        else
        {
            _head = Null;
        }
        _tail = before;
        Release(address);
        Count--;
        ShowEnds();
        return value;
    }

    /// <summary>
    /// The values met going from <c>cur</c> away from its neighbour <c>prev</c>, to the end of the list.
    /// At each node the address ahead is prev xor link: knowing where we came from cancels
    /// it out of the link and leaves where we go next.
    /// </summary>
    public List<int> Walk(int prev, int cur)
    {
        var values = new List<int>();
        var passed = new List<int>();
        int steps = 0;
        while (cur != Null && steps < Count)
        {
            if (cur > _capacity || !_used[cur])
            {
                _t.Note($"Address {cur} holds no node: the two addresses were not neighbours");
                break;
            }
            _t.Set("prev", prev);
            _t.Set("cur", cur);
            _memory.Mark(ValueRow, cur - 1, "active");
            values.Add(_memory.Get(ValueRow, cur - 1));
            _t.Set("values", string.Join(" ", values));
            int link = _memory.Get(LinkRow, cur - 1);
            int ahead = prev ^ link;
            int w = _width;
            _t.Set("next", $"prev xor link = {Binary(prev, w)} xor {Binary(link, w)} = {Binary(ahead, w)} = {ahead}");
            _memory.Mark(ValueRow, cur - 1, "visited");
            passed.Add(cur);
            prev = cur;
            cur = ahead;
            steps++;
        }
        foreach (int address in passed)
        {
            _memory.Mark(ValueRow, address - 1, "idle");
        }
        foreach (string name in new[] { "prev", "cur", "next" })
        {
            _t.Set(name, null);
        }
        return values;
    }

    /// <summary>Head to tail: start at the head, with 0 as the node before it.</summary>
    public List<int> Forward()
    {
        _t.Note("Forward: start at the head, whose previous address is 0");
        return Walk(Null, _head);
    }

    /// <summary>Tail to head: the same walk, started from the other end.</summary>
    public List<int> Backward()
    {
        _t.Note("Backward: the same steps, starting at the tail with 0 as the node after it");
        return Walk(Null, _tail);
    }

    /// <summary>Try to walk from one address alone. Its link mixes two unknown addresses.</summary>
    public void Start(int address)
    {
        if (address > _capacity || !_used[address])
        {
            _t.Note($"Address {address} holds no node");
            return;
        }
        _memory.Mark(ValueRow, address - 1, "active");
        int link = _memory.Get(LinkRow, address - 1);
        int w = _width;
        var pairs = new List<string>();
        for (int a = 0; a < 1 << w; a++)
        {
            int b = a ^ link;
            if (a <= b && pairs.Count < 4)
            {
                pairs.Add($"{Binary(a, w)} xor {Binary(b, w)}");
            }
        }
        _t.Set("link", $"{Binary(link, w)} = " + string.Join(" = ", pairs));
        _t.Note($"Only address {address}: its link {link} is prev xor next, one number for two unknowns, " +
                "so neither neighbour can be found");
        _memory.Mark(ValueRow, address - 1, "idle");
        _t.Set("link", null);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var addresses = input.GetProperty("addresses").EnumerateArray().Select(a => a.GetInt32());
        var items = new XorLinkedList(t, input.GetProperty("capacity").GetInt32(), addresses);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            switch (operation[0].GetString())
            {
                case "push_front":
                    items.PushFront(operation[1].GetInt32());
                    break;
                case "push_back":
                    items.PushBack(operation[1].GetInt32());
                    break;
                case "pop_front":
                    items.PopFront();
                    break;
                case "pop_back":
                    items.PopBack();
                    break;
                case "forward":
                    items.Forward();
                    break;
                case "backward":
                    items.Backward();
                    break;
                case "start":
                    items.Start(operation[1].GetInt32());
                    break;
                case "walk":
                    items.Walk(operation[1].GetInt32(), operation[2].GetInt32());
                    break;
            }
        }
    }
}
