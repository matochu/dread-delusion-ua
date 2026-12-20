package main

import (
	"fmt"
	"io"
	"os/exec"
	"strings"
)

// published reads the table of an earlier Git revision, such as a release tag.
func published(revision string) ([]row, error) {
	if strings.HasPrefix(revision, "-") {
		return nil, fmt.Errorf("not a revision: %s", revision)
	}
	b, err := exec.Command("git", "show", revision+":"+tablePath).Output()
	if err != nil {
		return nil, fmt.Errorf("no %s in revision %s: %w", tablePath, revision, err)
	}
	return parse(b)
}

// changes prints the rows that differ, in the order of the new table, and
// returns their number. The old text has a minus and the new one a plus.
func changes(w io.Writer, before, after []row) int {
	old := map[string]row{}
	for _, r := range before {
		old[r.id()] = r
	}
	count := 0
	for _, r := range after {
		was, known := old[r.id()]
		delete(old, r.id())
		if known && was.text == r.text {
			continue
		}
		count++
		fmt.Fprintln(w, r.label())
		if known {
			fmt.Fprintln(w, "- "+was.text)
		}
		fmt.Fprintln(w, "+ "+r.text)
	}
	for _, r := range before {
		if _, gone := old[r.id()]; gone {
			count++
			fmt.Fprintf(w, "%s\n- %s\n", r.label(), r.text)
		}
	}
	return count
}
