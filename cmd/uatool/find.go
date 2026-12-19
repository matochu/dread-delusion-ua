package main

import (
	"fmt"
	"io"
	"strings"
)

func (r row) label() string {
	label := r.table + " " + r.key
	if r.table == "UILIT" {
		label += " " + r.token
	}
	return label
}

// find matches a key, a literal token or part of the text, ignoring case.
func find(rows []row, query string) []int {
	query = strings.ToLower(query)
	var out []int
	for i, r := range rows {
		if strings.ToLower(r.key) == query || (r.table == "UILIT" && r.token == query) ||
			strings.Contains(strings.ToLower(r.text), query) {
			out = append(out, i)
		}
	}
	return out
}

// show prints the found rows, each with its neighbours from the same table.
func show(w io.Writer, rows []row, found []int, around int) {
	for n, at := range found {
		if n > 0 && around > 0 {
			fmt.Fprintln(w)
		}
		for i := max(0, at-around); i <= min(len(rows)-1, at+around); i++ {
			if rows[i].table != rows[at].table {
				continue
			}
			mark := " "
			if i == at && around > 0 {
				mark = ">"
			}
			fmt.Fprintf(w, "%s %s: %s\n", mark, rows[i].label(), rows[i].text)
		}
	}
}
