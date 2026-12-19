package fmath

import (
	"os"
	"path/filepath"
	"testing"

	"algoviz"
)

// Every function must reproduce spec/fmath-vectors.json exactly, bit for bit.
func TestVectors(t *testing.T) {
	text, err := os.ReadFile(filepath.Join("..", "..", "..", "spec", "fmath-vectors.json"))
	if err != nil {
		t.Fatal(err)
	}
	functions := algoviz.MustParseJSON(string(text)).Get("functions")
	for name, f := range map[string]func(float64) float64{
		"exp": Exp, "log": Log, "sin": Sin, "cos": Cos, "tanh": Tanh, "sigmoid": Sigmoid,
	} {
		entries := functions.Get(name).Items()
		if len(entries) == 0 {
			t.Errorf("no vectors for %s", name)
		}
		for _, entry := range entries {
			x, want := entry.At(0).Float(), entry.At(1).Float()
			if got := f(x); got != want {
				t.Errorf("%s(%v) = %v, want %v", name, x, got, want)
			}
		}
	}
}
