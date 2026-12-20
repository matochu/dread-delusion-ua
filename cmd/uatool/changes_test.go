package main

import (
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
)

func TestChanges(t *testing.T) {
	read := func(text string) []row {
		rows, err := parse([]byte(text))
		if err != nil {
			t.Fatal(err)
		}
		return rows
	}
	before := read("A\tone\t_\tСтарий\nA\ttwo\t_\tТой самий\nA\tgone\t_\tЗайвий\n")
	after := read("A\tnew\t_\tНовий\nA\ttwo\t_\tТой самий\nA\tone\t_\tКращий\n")
	var b strings.Builder
	if n := changes(&b, before, after); n != 3 {
		t.Errorf("%d changes", n)
	}
	if want := "A new\n+ Новий\nA one\n- Старий\n+ Кращий\nA gone\n- Зайвий\n"; b.String() != want {
		t.Errorf("%q", b.String())
	}
	b.Reset()
	if n := changes(&b, after, after); n != 0 || b.Len() != 0 {
		t.Errorf("equal tables: %d %q", n, b.String())
	}
}

func TestPublishedTable(t *testing.T) {
	dir := t.TempDir()
	t.Chdir(dir)
	git := func(args ...string) {
		t.Helper()
		args = append([]string{"-c", "user.name=test", "-c", "user.email=test@example.com", "-c", "commit.gpgsign=false"}, args...)
		if out, err := exec.Command("git", args...).CombinedOutput(); err != nil {
			t.Fatal(string(out))
		}
	}
	write := func(text string) {
		t.Helper()
		if err := os.MkdirAll(filepath.Dir(tablePath), 0755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(tablePath, []byte(text), 0644); err != nil {
			t.Fatal(err)
		}
	}
	git("init", "-q")
	write("A\tone\t_\tСтарий\n")
	git("add", ".")
	git("commit", "-q", "-m", "first")
	git("tag", "v1")
	write("A\tone\t_\tНовий\n")
	rows, err := published("v1")
	if err != nil || len(rows) != 1 || rows[0].text != "Старий" {
		t.Fatal(rows, err)
	}
	for _, bad := range []string{"v2", "--help"} {
		if _, err := published(bad); err == nil {
			t.Error("accepted", bad)
		}
	}
}
