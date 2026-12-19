package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
)

// Every Go topic must be a catalog topic that lists it in its sources, and every Go source a
// catalog entry lists must exist.
func TestTopicsMatchCatalog(t *testing.T) {
	root, err := ModuleRoot()
	if err != nil {
		t.Fatal(err)
	}
	found, err := Topics(root)
	if err != nil {
		t.Fatal(err)
	}
	catalog := filepath.Join(root, "..", "..", "catalog")
	ported := map[string]bool{}
	for _, topic := range found {
		ported[topic.ID] = true
		sources, err := readSources(filepath.Join(catalog, topic.ID, "topic.json"))
		if err != nil {
			t.Errorf("%s: no catalog entry: %v", topic.ID, err)
			continue
		}
		if want := "impl/go/" + topic.File; sources["go"] != want {
			t.Errorf("%s: topic.json sources.go is %q, want %q", topic.ID, sources["go"], want)
		}
	}
	paths, _ := filepath.Glob(filepath.Join(catalog, "*", "*", "topic.json"))
	for _, path := range paths {
		sources, err := readSources(path)
		if err != nil {
			t.Fatal(err)
		}
		id, _ := filepath.Rel(catalog, filepath.Dir(path))
		id = filepath.ToSlash(id)
		if source, ok := sources["go"]; ok && !ported[id] {
			t.Errorf("%s: topic.json lists %s, which is not a topic package", id, source)
		}
	}
}

func TestNamingRule(t *testing.T) {
	for id, want := range map[string]string{
		"sorting/quicksort":                  "quicksort",
		"graphs/breadth-first-search":        "breadthfirstsearch",
		"geometry/segment-intersection-test": "segmentintersectiontest",
	} {
		if got := PackageName(id); got != want {
			t.Errorf("PackageName(%q) = %q, want %q", id, got, want)
		}
	}
	if got := FileName("graphs/breadth-first-search"); got != "topics/graphs/breadth-first-search/breadth-first-search.go" {
		t.Errorf("FileName = %q", got)
	}
}

func readSources(path string) (map[string]string, error) {
	text, err := os.ReadFile(path)
	if err != nil {
		return nil, err
	}
	var topic struct {
		Sources map[string]string `json:"sources"`
	}
	err = json.Unmarshal(text, &topic)
	return topic.Sources, err
}
