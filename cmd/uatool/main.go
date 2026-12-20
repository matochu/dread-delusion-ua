// Checks for the Ukrainian translation table. Needs no game files.
package main

import (
	"bytes"
	"errors"
	"fmt"
	"os"
	"strconv"
	"strings"
	"unicode/utf8"

	"delusion.local/installer/internal/table"
)

const (
	tablePath  = "content/uk.tsv"
	markupPath = "content/markup.tsv"
	fontPath   = "content/AlagardUA.ttf"
)

const usage = `Run from the repository root:

  go run ./cmd/uatool check          check the table, its markup and the font
  go run ./cmd/uatool find TEXT [N]  find rows by key, literal token or text, with N rows around each
  go run ./cmd/uatool changes REV    list the rows changed since a Git revision, such as a release tag
  go run ./cmd/uatool baseline       record the current markup after a reviewed change`

type row struct {
	line  int
	table string
	key   string
	token string // "_", or the hash of an interface literal
	text  string
}

func (r row) id() string { return r.table + "\t" + r.key + "\t" + r.token }

func (r row) String() string { return fmt.Sprintf("line %d, %s", r.line, r.label()) }

func parse(b []byte) ([]row, error) {
	if !utf8.Valid(b) || !bytes.HasSuffix(b, []byte("\n")) || bytes.ContainsAny(b, "\x00\r") {
		return nil, errors.New("the table must be UTF-8 with LF line ends and a final line end")
	}
	var rows []row
	seen := map[string]int{}
	for i, line := range strings.Split(strings.TrimSuffix(string(b), "\n"), "\n") {
		f := strings.Split(line, "\t")
		if len(f) != 4 {
			return nil, fmt.Errorf("line %d: expected 4 fields, found %d", i+1, len(f))
		}
		for _, v := range f {
			if strings.TrimSpace(v) == "" {
				return nil, fmt.Errorf("line %d: empty field", i+1)
			}
		}
		r := row{i + 1, f[0], f[1], f[2], f[3]}
		if first := seen[r.id()]; first != 0 {
			return nil, fmt.Errorf("line %d repeats the key of line %d", i+1, first)
		}
		seen[r.id()] = i + 1
		rows = append(rows, r)
	}
	return rows, nil
}

func load() ([]row, error) {
	b, err := os.ReadFile(tablePath)
	if err != nil {
		return nil, err
	}
	if err := table.Validate(b); err != nil {
		return nil, err
	}
	return parse(b)
}

func run(args []string) error {
	if len(args) > 1 && len(args) < 4 && args[0] == "find" && args[1] != "" {
		around := 0
		if len(args) == 3 {
			n, err := strconv.ParseUint(args[2], 10, 8)
			if err != nil {
				return errors.New(usage)
			}
			around = int(n)
		}
		rows, err := load()
		if err != nil {
			return err
		}
		found := find(rows, args[1])
		if len(found) == 0 {
			return errors.New("nothing found")
		}
		show(os.Stdout, rows, found, around)
		return nil
	}
	if len(args) == 2 && args[0] == "changes" && args[1] != "" {
		before, err := published(args[1])
		if err != nil {
			return err
		}
		after, err := load()
		if err != nil {
			return err
		}
		n := changes(os.Stdout, before, after)
		fmt.Fprintf(os.Stderr, "%d changed rows\n", n)
		return nil
	}
	if len(args) != 1 {
		return errors.New(usage)
	}
	switch args[0] {
	case "check":
		rows, err := load()
		if err != nil {
			return err
		}
		saved, err := os.ReadFile(markupPath)
		if err != nil {
			return err
		}
		font, err := os.ReadFile(fontPath)
		if err != nil {
			return err
		}
		problems, err := check(rows, saved, font)
		if err != nil {
			return err
		}
		for _, p := range problems {
			fmt.Println(p)
		}
		if len(problems) != 0 {
			return fmt.Errorf("%d problems in %d rows", len(problems), len(rows))
		}
		fmt.Printf("%d rows, no problems\n", len(rows))
		return nil
	case "baseline":
		rows, err := load()
		if err != nil {
			return err
		}
		return os.WriteFile(markupPath, baseline(rows), 0644)
	}
	return errors.New(usage)
}

func main() {
	if err := run(os.Args[1:]); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}
