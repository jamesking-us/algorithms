// Command algoviz-runner runs topics and writes their traces.
//
// Usage: algoviz-runner <manifest>
//
// Each manifest line is: topic-id <TAB> input-name <TAB> input-path <TAB> output-path.
//
// The topics are the packages under topics/. `go generate ./cmd/algoviz-runner` writes
// topics_gen.go, which imports each of them and registers its Run function under its id;
// tools/algoviz.py does this before every build. Adding a topic never means editing a list.
package main

//go:generate go run ../../internal/gentopics

import (
	"bufio"
	"errors"
	"fmt"
	"os"
	"strings"

	"algoviz"
)

// Run is the entry point every topic package exports.
type Run = func(input algoviz.JSON, t *algoviz.Tracer)

var topics = map[string]Run{}

// register is called by the generated topics_gen.go.
func register(id string, run Run) { topics[id] = run }

func main() {
	if len(os.Args) != 2 {
		fmt.Fprintln(os.Stderr, "usage: algoviz-runner <manifest>")
		os.Exit(2)
	}
	manifest, err := os.ReadFile(os.Args[1])
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	for _, line := range strings.Split(string(manifest), "\n") {
		if strings.TrimSpace(line) == "" {
			continue
		}
		parts := strings.Split(line, "\t")
		if len(parts) != 4 {
			fmt.Fprintf(os.Stderr, "bad manifest line: %q\n", line)
			os.Exit(1)
		}
		if err := runOne(parts[0], parts[1], parts[2], parts[3]); err != nil {
			fmt.Fprintf(os.Stderr, "%s %s: %v\n", parts[0], parts[1], err)
			os.Exit(1)
		}
	}
}

// runOne runs one topic on one input and writes the trace. A panic in the topic is an error.
func runOne(topic, inputName, inputPath, outputPath string) (err error) {
	run, ok := topics[topic]
	if !ok {
		return fmt.Errorf("unknown topic (is topics_gen.go up to date? run go generate ./cmd/algoviz-runner)")
	}
	text, err := os.ReadFile(inputPath)
	if err != nil {
		return err
	}
	input, err := algoviz.ParseJSON(text)
	if err != nil {
		return err
	}
	file, err := os.Create(outputPath)
	if err != nil {
		return err
	}
	defer func() {
		if closeErr := file.Close(); err == nil {
			err = closeErr
		}
	}()
	out := bufio.NewWriterSize(file, 1<<16)
	t := algoviz.NewTracer(out)
	defer func() {
		if r := recover(); r != nil {
			// Keep what was traced before the panic. The panic is the error; a failed write of
			// the partial trace is reported with it rather than lost.
			err = fmt.Errorf("%v", r)
			if flushErr := out.Flush(); flushErr != nil {
				err = errors.Join(err, flushErr)
			}
		}
	}()
	t.Header(topic, inputName)
	run(input, t)
	if t.Err() != nil {
		return t.Err()
	}
	return out.Flush()
}
