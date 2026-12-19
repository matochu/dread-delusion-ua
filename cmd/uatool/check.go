package main

import (
	"errors"
	"fmt"
	"regexp"
	"sort"
	"strings"
	"unicode"
)

var (
	pairs        = []string{"[[", "]]", "((", "))", "<<", ">>", "{{", "}}"}
	prefixes     = []string{"@@", "%%", "&&", "~~"}
	cipher       = regexp.MustCompile(`\{\{.*?\}\}`)
	placeholder  = regexp.MustCompile(`\{[A-Za-z0-9_]+\}`)
	word         = regexp.MustCompile(`\p{L}+`)
	russianChars = "ыэъёЫЭЪЁ"
)

// retired lists wordings the glossary rejects, in lower case.
var retired = map[string]string{
	"полімат":            "полігістор",
	"міліці":             "ополчення",
	"корупці":            "Спотворення or гнилість",
	"царство безмежних":  "Королівство Безмежних",
	"царства безмежних":  "Королівства Безмежних",
	"царстві безмежних":  "Королівстві Безмежних",
	"царством безмежних": "Королівством Безмежних",
}

// signature lists the markup of a line: its prefix, the count of each token
// and the placeholders. It is empty for a line without markup. Some lines of
// the game have unbalanced brackets, so counts are compared, not balance.
func signature(text string) string {
	var out []string
	for _, p := range prefixes {
		if strings.HasPrefix(strings.TrimSpace(text), p) {
			out = append(out, p)
		}
	}
	for _, p := range pairs {
		if n := strings.Count(text, p); n != 0 {
			out = append(out, fmt.Sprintf("%s=%d", p, n))
		}
	}
	double := strings.Count(text, "##")
	if double != 0 {
		out = append(out, fmt.Sprintf("##=%d", double))
	}
	if single := strings.Count(strings.ReplaceAll(text, "##", ""), "#"); single != 0 {
		out = append(out, fmt.Sprintf("#=%d", single))
	}
	names := placeholder.FindAllString(cipher.ReplaceAllString(text, ""), -1)
	sort.Strings(names)
	return strings.Join(append(out, names...), " ")
}

func baseline(rows []row) []byte {
	var b strings.Builder
	for _, r := range rows {
		if s := signature(r.text); s != "" {
			b.WriteString(r.id() + "\t" + s + "\n")
		}
	}
	return []byte(b.String())
}

func check(rows []row, saved, font []byte) ([]string, error) {
	expected := map[string]string{}
	for i, line := range strings.Split(strings.TrimSuffix(string(saved), "\n"), "\n") {
		cut := strings.LastIndexByte(line, '\t')
		if cut < 0 {
			return nil, fmt.Errorf("%s: line %d is invalid", markupPath, i+1)
		}
		expected[line[:cut]] = line[cut+1:]
	}
	glyphs, err := readCmap(font)
	if err != nil {
		return nil, err
	}
	if len(glyphs) == 0 {
		return nil, errors.New("the font maps no characters")
	}
	var problems []string
	for _, r := range rows {
		add := func(format string, a ...any) {
			problems = append(problems, r.String()+": "+fmt.Sprintf(format, a...))
		}
		if got, want := signature(r.text), expected[r.id()]; got != want {
			add("markup is %q, expected %q", got, want)
		}
		delete(expected, r.id())
		plain := cipher.ReplaceAllString(r.text, "")
		if strings.ContainsAny(plain, russianChars) {
			add("Russian letter")
		}
		for old, use := range retired {
			if strings.Contains(strings.ToLower(plain), old) {
				add("retired term %q, use %s", old, use)
			}
		}
		for _, w := range word.FindAllString(plain, -1) {
			if hasScript(w, unicode.Latin) && hasScript(w, unicode.Cyrillic) {
				add("Latin and Cyrillic letters in one word: %s", w)
			}
		}
		missing := map[rune]bool{}
		for _, c := range plain {
			if !glyphs[c] && !missing[c] {
				missing[c] = true
				add("the font has no %q (%U)", c, c)
			}
		}
	}
	var lost []string
	for id := range expected {
		lost = append(lost, strings.ReplaceAll(id, "\t", " ")+": row with markup is missing")
	}
	sort.Strings(lost)
	return append(problems, lost...), nil
}

func hasScript(s string, script *unicode.RangeTable) bool {
	return strings.ContainsFunc(s, func(c rune) bool { return unicode.Is(script, c) })
}
