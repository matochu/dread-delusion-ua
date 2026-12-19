package main

import (
	"os"
	"testing"
)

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
	if replace(r, "file", []byte("original"), []byte("replacement")) == nil {
		t.Fatal("occupied temp file reused")
	}
	for path, want := range map[string]string{"file": "original", "file.ua-tmp": "other"} {
		got, err := r.ReadFile(path)
		if err != nil || string(got) != want {
			t.Fatal("unexpected change", path)
		}
	}
}
