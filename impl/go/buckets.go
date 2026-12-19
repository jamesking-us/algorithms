package algoviz

import "slices"

// Buckets is the storage of a hash table: numbered buckets, each a list of entries with an
// integer key, an optional integer value and an optional label shown in place of the key.
type Buckets struct {
	t  *Tracer
	id string
	b  [][]entry
}

type entry struct {
	key, value int
}

// Buckets makes a table of count empty buckets, numbered 0, 1, 2, ... unless labels name them:
// t.Buckets("holes", 5, "30", "31", "32", "33", "34"), or t.Buckets("holes", 5, names...).
func (t *Tracer) Buckets(id string, count int, labels ...string) *Buckets {
	t.claim(id, "buckets")
	if len(labels) == 0 {
		t.emit("buckets.new", "id", id, "count", count)
	} else {
		t.emit("buckets.new", "id", id, "count", count, "labels", labels)
	}
	return &Buckets{t: t, id: id, b: make([][]entry, count)}
}

// Count returns the number of buckets.
func (b *Buckets) Count() int { return len(b.b) }

// Size returns the number of entries in a bucket.
func (b *Buckets) Size(bucket int) int { return len(b.b[bucket]) }

// Probe records that the bucket is being examined.
func (b *Buckets) Probe(bucket int) {
	b.t.emit("buckets.probe", "id", b.id, "bucket", bucket)
}

// Key returns the key of entry i in the bucket, recorded as a read.
func (b *Buckets) Key(bucket, i int) int {
	b.t.emit("buckets.read", "id", b.id, "bucket", bucket, "i", i)
	return b.b[bucket][i].key
}

// PeekKey returns the key of entry i in the bucket, untraced.
func (b *Buckets) PeekKey(bucket, i int) int { return b.b[bucket][i].key }

// Value returns the value of entry i in the bucket, untraced (0 if it has none).
func (b *Buckets) Value(bucket, i int) int { return b.b[bucket][i].value }

// Put adds an entry with no value at the end of the bucket.
func (b *Buckets) Put(bucket, key int) { b.put(bucket, key, 0, nil, nil) }

// PutValue adds an entry with a value, as in a map.
func (b *Buckets) PutValue(bucket, key, value int) { b.put(bucket, key, value, value, nil) }

// PutLabelled adds an entry with no value that shows label in place of its key.
func (b *Buckets) PutLabelled(bucket, key int, label string) { b.put(bucket, key, 0, nil, label) }

// PutValueLabelled adds an entry with a value that shows label in place of its key.
func (b *Buckets) PutValueLabelled(bucket, key, value int, label string) {
	b.put(bucket, key, value, value, label)
}

func (b *Buckets) put(bucket, key, value int, shown, label any) {
	b.b[bucket] = append(b.b[bucket], entry{key, value})
	b.t.emit("buckets.put", "id", b.id, "bucket", bucket, "key", key, "value", shown, "label", label)
}

// SetValue overwrites the value of entry i in the bucket.
func (b *Buckets) SetValue(bucket, i, value int) {
	b.b[bucket][i].value = value
	b.t.emit("buckets.value", "id", b.id, "bucket", bucket, "i", i, "value", value)
}

// Remove removes entry i from the bucket; later entries move up.
func (b *Buckets) Remove(bucket, i int) {
	b.b[bucket] = slices.Delete(b.b[bucket], i, i+1)
	b.t.emit("buckets.remove", "id", b.id, "bucket", bucket, "i", i)
}

// Mark gives the bucket a state until it is marked again ("rejected" for a tombstone).
func (b *Buckets) Mark(bucket int, state string) {
	b.t.emit("buckets.mark", "id", b.id, "bucket", bucket, "state", state)
}

// Resize replaces the table with count empty buckets. Save the entries first.
func (b *Buckets) Resize(count int) {
	b.b = make([][]entry, count)
	b.t.emit("buckets.resize", "id", b.id, "count", count)
}
