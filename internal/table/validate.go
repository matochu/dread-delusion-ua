// Package table checks inputs shared by the translation tools and packager.
package table

import (
	"bytes"
	"fmt"
	"hash/fnv"
	"regexp"
	"strings"
	"unicode/utf8"
)

// Match parseExtra in native/translation_table.h, including quest title keys.
func validKey(tag, key string) bool {
	if tag != "ITEM" && tag != "TASK" && tag != "BOOK" {
		return true
	}
	name, part, ok := strings.Cut(key, "|")
	if !ok || name == "" || part == "" {
		return false
	}
	if tag == "BOOK" {
		return part == "title" || part == "text"
	}
	if tag == "TASK" && name == part {
		return true
	}
	n := 0
	for _, c := range part {
		if c < '0' || c > '9' || n > 10000000 {
			return false
		}
		n = n*10 + int(c-'0')
	}
	return tag != "ITEM" || (n >= 1 && n <= 14)
}

// Validate checks the package layout and the field limits of the native parser.
func Validate(b []byte) error {
	if !utf8.Valid(b) || len(b) >= 5<<20 || !bytes.HasSuffix(b, []byte("\n")) || bytes.ContainsAny(b, "\x00\r") {
		return fmt.Errorf("invalid table encoding or length")
	}
	literal := regexp.MustCompile("^[0-9a-f]{16}$")
	counts := map[string]int{"GEN": 949, "ITEM": 648, "BOOK": 58, "TASK": 390, "UILIT": 23, "dialogue": 10285}
	seen := map[string]bool{}
	literalTargets := map[int]string{}
	for i, row := range strings.Split(strings.TrimSuffix(string(b), "\n"), "\n") {
		f := strings.Split(row, "\t")
		if len(f) != 4 || strings.TrimSpace(f[0]) == "" || strings.TrimSpace(f[1]) == "" || strings.TrimSpace(f[3]) == "" || (i < 949) != (f[0] == "GEN") ||
			len(f[3]) > 65535 || len(f[0]) > 110 || len(f[1]) > 110 {
			return fmt.Errorf("invalid row %d", i+1)
		}
		for _, field := range f {
			if strings.IndexFunc(field, func(r rune) bool { return r < 32 }) >= 0 {
				return fmt.Errorf("control character at row %d", i+1)
			}
		}
		if f[0] == "GEN" && len(f[3]) > 4096 {
			return fmt.Errorf("GEN text exceeds 4096 bytes at row %d", i+1)
		}
		if !validKey(f[0], f[1]) {
			return fmt.Errorf("invalid %s key at row %d", f[0], i+1)
		}
		if f[0] == "UILIT" {
			if f[1] != "*" || !literal.MatchString(f[2]) {
				return fmt.Errorf("invalid literal row %d", i+1)
			}
			literalTargets[i+1] = f[3]
		} else if f[2] != "_" {
			return fmt.Errorf("unexpected source text at row %d", i+1)
		}
		key := strings.Join(f[:3], "\t")
		if seen[key] {
			return fmt.Errorf("duplicate row %d", i+1)
		}
		seen[key] = true
		group := f[0]
		if _, ok := counts[group]; !ok {
			group = "dialogue"
		}
		counts[group]--
	}
	// Match world::rule after collecting all source tokens, including later rows.
	for row, target := range literalTargets {
		if strings.IndexFunc(target, func(r rune) bool { return r > 127 }) >= 0 {
			continue
		}
		h := fnv.New64a()
		h.Write([]byte(strings.Trim(target, " ")))
		if seen[fmt.Sprintf("UILIT\t*\t%016x", h.Sum64())] {
			return fmt.Errorf("literal target matches a source at row %d", row)
		}
	}
	for group, n := range counts {
		if n != 0 {
			return fmt.Errorf("wrong count for %s", group)
		}
	}
	return nil
}
