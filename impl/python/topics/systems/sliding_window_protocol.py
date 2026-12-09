"""Sliding-window protocol, Go-Back-N: the sender may have up to `window` frames sent but not yet
acknowledged. The receiver accepts frames only in order and answers each arrival with a cumulative
acknowledgement, the number of the next frame it expects. When the oldest unacknowledged frame
times out, the sender goes back and sends it and every frame after it again."""

from algoviz import Tracer


def go_back_n(data: str, window: int, delay: int, timeout: int, lost_frames: list[list[int]],
              lost_acks: list[int], t: Tracer) -> tuple[str, int]:
    """Send the characters of data, one frame each, over a link that takes `delay` ticks each way
    and can send one frame a tick. lost_frames lists [frame, attempt] transmissions that are lost;
    lost_acks lists frames whose first arrival's acknowledgement is lost. Return what the receiver
    delivered and the number of transmissions."""
    n = len(data)
    frames = t.text("frames", data)
    delivered = t.text("delivered", "")
    channel = t.queue("to receiver")  # frame numbers on their way
    acks = t.queue("to sender")  # acknowledgement numbers on their way
    channel_arrives: list[int] = []
    acks_arrives: list[int] = []
    sent = [0] * n  # transmissions of each frame
    ack_lost = [False] * len(lost_acks)  # which lost acknowledgements have happened
    send_base = 0  # the oldest frame not yet acknowledged
    next_frame = 0  # the next frame to send
    expected = 0  # the receiver's next frame
    deadline = -1  # when the timer for frame `send_base` fires; -1 when it is not running
    transmissions = 0
    discarding = False
    frames.range("window", send_base, min(send_base + window, n) - 1)
    frames.pointer("next", next_frame)
    now = 0
    while send_base < n:
        now += 1
        t.set("time", now)

        # Acknowledgements arrive at the sender. Each one acknowledges every frame before it.
        while acks_arrives and acks_arrives[0] == now:
            acks_arrives.pop(0)
            ack = acks.pop()
            if ack > send_base:
                for k in range(send_base, ack):
                    frames.mark(k, "done")
                send_base = ack
                frames.range("window", send_base, min(send_base + window, n) - 1)
                deadline = now + timeout if send_base < next_frame else -1  # restart the timer, or stop it
                t.set("timer", deadline if deadline >= 0 else None)

        # Frames arrive at the receiver, which takes only the one it expects.
        while channel_arrives and channel_arrives[0] == now:
            channel_arrives.pop(0)
            frame = channel.pop()
            if frame == expected:
                delivered.append(data[frame])
                expected += 1
                discarding = False
            elif frame < expected:
                t.note(f"Frame {frame} arrives again: the receiver has it already, so it discards the copy "
                       f"and acknowledges {expected} again")
            elif not discarding:
                t.note(f"Frame {frame} arrives but frame {expected} is missing: the receiver discards it "
                       f"and acknowledges {expected} again")
                discarding = True
            lost = -1
            for k in range(len(lost_acks)):
                if lost_acks[k] == frame and not ack_lost[k] and lost < 0:
                    lost = k
            if lost >= 0:
                ack_lost[lost] = True
                t.note(f"The acknowledgement {expected} is lost on the way back")
            else:
                acks.push(expected)
                acks_arrives.append(now + delay)

        # The timer for the oldest unacknowledged frame fires: go back and send it all again.
        if deadline >= 0 and now >= deadline:
            if next_frame - 1 == send_base:
                t.note(f"Timeout: frame {send_base} was never acknowledged. Send it again")
            else:
                t.note(f"Timeout: frame {send_base} was never acknowledged. Go back and send frames {send_base} to "
                       f"{next_frame - 1} again")
            for k in range(send_base, next_frame):
                frames.mark(k, "idle")
            next_frame = send_base
            frames.pointer("next", next_frame)
            deadline = now + timeout
            t.set("timer", deadline)

        # Send the next frame if the window has room: one frame a tick.
        if next_frame < send_base + window and next_frame < n:
            sent[next_frame] += 1
            transmissions += 1
            t.set("transmissions", transmissions)
            if [next_frame, sent[next_frame]] in lost_frames:
                frames.mark(next_frame, "rejected")  # it never arrives
            else:
                frames.mark(next_frame, "frontier")
                channel.push(next_frame)
                channel_arrives.append(now + delay)
            if deadline < 0:
                deadline = now + timeout  # the timer runs for the oldest frame in flight
                t.set("timer", deadline)
            next_frame += 1
            frames.pointer("next", next_frame if next_frame < n else -1)
    t.note(f"All {n} frames delivered in {now} ticks with {transmissions} transmissions")
    return delivered.to_string(), transmissions


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "In flight")
    t.legend("done", "Acknowledged")
    t.legend("rejected", "Lost")
    go_back_n(input["data"], input["window"], input["delay"], input["timeout"], input["lost_frames"],
              input["lost_acks"], t)
