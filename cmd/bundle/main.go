// Builds the offline packages for Windows and Steam Deck.
package main

import (
	"archive/tar"
	"archive/zip"
	"bytes"
	"compress/gzip"
	"crypto/sha256"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"strings"
	"unicode/utf8"
)

func must(err error) {
	if err != nil {
		panic(err)
	}
}
func file(p string) []byte { b, e := os.ReadFile(p); must(e); return b }
func hash(b []byte) string { return fmt.Sprintf("%x", sha256.Sum256(b)) }
func run(env []string, name string, args ...string) {
	cmd := exec.Command(name, args...)
	cmd.Env = append(os.Environ(), env...)
	cmd.Stdout = os.Stdout
	cmd.Stderr = os.Stderr
	must(cmd.Run())
}

func validate(b []byte) error {
	if !utf8.Valid(b) || len(b) >= 5<<20 || !bytes.HasSuffix(b, []byte("\n")) || bytes.ContainsAny(b, "\x00\r") {
		return fmt.Errorf("invalid table encoding or length")
	}
	literal := regexp.MustCompile("^[0-9a-f]{16}$")
	counts := map[string]int{"GEN": 949, "ITEM": 648, "BOOK": 58, "TASK": 390, "UILIT": 23, "dialogue": 10285}
	seen := map[string]bool{}
	for i, row := range strings.Split(strings.TrimSuffix(string(b), "\n"), "\n") {
		f := strings.Split(row, "\t")
		if len(f) != 4 || f[0] == "" || f[1] == "" || f[3] == "" || (i < 949) != (f[0] == "GEN") ||
			len(f[3]) > 65535 || len(f[0]) > 110 || len(f[1]) > 110 {
			return fmt.Errorf("invalid row %d", i+1)
		}
		if f[0] == "UILIT" {
			if f[1] != "*" || !literal.MatchString(f[2]) {
				return fmt.Errorf("invalid literal row %d", i+1)
			}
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
	for group, n := range counts {
		if n != 0 {
			return fmt.Errorf("wrong count for %s", group)
		}
	}
	return nil
}

// release returns the version and requires its section in the changelog.
func release(version, changelog []byte) (string, error) {
	v := strings.TrimSuffix(string(version), "\n")
	if !regexp.MustCompile(`^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$`).MatchString(v) {
		return "", fmt.Errorf("VERSION must hold a number such as 0.1.0")
	}
	if !strings.Contains(string(changelog), "\n## "+v+"\n") {
		return "", fmt.Errorf("CHANGELOG.md has no section for %s", v)
	}
	return v, nil
}

func archiveName(version, platform string) string {
	if platform == "windows" {
		return "DelusionUA-" + version + "-Windows-x64.zip"
	}
	return "DelusionUA-" + version + "-SteamDeck-x64.tar.gz"
}

type entry struct {
	path string
	b    []byte
	mode os.FileMode
}

func pack(windows bool, list []entry) []byte {
	var buf bytes.Buffer
	if windows {
		w := zip.NewWriter(&buf)
		for _, e := range list {
			h := &zip.FileHeader{Name: e.path, Method: zip.Deflate}
			h.SetMode(e.mode)
			f, err := w.CreateHeader(h)
			must(err)
			_, err = f.Write(e.b)
			must(err)
		}
		must(w.Close())
	} else {
		g := gzip.NewWriter(&buf)
		w := tar.NewWriter(g)
		for _, e := range list {
			must(w.WriteHeader(&tar.Header{Name: e.path, Size: int64(len(e.b)), Mode: int64(e.mode)}))
			_, err := w.Write(e.b)
			must(err)
		}
		must(w.Close())
		must(g.Close())
	}
	return buf.Bytes()
}

func main() {
	if len(os.Args) != 1 {
		fmt.Println("go run ./cmd/bundle (requires clang++ and LLD, see BUILDING.md)")
		return
	}
	if _, err := os.Lstat("dist"); !os.IsNotExist(err) {
		fmt.Fprintln(os.Stderr, "dist already exists, move it away first")
		os.Exit(1)
	}
	version, err := release(file("VERSION"), file("CHANGELOG.md"))
	must(err)
	notices := file("NOTICES.txt")
	if hash(notices) != "8e1107d4f038ee6758cac6bb241f56a6f8fd7eb524db4c9d2f6f8debb9c45a8c" {
		panic("review notices and their toolchain license before bundling")
	}
	table := file("content/uk.tsv")
	must(validate(table))
	font := file("content/AlagardUA.ttf")
	if hash(font) != "ab12f37480884124f37228d2a3693a66a6f29b46af6b568b433787a74a7f4707" {
		panic("unexpected font")
	}
	lld := os.Getenv("LLD")
	if lld == "" {
		lld = "lld-link"
	}
	var prefix []string
	if strings.HasSuffix(lld, "rust-lld") {
		prefix = []string{"-flavor", "link"}
	}
	link := func(args ...string) { run(nil, lld, append(prefix, args...)...) }
	tmp, err := os.MkdirTemp(".", ".objects-")
	must(err)
	defer os.RemoveAll(tmp)
	obj := filepath.Join(tmp, "plugin.obj")
	lib := filepath.Join(tmp, "plugin.lib")
	dll := filepath.Join(tmp, "DelusionLanguageProbe.dll")
	run(nil, "clang++", "--target=x86_64-pc-windows-msvc", "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-fno-exceptions", "-fno-rtti", "-c", "native/plugin.cpp", "-o", obj)
	link("/lib", "/machine:x64", "/def:native/plugin.def", "/out:"+lib)
	link("/machine:x64", "/timestamp:0", "/nodefaultlib", "/dll", "/noentry", "/out:"+dll, obj, lib)
	payload := []entry{{"payload/DelusionLanguageProbe.dll", file(dll), 0644}, {"payload/DelusionMenu.tsv", table, 0644}, {"payload/AlagardUA.ttf", font, 0644}}
	manifest := ""
	for _, p := range payload {
		manifest += hash(p.b) + "  " + filepath.Base(p.path) + "\n"
	}
	fmt.Print(manifest)
	id := hash([]byte(manifest))
	fmt.Println("Version:", version)
	fmt.Println("Package ID:", id)
	checks := ""
	for _, platform := range []string{"windows", "linux"} {
		name, archive := "DelusionUA", archiveName(version, platform)
		if platform == "windows" {
			name += ".exe"
		}
		exe := filepath.Join(tmp, name)
		run([]string{"GOOS=" + platform, "GOARCH=amd64", "CGO_ENABLED=0", "GOPROXY=off", "GOWORK=off"}, "go", "build", "-trimpath", "-buildvcs=false", "-ldflags=-s -w -buildid= -X main.packageID="+id+" -X main.version="+version, "-o", exe, ".")
		entries := []entry{{name, file(exe), 0755}, {"README.md", file("README.md"), 0644}, {"NOTICES.txt", notices, 0644}}
		b := pack(platform == "windows", append(entries, payload...))
		must(os.WriteFile(filepath.Join(tmp, archive), b, 0644))
		checks += hash(b) + "  " + archive + "\n"
	}
	must(os.Mkdir("dist", 0755))
	for _, line := range strings.Split(strings.TrimSpace(checks), "\n") {
		p := strings.Fields(line)[1]
		must(os.Rename(filepath.Join(tmp, p), filepath.Join("dist", p)))
	}
	must(os.WriteFile("dist/SHA256SUMS.txt", []byte(checks), 0644))
	fmt.Print(checks)
}
