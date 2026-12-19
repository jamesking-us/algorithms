// Sliding-window protocol, Go-Back-N: the sender may have up to `window` frames sent but not yet
// acknowledged. The receiver accepts frames only in order and answers each arrival with a cumulative
// acknowledgement, the number of the next frame it expects. When the oldest unacknowledged frame
// times out, the sender goes back and sends it and every frame after it again.
package slidingwindowprotocol

import (
	"slices"
	"strconv"

	"algoviz"
)

// attempt is a transmission: the attempt-th time a frame is sent, counting from 1.
type attempt struct {
	frame, attempt int
}

// goBackN sends the characters of data, one frame each, over a link that takes delay ticks each
// way and can send one frame a tick. lostFrames lists the transmissions that are lost; lostAcks
// lists frames whose first arrival's acknowledgement is lost. It returns what the receiver
// delivered and how many transmissions it took.
func goBackN(data string, window, delay, timeout int, lostFrames []attempt, lostAcks []int, t *algoviz.Tracer) (string, int) {
	n := len(data)
	frames := t.Text("frames", data)
	delivered := t.Text("delivered", "")
	channel := t.Queue("to receiver") // frame numbers on their way
	acks := t.Queue("to sender")      // acknowledgement numbers on their way
	var channelArrives, acksArrives []int
	sent := make([]int, n)                 // transmissions of each frame
	ackLost := make([]bool, len(lostAcks)) // which lost acknowledgements have happened
	sendBase := 0                          // the oldest frame not yet acknowledged
	nextFrame := 0                         // the next frame to send
	expected := 0                          // the receiver's next frame
	deadline := -1                         // when the timer for frame sendBase fires; -1 when it is not running
	transmissions := 0
	discarding := false
	frames.Range("window", sendBase, min(sendBase+window, n)-1)
	frames.Pointer("next", nextFrame)
	now := 0
	for sendBase < n {
		now++
		t.Set("time", now)

		// Acknowledgements arrive at the sender. Each one acknowledges every frame before it.
		for len(acksArrives) > 0 && acksArrives[0] == now {
			acksArrives = acksArrives[1:]
			ack := acks.Pop()
			if ack > sendBase {
				for k := sendBase; k < ack; k++ {
					frames.Mark(k, "done")
				}
				sendBase = ack
				frames.Range("window", sendBase, min(sendBase+window, n)-1)
				if sendBase < nextFrame { // restart the timer, or stop it
					deadline = now + timeout
					t.Set("timer", deadline)
				} else {
					deadline = -1
					t.Set("timer", nil)
				}
			}
		}

		// Frames arrive at the receiver, which takes only the one it expects.
		for len(channelArrives) > 0 && channelArrives[0] == now {
			channelArrives = channelArrives[1:]
			frame := channel.Pop()
			if frame == expected {
				delivered.Append(data[frame : frame+1])
				expected++
				discarding = false
			} else if frame < expected {
				t.Note("Frame " + strconv.Itoa(frame) + " arrives again: the receiver has it already, so it discards the copy " +
					"and acknowledges " + strconv.Itoa(expected) + " again")
			} else if !discarding {
				t.Note("Frame " + strconv.Itoa(frame) + " arrives but frame " + strconv.Itoa(expected) +
					" is missing: the receiver discards it and acknowledges " + strconv.Itoa(expected) + " again")
				discarding = true
			}
			lost := -1
			for k := range lostAcks {
				if lostAcks[k] == frame && !ackLost[k] {
					lost = k
					break
				}
			}
			if lost >= 0 {
				ackLost[lost] = true
				t.Note("The acknowledgement " + strconv.Itoa(expected) + " is lost on the way back")
			} else {
				acks.Push(expected)
				acksArrives = append(acksArrives, now+delay)
			}
		}

		// The timer for the oldest unacknowledged frame fires: go back and send it all again.
		if deadline >= 0 && now >= deadline {
			if nextFrame-1 == sendBase {
				t.Note("Timeout: frame " + strconv.Itoa(sendBase) + " was never acknowledged. Send it again")
			} else {
				t.Note("Timeout: frame " + strconv.Itoa(sendBase) + " was never acknowledged. Go back and send frames " +
					strconv.Itoa(sendBase) + " to " + strconv.Itoa(nextFrame-1) + " again")
			}
			for k := sendBase; k < nextFrame; k++ {
				frames.Mark(k, "idle")
			}
			nextFrame = sendBase
			frames.Pointer("next", nextFrame)
			deadline = now + timeout
			t.Set("timer", deadline)
		}

		// Send the next frame if the window has room: one frame a tick.
		if nextFrame < sendBase+window && nextFrame < n {
			sent[nextFrame]++
			transmissions++
			t.Set("transmissions", transmissions)
			if slices.Contains(lostFrames, attempt{nextFrame, sent[nextFrame]}) {
				frames.Mark(nextFrame, "rejected") // it never arrives
			} else {
				frames.Mark(nextFrame, "frontier")
				channel.Push(nextFrame)
				channelArrives = append(channelArrives, now+delay)
			}
			if deadline < 0 {
				deadline = now + timeout // the timer runs for the oldest frame in flight
				t.Set("timer", deadline)
			}
			nextFrame++
			if nextFrame < n {
				frames.Pointer("next", nextFrame)
			} else {
				frames.Pointer("next", -1)
			}
		}
	}
	t.Note("All " + strconv.Itoa(n) + " frames delivered in " + strconv.Itoa(now) + " ticks with " +
		strconv.Itoa(transmissions) + " transmissions")
	return delivered.String(), transmissions
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "In flight")
	t.Legend("done", "Acknowledged")
	t.Legend("rejected", "Lost")
	var lostFrames []attempt
	for _, lost := range input.Get("lost_frames").Items() {
		lostFrames = append(lostFrames, attempt{lost.At(0).Int(), lost.At(1).Int()})
	}
	lostAcks := input.Get("lost_acks").Ints()
	goBackN(input.Get("data").Str(), input.Get("window").Int(), input.Get("delay").Int(),
		input.Get("timeout").Int(), lostFrames, lostAcks, t)
}
