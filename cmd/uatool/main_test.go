package main

import (
	"os"
	"strings"
	"testing"
)

func project(t *testing.T) (table string, saved, font []byte) {
	t.Helper()
	read := func(p string) []byte {
		b, err := os.ReadFile("../../" + p)
		if err != nil {
			t.Fatal(err)
		}
		return b
	}
	return string(read(tablePath)), read(markupPath), read(fontPath)
}

func problems(t *testing.T, table string, saved, font []byte) []string {
	t.Helper()
	rows, err := parse([]byte(table))
	if err != nil {
		t.Fatal(err)
	}
	p, err := check(rows, saved, font)
	if err != nil {
		t.Fatal(err)
	}
	return p
}

func TestProject(t *testing.T) {
	table, saved, font := project(t)
	if p := problems(t, table, saved, font); len(p) != 0 {
		t.Fatalf("%d problems: %s", len(p), strings.Join(p[:min(len(p), 10)], "\n"))
	}
}

func TestDamage(t *testing.T) {
	table, saved, font := project(t)
	for _, c := range []struct{ name, old, new, want string }{
		{"placeholder", "{0}", "{9}", "markup"},
		{"bracket", "[[", "[", "markup"},
		{"paragraph", "##", "#", "markup"},
		{"prefix", "\t@@", "\t", "markup"},
		{"Russian letter", "и", "ы", "Russian letter"},
		{"Latin letter", "Вікно", "Biкно", "one word"},
		{"glyph", "Українська", "Українська☃", "font has no"},
		{"retired term", "Українська", "Поліматка", "retired term"},
	} {
		source := table
		if !strings.Contains(source, c.old) {
			source = strings.Replace(source, "Українська", c.old, 1)
		}
		p := problems(t, strings.Replace(source, c.old, c.new, 1), saved, font)
		if len(p) != 1 || !strings.Contains(p[0], c.want) {
			t.Errorf("%s: %q", c.name, p)
		}
	}
	first := strings.SplitN(string(saved), "\t", 3)
	at := strings.Index(table, "\n"+first[0]+"\t"+first[1]+"\t") + 1
	end := at + strings.IndexByte(table[at:], '\n') + 1
	if p := problems(t, table[:at]+table[end:], saved, font); len(p) != 1 || !strings.Contains(p[0], "missing") {
		t.Errorf("removed row: %q", p)
	}
}

func TestParse(t *testing.T) {
	for _, bad := range []string{"", "A\tb\t_\tтекст", "A\tb\t_\tтекст\r\n", "A\tb\tтекст\n", "A\tb\t_\t \n", "A\tb\t_\tодин\nA\tb\t_\tдва\n"} {
		if _, err := parse([]byte(bad)); err == nil {
			t.Errorf("accepted %q", bad)
		}
	}
}

func TestSignature(t *testing.T) {
	for text, want := range map[string]string{
		"Просто текст":                  "",
		"%% ((Так)).##Далі#рядок":       "%% ((=1 ))=1 ##=1 #=1",
		"{{шифр {0} шифр}} {Rune} {0}!": "{{=1 }}=1 {0} {Rune}",
	} {
		if got := signature(text); got != want {
			t.Errorf("%s: %q, want %q", text, got, want)
		}
	}
}

func TestFont(t *testing.T) {
	_, _, font := project(t)
	chars, err := readCmap(font)
	if err != nil {
		t.Fatal(err)
	}
	for _, c := range "АБВГҐДЕЄЖЗИІЇЙКЛМНОПРСТУФХЦЧШЩЬЮЯабвгґдеєжзиіїйклмнопрстуфхцчшщьюя'«»—…" {
		if !chars[c] {
			t.Errorf("no %q", c)
		}
	}
	if chars['☃'] {
		t.Error("the font has no snowman")
	}
	if _, err := readCmap(font[:100]); err == nil {
		t.Error("accepted a damaged font")
	}
}
