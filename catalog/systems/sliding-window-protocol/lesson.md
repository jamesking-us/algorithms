## The idea

A link that loses frames needs acknowledgements and retransmission. The simplest scheme,
**stop-and-wait**, sends one frame and waits for its acknowledgement before sending the next. On a
link with a long delay the sender then spends almost all its time waiting. A **sliding window**
lets the sender have up to W frames sent but not yet acknowledged, so the link stays busy while the
acknowledgements are on their way back.

This topic shows **Go-Back-N**, the simplest sliding-window protocol:

- The sender sends frames from its **window**, one per tick, and starts a timer for the oldest
  unacknowledged frame.
- The receiver accepts frames **only in order**. When a frame arrives, the receiver answers with a
  **cumulative acknowledgement**: the number of the next frame it expects. A frame that arrives out
  of order is thrown away, and the receiver repeats its last acknowledgement.
- An acknowledgement k tells the sender that every frame before k arrived. The window slides
  forward to start at k, and the timer restarts for the new oldest frame.
- If the timer fires, the sender **goes back**: it sends the oldest unacknowledged frame and every
  frame after it again.

The **frames** box holds the data, one character per frame. The `window` range shows the frames the
sender may have outstanding and `next` points at the next one to send. Frames are coloured **In
flight**, **Lost** or **Acknowledged**. The two queues are the link: **to receiver** carries frame
numbers, **to sender** carries acknowledgement numbers, and each takes 2 ticks. **delivered** is what
the receiver has passed up, in order. `timer` is the tick at which the timer fires.

## Why it works

The receiver only ever delivers the next frame in order, so the output can be neither duplicated
nor reordered. The sender never discards a frame until a cumulative acknowledgement covers it, so
every frame is sent until it arrives. The timer guarantees progress after any loss.

- **No loss**: a round trip is 4 ticks (2 there, 2 back), and a window of 4 frames is exactly
  enough to send a frame every tick. The 10 frames of `PIPELINING` are delivered in 14 ticks with 10
  transmissions.
- **Frame 3 is lost**: frames 4, 5 and 6 arrive after a gap. The receiver discards each and
  acknowledges 3 again; the sender's window is stuck at 3 to 6 and it can only wait. At tick 13 the
  timer for frame 3 fires and the sender goes back and resends frames 3 to 6, even though 4 to 6
  had arrived. 14 transmissions in 23 ticks.
- **An acknowledgement is lost**: the acknowledgement for frame 2 never reaches the sender, but the
  next one, 4, acknowledges everything before it. Nothing is resent; the window only stalls for one
  tick. Cumulative acknowledgements make lost acknowledgements cheap.
- **A window of one is stop-and-wait**: each frame waits a full round trip, and the same 10 frames
  take 47 ticks. When frame 4 is lost, the sender waits out the whole timeout before sending it
  again.

## Cost

Throughput is min(W, round trip in frames) frames per round trip. To keep the link full, W must be
at least the **bandwidth-delay product**: the number of frames that fit on the link in one round
trip. Each loss costs up to W retransmissions, because everything after the lost frame is sent
again, and a timeout's worth of waiting. The receiver needs no buffer at all, and frame numbers need
only count modulo W + 1.

## Pitfalls

- **Timeout shorter than a round trip.** The sender resends frames whose acknowledgements are still
  on their way, wasting the link. Real protocols measure the round-trip time and set the timeout a
  margin above it.
- **Sequence numbers modulo too small a number.** With k-bit sequence numbers Go-Back-N allows at
  most 2^k − 1 outstanding frames; with 2^k, an old frame can be mistaken for a new one.
- **Large windows on lossy links.** Each loss costs a whole window of resends. **Selective repeat**
  buffers out-of-order frames at the receiver and resends only the missing ones.
- **Acknowledging the frame received rather than the next expected.** Cumulative acknowledgements
  must name the next expected frame, or a duplicate can acknowledge a frame that never arrived.

## In practice

HDLC and its descendants (LAPB, used in X.25, and LAPD) offered Go-Back-N, and early modem
protocols used sliding windows. TCP's sliding window is a byte-based version with cumulative
acknowledgements, where the window is the smaller of what the receiver can buffer and what the
congestion control allows; with selective acknowledgements (SACK) it resends only what is missing,
like selective repeat. Wi-Fi and LTE link layers use selective repeat with block acknowledgements.
