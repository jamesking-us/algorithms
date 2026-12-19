// A PID controller holding a room at a target temperature. Each tick it reads the thermometer, takes
// the error (target minus reading) and sets the heater to the sum of three terms: proportional to the
// error now, to the error summed over the past (integral), and to how fast the error is changing
// (derivative). The room is a small simulation with lag: the heater warms up gradually, the room follows
// the heater and leaks heat outside, and the thermometer reports the room as it was a few ticks ago.
package pidcontroller

import (
	"math"
	"strconv"

	"algoviz"
)

const (
	delay      = 3   // ticks between the room reaching a temperature and the thermometer reporting it
	heaterRate = 0.5 // how far the heater moves toward its setting each tick
	roomRate   = 0.2 // how far the room moves toward the heater's temperature plus the outside's
)

// tenths writes a number to one decimal place.
func tenths(value float64) string {
	scaled := int(math.Abs(value)*10.0 + 0.5)
	sign := ""
	if value < 0.0 && scaled > 0 {
		sign = "-"
	}
	return sign + strconv.Itoa(scaled/10) + "." + strconv.Itoa(scaled%10)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	kp := input.Get("kp").Float()
	ki := input.Get("ki").Float()
	kd := input.Get("kd").Float()
	target := input.Get("target").Float()
	ticks := input.Get("ticks").Int()
	limited := input.Has("cap") // the heater can give at most `cap`
	limit := 0.0
	if limited {
		limit = input.Get("cap").Float()
	}
	window := input.Has("cold") // [from tick, to tick, outside temperature]: a window left open
	from, to, cold := 0, 0, 0.0
	if window {
		from = input.Get("cold").At(0).Int()
		to = input.Get("cold").At(1).Int()
		cold = input.Get("cold").At(2).Float()
	}
	terms := []string{"output", "P"}
	if ki != 0 {
		terms = append(terms, "I")
	}
	if kd != 0 {
		terms = append(terms, "D")
	}
	roomChart := t.Plot("room", []string{"thermometer", "outside"}, "tick", "degrees", algoviz.Steps("outside"))
	roomChart.Reference("target", target)
	chart := t.Plot("controller", terms, "tick", "heater setting")
	if limited {
		chart.Reference("heater limit", limit)
	}
	readings := make([]float64, delay) // what the thermometer will report over the next ticks
	room := 0.0
	heater := 0.0
	outside := 0.0
	integral := 0.0
	previous := 0.0
	highest := 0.0
	atLimit := 0 // ticks in a row with the heater at its limit
	explained := false
	roomChart.Add("outside", 0, outside)
	for tick := 0; tick < ticks; tick++ {
		now := 0.0
		if window && from <= tick && tick < to {
			now = cold
		}
		if now != outside {
			roomChart.Add("outside", float64(tick), outside)
			outside = now
			roomChart.Add("outside", float64(tick), outside)
			if outside < 0.0 {
				t.Note("A window is opened: outside drops to " + tenths(outside))
			} else {
				t.Note("The window is closed again")
			}
		}
		measured := readings[0]
		errorNow := target - measured
		p := kp * errorNow
		integral = integral + ki*errorNow
		d := 0.0
		if tick != 0 {
			d = kd * (errorNow - previous)
		}
		previous = errorNow
		output := p + integral + d
		if limited && output >= limit {
			output = limit
			atLimit++
			if atLimit == 5 && ki != 0 && !explained {
				explained = true
				t.Note("The heater has been at its limit of " + tenths(limit) + " for 5 ticks, but the integral " +
					"term goes on adding up the error: it is winding up")
			}
		} else {
			atLimit = 0
		}
		if output < 0.0 {
			output = 0.0
		}
		heater = heater + heaterRate*(output-heater)
		room = room + roomRate*(heater-(room-outside))
		copy(readings, readings[1:])
		readings[delay-1] = room
		roomChart.Add("thermometer", float64(tick), measured)
		chart.Add("output", float64(tick), output)
		chart.Add("P", float64(tick), p)
		if ki != 0 {
			chart.Add("I", float64(tick), integral)
		}
		if kd != 0 {
			chart.Add("D", float64(tick), d)
		}
		if measured > highest {
			highest = measured
		}
	}
	roomChart.Add("outside", float64(ticks-1), outside)
	t.Note("Last reading " + tenths(target-previous) + ", an error of " + tenths(previous) +
		"; the highest reading was " + tenths(highest) + ", against a target of " + tenths(target))
}
