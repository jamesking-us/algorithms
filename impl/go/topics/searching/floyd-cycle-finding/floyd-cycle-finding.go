// Floyd's cycle finding: a tortoise and a hare on a linked list that may loop back on itself.
package floydcyclefinding

import "algoviz"

// findCycle returns the first node of the cycle and the cycle's length, or (nil, 0) if the list
// ends.
func findCycle(nodes *algoviz.Nodes, t *algoviz.Tracer, head *algoviz.Node) (*algoviz.Node, int) {
	// Phase 1: the hare takes two steps for every one the tortoise takes.
	tortoise := head
	hare := head
	nodes.Pointer("tortoise", tortoise)
	nodes.Pointer("hare", hare)
	steps := 0
	met := false
	for hare != nil && hare.Next() != nil {
		tortoise = tortoise.Next()
		hare = hare.Next().Next()
		steps++
		t.Set("steps", steps)
		nodes.Pointer("tortoise", tortoise)
		nodes.Pointer("hare", hare)
		if tortoise == hare {
			met = true
			break
		}
	}
	if !met {
		t.Note("The hare reached the end of the list: there is no cycle")
		return nil, 0
	}
	hare.Mark("pivot")
	t.Note("They meet inside the cycle")

	// Phase 2: from the head and from the meeting point, at the same speed, they meet at the start.
	tortoise = head
	nodes.Pointer("tortoise", tortoise)
	for tortoise != hare {
		tortoise = tortoise.Next()
		hare = hare.Next()
		nodes.Pointer("tortoise", tortoise)
		nodes.Pointer("hare", hare)
	}
	start := tortoise
	start.Mark("target")
	nodes.Drop("tortoise")

	// Phase 3: walk once round the cycle to measure it.
	length := 1
	t.Set("length", length)
	hare = start.Next()
	nodes.Pointer("hare", hare)
	for hare != start {
		hare.Mark("path")
		length++
		t.Set("length", length)
		hare = hare.Next()
		nodes.Pointer("hare", hare)
	}
	nodes.Drop("hare")
	return start, length
}

// build links the values into a list; the last node links back to node cycleStart, if it is not -1.
func build(nodes *algoviz.Nodes, values []int, cycleStart int) *algoviz.Node {
	var created []*algoviz.Node
	for _, value := range values {
		created = append(created, nodes.Create(value))
	}
	for i := 0; i+1 < len(created); i++ {
		created[i].SetNext(created[i+1])
	}
	if len(created) == 0 {
		return nil
	}
	nodes.Pointer("head", created[0])
	if cycleStart >= 0 {
		created[len(created)-1].SetNext(created[cycleStart])
	}
	return created[0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	nodes := t.Nodes("list", "list")
	head := build(nodes, input.Get("values").Ints(), input.Get("cycle_start").Int())
	findCycle(nodes, t, head)
}
