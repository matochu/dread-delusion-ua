package main

import (
	"archive/tar"
	"archive/zip"
	"bytes"
	"compress/gzip"
	"io"
	"os"
	"strings"
	"testing"
)

func TestTable(t *testing.T) {
	if validate([]byte("GEN\ta\toriginal\tb\n")) == nil {
		t.Fatal("original text allowed")
	}
	if _, err := os.Stat("../../content/uk.tsv"); os.IsNotExist(err) {
		t.Skip("run again in the prepared project")
	}
	b := file("../../content/uk.tsv")
	if err := validate(b); err != nil {
		t.Fatal(err)
	}
	for _, bad := range [][]byte{b[:len(b)-1], bytes.Replace(b, []byte("\t_\t"), []byte("\toriginal\t"), 1), append(b, b...)} {
		if validate(bad) == nil {
			t.Fatal("invalid table accepted")
		}
	}
}

func TestRelease(t *testing.T) {
	v, err := release(file("../../VERSION"), file("../../CHANGELOG.md"))
	if err != nil {
		t.Fatal(err)
	}
	if archiveName(v, "windows") == archiveName(v, "linux") || !strings.Contains(archiveName(v, "linux"), v) {
		t.Fatal("archive names")
	}
	log := []byte("# Changelog\n\n## 1.2.3\n")
	if v, err := release([]byte("1.2.3\n"), log); err != nil || v != "1.2.3" {
		t.Fatal(v, err)
	}
	for _, bad := range []string{"", "1.2\n", "v1.2.3\n", "1.2.3 x\n", "01.2.3\n", "1.2.4\n"} {
		if _, err := release([]byte(bad), log); err == nil {
			t.Errorf("accepted %q", bad)
		}
	}
}

func TestArchives(t *testing.T) {
	list := []entry{{"installer", []byte("binary"), 0755}, {"payload/data", []byte("data"), 0644}}
	for _, win := range []bool{false, true} {
		b := pack(win, list)
		if !bytes.Equal(b, pack(win, list)) {
			t.Fatal("non-reproducible archive")
		}
		var got []string
		if win {
			r, err := zip.NewReader(bytes.NewReader(b), int64(len(b)))
			must(err)
			for _, f := range r.File {
				got = append(got, f.Name)
			}
		} else {
			g, err := gzip.NewReader(bytes.NewReader(b))
			must(err)
			defer g.Close()
			r := tar.NewReader(g)
			for {
				h, e := r.Next()
				if e == io.EOF {
					break
				}
				must(e)
				if h.Name == "installer" && h.Mode != 0755 {
					t.Fatal("missing execute bit")
				}
				got = append(got, h.Name)
			}
		}
		if strings.Join(got, ",") != "installer,payload/data" {
			t.Fatal(got)
		}
	}
}
