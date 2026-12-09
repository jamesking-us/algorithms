// Sliding-window protocol, Go-Back-N: the sender may have up to `window` frames sent but not yet
// acknowledged. The receiver accepts frames only in order and answers each arrival with a cumulative
// acknowledgement, the number of the next frame it expects. When the oldest unacknowledged frame
// times out, the sender goes back and sends it and every frame after it again.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class SlidingWindowProtocol
{
    /// <summary>Send the characters of data, one frame each, over a link that takes delay ticks each way
    /// and can send one frame a tick. lostFrames lists (frame, attempt) transmissions that are lost;
    /// lostAcks lists frames whose first arrival's acknowledgement is lost. Return what the receiver
    /// delivered and the number of transmissions.</summary>
    public static (string Delivered, int Transmissions) GoBackN(string data, int window, int delay, int timeout,
        IReadOnlyList<(int Frame, int Attempt)> lostFrames, IReadOnlyList<int> lostAcks, Tracer t)
    {
        int n = data.Length;
        TracedText frames = t.Text("frames", data);
        TracedText delivered = t.Text("delivered", "");
        TracedQueue channel = t.Queue("to receiver"); // frame numbers on their way
        TracedQueue acks = t.Queue("to sender"); // acknowledgement numbers on their way
        var channelArrives = new Queue<int>();
        var acksArrives = new Queue<int>();
        int[] sent = new int[n]; // transmissions of each frame
        bool[] ackLost = new bool[lostAcks.Count]; // which lost acknowledgements have happened
        int sendBase = 0; // the oldest frame not yet acknowledged
        int nextFrame = 0; // the next frame to send
        int expected = 0; // the receiver's next frame
        int deadline = -1; // when the timer for frame `sendBase` fires; -1 when it is not running
        int transmissions = 0;
        bool discarding = false;
        frames.Range("window", sendBase, Math.Min(sendBase + window, n) - 1);
        frames.Pointer("next", nextFrame);
        int now = 0;
        while (sendBase < n)
        {
            now++;
            t.Set("time", now);

            // Acknowledgements arrive at the sender. Each one acknowledges every frame before it.
            while (acksArrives.Count > 0 && acksArrives.Peek() == now)
            {
                acksArrives.Dequeue();
                int ack = acks.Pop();
                if (ack > sendBase)
                {
                    for (int k = sendBase; k < ack; k++)
                    {
                        frames.Mark(k, "done");
                    }
                    sendBase = ack;
                    frames.Range("window", sendBase, Math.Min(sendBase + window, n) - 1);
                    deadline = sendBase < nextFrame ? now + timeout : -1; // restart the timer, or stop it
                    t.Set("timer", deadline >= 0 ? deadline : null);
                }
            }

            // Frames arrive at the receiver, which takes only the one it expects.
            while (channelArrives.Count > 0 && channelArrives.Peek() == now)
            {
                channelArrives.Dequeue();
                int frame = channel.Pop();
                if (frame == expected)
                {
                    delivered.Append(data[frame].ToString());
                    expected++;
                    discarding = false;
                }
                else if (frame < expected)
                {
                    t.Note($"Frame {frame} arrives again: the receiver has it already, so it discards the copy " +
                           $"and acknowledges {expected} again");
                }
                else if (!discarding)
                {
                    t.Note($"Frame {frame} arrives but frame {expected} is missing: the receiver discards it " +
                           $"and acknowledges {expected} again");
                    discarding = true;
                }
                int lost = -1;
                for (int k = 0; k < lostAcks.Count; k++)
                {
                    if (lostAcks[k] == frame && !ackLost[k])
                    {
                        lost = k;
                        break;
                    }
                }
                if (lost >= 0)
                {
                    ackLost[lost] = true;
                    t.Note($"The acknowledgement {expected} is lost on the way back");
                }
                else
                {
                    acks.Push(expected);
                    acksArrives.Enqueue(now + delay);
                }
            }

            // The timer for the oldest unacknowledged frame fires: go back and send it all again.
            if (deadline >= 0 && now >= deadline)
            {
                if (nextFrame - 1 == sendBase)
                {
                    t.Note($"Timeout: frame {sendBase} was never acknowledged. Send it again");
                }
                else
                {
                    t.Note($"Timeout: frame {sendBase} was never acknowledged. Go back and send frames {sendBase} to " +
                           $"{nextFrame - 1} again");
                }
                for (int k = sendBase; k < nextFrame; k++)
                {
                    frames.Mark(k, "idle");
                }
                nextFrame = sendBase;
                frames.Pointer("next", nextFrame);
                deadline = now + timeout;
                t.Set("timer", deadline);
            }

            // Send the next frame if the window has room: one frame a tick.
            if (nextFrame < sendBase + window && nextFrame < n)
            {
                sent[nextFrame]++;
                transmissions++;
                t.Set("transmissions", transmissions);
                if (lostFrames.Contains((nextFrame, sent[nextFrame])))
                {
                    frames.Mark(nextFrame, "rejected"); // it never arrives
                }
                else
                {
                    frames.Mark(nextFrame, "frontier");
                    channel.Push(nextFrame);
                    channelArrives.Enqueue(now + delay);
                }
                if (deadline < 0)
                {
                    deadline = now + timeout; // the timer runs for the oldest frame in flight
                    t.Set("timer", deadline);
                }
                nextFrame++;
                frames.Pointer("next", nextFrame < n ? nextFrame : -1);
            }
        }
        t.Note($"All {n} frames delivered in {now} ticks with {transmissions} transmissions");
        return (delivered.ToString(), transmissions);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "In flight");
        t.Legend("done", "Acknowledged");
        t.Legend("rejected", "Lost");
        var lostFrames = input.GetProperty("lost_frames").EnumerateArray()
            .Select(lost => (lost[0].GetInt32(), lost[1].GetInt32())).ToList();
        var lostAcks = input.GetProperty("lost_acks").EnumerateArray().Select(a => a.GetInt32()).ToList();
        GoBackN(input.GetProperty("data").GetString()!, input.GetProperty("window").GetInt32(),
            input.GetProperty("delay").GetInt32(), input.GetProperty("timeout").GetInt32(), lostFrames, lostAcks, t);
    }
}
