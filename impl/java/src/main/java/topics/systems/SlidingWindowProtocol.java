// Sliding-window protocol, Go-Back-N: the sender may have up to `window` frames sent but not yet
// acknowledged. The receiver accepts frames only in order and answers each arrival with a cumulative
// acknowledgement, the number of the next frame it expects. When the oldest unacknowledged frame
// times out, the sender goes back and sends it and every frame after it again.
package topics.systems;

import algoviz.Json;
import algoviz.TracedQueue;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;

public final class SlidingWindowProtocol {
    private SlidingWindowProtocol() {}

    /** A transmission: the attempt-th time a frame is sent, counting from 1. */
    public record Attempt(int frame, int attempt) {}

    /** What the receiver delivered and how many transmissions it took. */
    public record Result(String delivered, int transmissions) {}

    /**
     * Send the characters of data, one frame each, over a link that takes delay ticks each way and can
     * send one frame a tick. lostFrames lists the transmissions that are lost; lostAcks lists frames
     * whose first arrival's acknowledgement is lost.
     */
    public static Result goBackN(String data, int window, int delay, int timeout, List<Attempt> lostFrames,
            List<Integer> lostAcks, Tracer t) {
        int n = data.length();
        TracedText frames = t.text("frames", data);
        TracedText delivered = t.text("delivered", "");
        TracedQueue channel = t.queue("to receiver"); // frame numbers on their way
        TracedQueue acks = t.queue("to sender"); // acknowledgement numbers on their way
        Deque<Integer> channelArrives = new ArrayDeque<>();
        Deque<Integer> acksArrives = new ArrayDeque<>();
        int[] sent = new int[n]; // transmissions of each frame
        boolean[] ackLost = new boolean[lostAcks.size()]; // which lost acknowledgements have happened
        int sendBase = 0; // the oldest frame not yet acknowledged
        int nextFrame = 0; // the next frame to send
        int expected = 0; // the receiver's next frame
        int deadline = -1; // when the timer for frame sendBase fires; -1 when it is not running
        int transmissions = 0;
        boolean discarding = false;
        frames.range("window", sendBase, Math.min(sendBase + window, n) - 1);
        frames.pointer("next", nextFrame);
        int now = 0;
        while (sendBase < n) {
            now++;
            t.set("time", now);

            // Acknowledgements arrive at the sender. Each one acknowledges every frame before it.
            while (!acksArrives.isEmpty() && acksArrives.peekFirst() == now) {
                acksArrives.pollFirst();
                int ack = acks.pop();
                if (ack > sendBase) {
                    for (int k = sendBase; k < ack; k++) {
                        frames.mark(k, "done");
                    }
                    sendBase = ack;
                    frames.range("window", sendBase, Math.min(sendBase + window, n) - 1);
                    deadline = sendBase < nextFrame ? now + timeout : -1; // restart the timer, or stop it
                    t.set("timer", deadline >= 0 ? (Integer) deadline : null);
                }
            }

            // Frames arrive at the receiver, which takes only the one it expects.
            while (!channelArrives.isEmpty() && channelArrives.peekFirst() == now) {
                channelArrives.pollFirst();
                int frame = channel.pop();
                if (frame == expected) {
                    delivered.append(String.valueOf(data.charAt(frame)));
                    expected++;
                    discarding = false;
                } else if (frame < expected) {
                    t.note("Frame " + frame + " arrives again: the receiver has it already, so it discards the copy "
                            + "and acknowledges " + expected + " again");
                } else if (!discarding) {
                    t.note("Frame " + frame + " arrives but frame " + expected + " is missing: the receiver discards it "
                            + "and acknowledges " + expected + " again");
                    discarding = true;
                }
                int lost = -1;
                for (int k = 0; k < lostAcks.size(); k++) {
                    if (lostAcks.get(k) == frame && !ackLost[k]) {
                        lost = k;
                        break;
                    }
                }
                if (lost >= 0) {
                    ackLost[lost] = true;
                    t.note("The acknowledgement " + expected + " is lost on the way back");
                } else {
                    acks.push(expected);
                    acksArrives.addLast(now + delay);
                }
            }

            // The timer for the oldest unacknowledged frame fires: go back and send it all again.
            if (deadline >= 0 && now >= deadline) {
                if (nextFrame - 1 == sendBase) {
                    t.note("Timeout: frame " + sendBase + " was never acknowledged. Send it again");
                } else {
                    t.note("Timeout: frame " + sendBase + " was never acknowledged. Go back and send frames " + sendBase
                            + " to " + (nextFrame - 1) + " again");
                }
                for (int k = sendBase; k < nextFrame; k++) {
                    frames.mark(k, "idle");
                }
                nextFrame = sendBase;
                frames.pointer("next", nextFrame);
                deadline = now + timeout;
                t.set("timer", deadline);
            }

            // Send the next frame if the window has room: one frame a tick.
            if (nextFrame < sendBase + window && nextFrame < n) {
                sent[nextFrame]++;
                transmissions++;
                t.set("transmissions", transmissions);
                if (lostFrames.contains(new Attempt(nextFrame, sent[nextFrame]))) {
                    frames.mark(nextFrame, "rejected"); // it never arrives
                } else {
                    frames.mark(nextFrame, "frontier");
                    channel.push(nextFrame);
                    channelArrives.addLast(now + delay);
                }
                if (deadline < 0) {
                    deadline = now + timeout; // the timer runs for the oldest frame in flight
                    t.set("timer", deadline);
                }
                nextFrame++;
                frames.pointer("next", nextFrame < n ? nextFrame : -1);
            }
        }
        t.note("All " + n + " frames delivered in " + now + " ticks with " + transmissions + " transmissions");
        return new Result(delivered.toString(), transmissions);
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "In flight");
        t.legend("done", "Acknowledged");
        t.legend("rejected", "Lost");
        List<Attempt> lostFrames = new ArrayList<>();
        for (Json lost : input.get("lost_frames").asList()) {
            lostFrames.add(new Attempt(lost.get(0).asInt(), lost.get(1).asInt()));
        }
        List<Integer> lostAcks = new ArrayList<>();
        for (Json ack : input.get("lost_acks").asList()) {
            lostAcks.add(ack.asInt());
        }
        goBackN(input.get("data").asString(), input.get("window").asInt(), input.get("delay").asInt(),
                input.get("timeout").asInt(), lostFrames, lostAcks, t);
    }
}
