package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestLibraryPaths(t *testing.T) {
	dir := t.TempDir()
	for _, name := range []string{"Steam Games", "Ігри", strings.Repeat("x", 205)} {
		path := filepath.Join(dir, name)
		if err := os.Mkdir(path, 0700); err != nil {
			t.Fatal(err)
		}
		if (checkLocation(path) == nil) != (name == "Steam Games") {
			t.Fatal("wrong path decision", name)
		}
	}
}

func TestStagingGuards(t *testing.T) {
	r, err := os.OpenRoot(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	defer r.Close()
	if err := replace(r, "file", nil, []byte("original")); err != nil {
		t.Fatal(err)
	}
	if replace(r, "file", nil, []byte("collision")) == nil {
		t.Fatal("collision ignored")
	}
	if replace(r, "file", []byte("different"), nil) == nil {
		t.Fatal("foreign file removed")
	}
	if err := r.WriteFile("file.ua-tmp", []byte("other"), 0644); err != nil {
		t.Fatal(err)
	}
	if err := replace(r, "file", []byte("original"), []byte("replacement")); err != nil {
		t.Fatal(err)
	}
	for path, want := range map[string]string{"file": "replacement", "file.ua-tmp": "other"} {
		got, err := r.ReadFile(path)
		if err != nil || string(got) != want {
			t.Fatal("unexpected change", path)
		}
	}
}
