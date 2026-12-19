// Sliding-window protocol, Go-Back-N: the sender may have up to `window` frames sent but not yet
// acknowledged. The receiver accepts frames only in order and answers each arrival with a cumulative
// acknowledgement, the number of the next frame it expects. When the oldest unacknowledged frame
// times out, the sender goes back and sends it and every frame after it again.
import type { Tracer } from '#algoviz';

/** Send the characters of data, one frame each, over a link that takes `delay` ticks each way
 * and can send one frame a tick. lostFrames lists [frame, attempt] transmissions that are lost;
 * lostAcks lists frames whose first arrival's acknowledgement is lost. Return what the receiver
 * delivered and the number of transmissions. */
function goBackN(
  data: string,
  window: number,
  delay: number,
  timeout: number,
  lostFrames: number[][],
  lostAcks: number[],
  t: Tracer,
): [string, number] {
  const n = data.length;
  const frames = t.text('frames', data);
  const delivered = t.text('delivered', '');
  const channel = t.queue('to receiver'); // frame numbers on their way
  const acks = t.queue('to sender'); // acknowledgement numbers on their way
  const channelArrives: number[] = [];
  const acksArrives: number[] = [];
  const sent: number[] = new Array<number>(n).fill(0); // transmissions of each frame
  const ackLost: boolean[] = new Array<boolean>(lostAcks.length).fill(false); // which lost acknowledgements have happened
  let sendBase = 0; // the oldest frame not yet acknowledged
  let nextFrame = 0; // the next frame to send
  let expected = 0; // the receiver's next frame
  let deadline = -1; // when the timer for frame `sendBase` fires; -1 when it is not running
  let transmissions = 0;
  let discarding = false;
  frames.range('window', sendBase, Math.min(sendBase + window, n) - 1);
  frames.pointer('next', nextFrame);
  let now = 0;
  while (sendBase < n) {
    now += 1;
    t.set('time', now);

    // Acknowledgements arrive at the sender. Each one acknowledges every frame before it.
    while (acksArrives.length > 0 && acksArrives[0] === now) {
      acksArrives.shift();
      const ack = acks.pop();
      if (ack > sendBase) {
        for (let k = sendBase; k < ack; k++) {
          frames.mark(k, 'done');
        }
        sendBase = ack;
        frames.range('window', sendBase, Math.min(sendBase + window, n) - 1);
        deadline = sendBase < nextFrame ? now + timeout : -1; // restart the timer, or stop it
        t.set('timer', deadline >= 0 ? deadline : null);
      }
    }

    // Frames arrive at the receiver, which takes only the one it expects.
    while (channelArrives.length > 0 && channelArrives[0] === now) {
      channelArrives.shift();
      const frame = channel.pop();
      if (frame === expected) {
        delivered.append(data[frame]);
        expected += 1;
        discarding = false;
      } else if (frame < expected) {
        t.note(
          `Frame ${frame} arrives again: the receiver has it already, so it discards the copy ` +
            `and acknowledges ${expected} again`,
        );
      } else if (!discarding) {
        t.note(
          `Frame ${frame} arrives but frame ${expected} is missing: the receiver discards it ` +
            `and acknowledges ${expected} again`,
        );
        discarding = true;
      }
      let lost = -1;
      for (let k = 0; k < lostAcks.length; k++) {
        if (lostAcks[k] === frame && !ackLost[k] && lost < 0) {
          lost = k;
        }
      }
      if (lost >= 0) {
        ackLost[lost] = true;
        t.note(`The acknowledgement ${expected} is lost on the way back`);
      } else {
        acks.push(expected);
        acksArrives.push(now + delay);
      }
    }

    // The timer for the oldest unacknowledged frame fires: go back and send it all again.
    if (deadline >= 0 && now >= deadline) {
      if (nextFrame - 1 === sendBase) {
        t.note(`Timeout: frame ${sendBase} was never acknowledged. Send it again`);
      } else {
        t.note(
          `Timeout: frame ${sendBase} was never acknowledged. Go back and send frames ${sendBase} to ` +
            `${nextFrame - 1} again`,
        );
      }
      for (let k = sendBase; k < nextFrame; k++) {
        frames.mark(k, 'idle');
      }
      nextFrame = sendBase;
      frames.pointer('next', nextFrame);
      deadline = now + timeout;
      t.set('timer', deadline);
    }

    // Send the next frame if the window has room: one frame a tick.
    if (nextFrame < sendBase + window && nextFrame < n) {
      sent[nextFrame] += 1;
      transmissions += 1;
      t.set('transmissions', transmissions);
      if (lostFrames.some((f) => f[0] === nextFrame && f[1] === sent[nextFrame])) {
        frames.mark(nextFrame, 'rejected'); // it never arrives
      } else {
        frames.mark(nextFrame, 'frontier');
        channel.push(nextFrame);
        channelArrives.push(now + delay);
      }
      if (deadline < 0) {
        deadline = now + timeout; // the timer runs for the oldest frame in flight
        t.set('timer', deadline);
      }
      nextFrame += 1;
      frames.pointer('next', nextFrame < n ? nextFrame : -1);
    }
  }
  t.note(`All ${n} frames delivered in ${now} ticks with ${transmissions} transmissions`);
  return [delivered.toString(), transmissions];
}

interface Input {
  data: string;
  window: number;
  delay: number;
  timeout: number;
  lost_frames: number[][];
  lost_acks: number[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'In flight');
  t.legend('done', 'Acknowledged');
  t.legend('rejected', 'Lost');
  goBackN(input.data, input.window, input.delay, input.timeout, input.lost_frames, input.lost_acks, t);
}
