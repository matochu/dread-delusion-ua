package main

import (
	"strings"
	"testing"
)

func TestFind(t *testing.T) {
	rows, err := parse([]byte("A\tone\t_\tПерший рядок\nA\ttwo\t_\tДругий рядок\nB\tone\t_\tІнша таблиця\n"))
	if err != nil {
		t.Fatal(err)
	}
	for query, want := range map[string]int{"one": 2, "РЯДОК": 2, "інша": 1, "on": 0, "немає": 0} {
		if got := find(rows, query); len(got) != want {
			t.Errorf("%s: found %d, want %d", query, len(got), want)
		}
	}
	var b strings.Builder
	show(&b, rows, find(rows, "другий"), 1)
	if want := "  A one: Перший рядок\n> A two: Другий рядок\n"; b.String() != want {
		t.Errorf("%q", b.String())
	}
}

func TestArguments(t *testing.T) {
	for _, args := range [][]string{nil, {"other"}, {"check", "extra"}, {"find"}, {"find", ""}, {"find", "a", "-1"}, {"find", "a", "b"}} {
		if err := run(args); err == nil || err.Error() != usage {
			t.Errorf("%q: %v", args, err)
		}
	}
}

func TestLiteralTokens(t *testing.T) {
	table, _, _ := project(t)
	rows, err := parse([]byte(table))
	if err != nil {
		t.Fatal(err)
	}
	var found []int
	for i, r := range rows {
		if r.table == "UILIT" {
			found = append(found, i)
		}
	}
	if len(found) != 23 {
		t.Fatalf("found %d interface rows", len(found))
	}
	for _, i := range found {
		token := rows[i].token
		hits := find(rows, strings.ToUpper(token))
		if len(hits) != 1 || hits[0] != i {
			t.Fatalf("ambiguous token %s", token)
		}
		var b strings.Builder
		show(&b, rows, hits, 0)
		if !strings.Contains(b.String(), "UILIT * "+token+": ") {
			t.Fatal(b.String())
		}
	}
}
