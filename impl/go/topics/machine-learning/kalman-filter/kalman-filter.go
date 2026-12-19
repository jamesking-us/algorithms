// Kalman filter: track position and velocity from noisy position readings by alternating a prediction and a correction.
//
// The state is the position p and velocity v, with a 2-by-2 covariance P saying how uncertain they are.
// Predict: the object moves on at its velocity for one time step, p = p + v, and the uncertainty grows: P becomes
// F P F^T + Q, where Q is how much the motion itself can wander. Update: a reading z of the position arrives
// with variance r. The gain K = P_pp / (P_pp + r) says how far to trust it over the prediction; the estimate
// moves K of the way towards z, the velocity is corrected through the covariance, and the uncertainty shrinks.
package kalmanfilter

import (
	"strconv"
	"strings"

	"algoviz"
)

const rows = `["reading z", "predicted p", "predicted var", "gain K", "estimate p", "estimate v", "variance"]`

// filter holds estimates of position and velocity and their covariance [[pp, pv], [pv, vv]].
type filter struct {
	p, v       float64
	pp, pv, vv float64
}

func newFilter(position, velocity, variance float64) *filter {
	return &filter{p: position, v: velocity, pp: variance, pv: 0.0, vv: variance}
}

// predict moves on one time step: p = p + v, and P = F P F^T + Q with F = [[1, 1], [0, 1]].
func (f *filter) predict(qPosition, qVelocity float64) {
	f.p = f.p + f.v
	nextPp := f.pp + 2.0*f.pv + f.vv + qPosition
	nextPv := f.pv + f.vv
	nextVv := f.vv + qVelocity
	f.pp = nextPp
	f.pv = nextPv
	f.vv = nextVv
}

// update corrects the prediction with a reading of the position whose variance is r. Returns the gain.
func (f *filter) update(z, r float64) float64 {
	s := f.pp + r // the variance of the difference between reading and prediction
	kP := f.pp / s
	kV := f.pv / s
	innovation := z - f.p
	f.p = f.p + kP*innovation
	f.v = f.v + kV*innovation
	// P = (I - K H) P, with H = [1, 0]: the reading only sees the position.
	nextVv := f.vv - kV*f.pv
	nextPv := (1.0 - kP) * f.pv
	nextPp := (1.0 - kP) * f.pp
	f.pp = nextPp
	f.pv = nextPv
	f.vv = nextVv
	return kP
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "No reading")
	readings := input.Get("readings").Items()
	steps := len(readings)
	first := []string{"null"}
	var empty []string
	var columns []string
	for k := 0; k <= steps; k++ {
		if k > 0 {
			reading := readings[k-1]
			if reading.IsNull() {
				first = append(first, "null")
			} else {
				first = append(first, strconv.FormatFloat(reading.Float(), 'g', -1, 64))
			}
		}
		empty = append(empty, "null")
		columns = append(columns, "\""+strconv.Itoa(k)+"\"")
	}
	values := []string{"[" + strings.Join(first, ", ") + "]"}
	for r := 1; r < 7; r++ {
		values = append(values, "["+strings.Join(empty, ", ")+"]")
	}
	table := t.Grid("filter", algoviz.MustParseJSON("{\"values\": ["+strings.Join(values, ", ")+"], \"row_labels\": "+
		rows+", \"col_labels\": ["+strings.Join(columns, ", ")+"]}"))
	track := t.Plot("track", []string{"truth", "reading", "estimate"}, "time", "position")
	spread := t.Plot("uncertainty", []string{"variance"}, "time", "position variance")

	kalman := newFilter(input.Get("position").Float(), input.Get("velocity").Float(), input.Get("variance").Float())
	table.SetReal(4, 0, kalman.p)
	table.SetReal(5, 0, kalman.v)
	table.SetReal(6, 0, kalman.pp)
	track.Add("estimate", 0, kalman.p)
	spread.Add("variance", 0, kalman.pp)
	truth := input.Get("truth")
	for k := 1; k <= steps; k++ {
		track.Add("truth", float64(k), truth.At(k-1).Float())
		kalman.predict(input.Get("q_position").Float(), input.Get("q_velocity").Float())
		table.SetReal(1, k, kalman.p)
		table.SetReal(2, k, kalman.pp)
		spread.Add("variance", float64(k)-0.5, kalman.pp)
		if readings[k-1].IsNull() {
			// No reading this step: the prediction is all there is, and its uncertainty stands.
			table.Mark(0, k, "rejected")
		} else {
			z := table.GetReal(0, k)
			track.Add("reading", float64(k), z)
			gain := kalman.update(z, input.Get("r").Float())
			table.SetReal(3, k, gain)
		}
		table.SetReal(4, k, kalman.p)
		table.SetReal(5, k, kalman.v)
		table.SetReal(6, k, kalman.pp)
		track.Add("estimate", float64(k), kalman.p)
		spread.Add("variance", float64(k), kalman.pp)
	}
}
