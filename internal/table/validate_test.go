package table

import (
	"bytes"
	"os"
	"strings"
	"testing"
)

func TestNativeLimits(t *testing.T) {
	b, err := os.ReadFile("../../content/uk.tsv")
	if err != nil {
		t.Fatal(err)
	}
	if err := Validate(b); err != nil {
		t.Fatal(err)
	}
	for _, tc := range []struct {
		old, replacement string
		valid            bool
	}{
		{"unknown|1\t", "unknown|15\t", false},
		{"unknown|1\t", "unknown|0\t", false},
		{"unknown|1\t", "unknown|x\t", false},
		{"Українська", strings.Repeat("ї", 2048), true},
		{"Українська", strings.Repeat("ї", 2048) + "a", false},
		{"Українська", "a\x01b", false},
	} {
		changed := bytes.Replace(b, []byte(tc.old), []byte(tc.replacement), 1)
		if bytes.Equal(b, changed) || (Validate(changed) == nil) != tc.valid {
			t.Errorf("unexpected result for %q with replacement length %d", tc.old, len(tc.replacement))
		}
	}
}

func TestLiteralTargetMatchesLaterSource(t *testing.T) {
	b, err := os.ReadFile("../../content/uk.tsv")
	if err != nil {
		t.Fatal(err)
	}
	// Synthetic FNV-1a token for "hello", used by a later rule.
	b = bytes.Replace(b, []byte("a60862846befa909"), []byte("a430d84680aabd0b"), 1)
	if err := Validate(b); err != nil {
		t.Fatal(err)
	}
	b = bytes.Replace(b, []byte("[ОЧИСТИТИ]"), []byte(" hello "), 1)
	if err := Validate(b); err == nil || !strings.Contains(err.Error(), "literal target") {
		t.Fatalf("expected a literal target collision, got %v", err)
	}
}

func TestCompositeKeys(t *testing.T) {
	for _, tc := range []struct {
		tag, key string
		valid    bool
	}{
		{"ITEM", "sword|14", true}, {"ITEM", "sword|", false},
		{"BOOK", "a|title", true}, {"BOOK", "a|text", true}, {"BOOK", "a|3", false},
		{"TASK", "a|a", true}, {"TASK", "a|0", true}, {"TASK", "a|b", false},
		{"TASK", "|a", false}, {"TASK", "a|100000010", false},
	} {
		if validKey(tc.tag, tc.key) != tc.valid {
			t.Errorf("%s %s", tc.tag, tc.key)
		}
	}
}
