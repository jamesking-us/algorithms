package main

import (
	"errors"
	"fmt"
	"go/parser"
	"go/token"
	"io/fs"
	"os"
	"path/filepath"
	"slices"
	"strings"
)

// Topic is one topic package found under topics/.
type Topic struct {
	ID      string // "graphs/breadth-first-search"
	File    string // path from the module root: "topics/graphs/breadth-first-search/breadth-first-search.go"
	Package string // "breadthfirstsearch"
}

// ModuleRoot finds impl/go, the directory holding go.mod, from the working directory up.
func ModuleRoot() (string, error) {
	dir, err := os.Getwd()
	if err != nil {
		return "", err
	}
	for {
		if _, err := os.Stat(filepath.Join(dir, "go.mod")); err == nil {
			return dir, nil
		}
		parent := filepath.Dir(dir)
		if parent == dir {
			return "", errors.New("no go.mod above the working directory")
		}
		dir = parent
	}
}

// PackageName is the package a topic is declared in: the last part of its id without hyphens.
func PackageName(id string) string {
	return strings.ReplaceAll(id[strings.LastIndex(id, "/")+1:], "-", "")
}

// FileName is the path of a topic's source from the module root.
func FileName(id string) string {
	return "topics/" + id + "/" + id[strings.LastIndex(id, "/")+1:] + ".go"
}

// Topics lists the topic packages under root/topics in order of id, and checks that each
// follows the naming rule: one directory per topic, named as the id, holding one file named
// as the last part of the id and declaring the package PackageName(id).
func Topics(root string) ([]Topic, error) {
	var found []Topic
	var problems []string
	base := filepath.Join(root, "topics")
	err := filepath.WalkDir(base, func(path string, d fs.DirEntry, err error) error {
		if err != nil || d.IsDir() || !strings.HasSuffix(path, ".go") {
			return err
		}
		rel, _ := filepath.Rel(root, path)
		rel = filepath.ToSlash(rel)
		dir := filepath.ToSlash(filepath.Dir(rel))
		id := strings.TrimPrefix(dir, "topics/")
		if !strings.Contains(id, "/") || strings.Count(id, "/") != 1 {
			problems = append(problems, rel+": a topic is topics/<module>/<topic>/<topic>.go")
			return nil
		}
		if rel != FileName(id) {
			problems = append(problems, fmt.Sprintf("%s: the topic %s must be in %s, alone", rel, id, FileName(id)))
			return nil
		}
		file, err := parser.ParseFile(token.NewFileSet(), path, nil, parser.PackageClauseOnly)
		if err != nil {
			return err
		}
		if file.Name.Name != PackageName(id) {
			problems = append(problems, fmt.Sprintf("%s: declare `package %s`, not %s", rel, PackageName(id), file.Name.Name))
		}
		found = append(found, Topic{ID: id, File: rel, Package: PackageName(id)})
		return nil
	})
	if errors.Is(err, fs.ErrNotExist) {
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	if len(problems) > 0 {
		return nil, errors.New(strings.Join(problems, "\n"))
	}
	slices.SortFunc(found, func(a, b Topic) int { return strings.Compare(a.ID, b.ID) })
	return found, nil
}
