package main

import (
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestSteamLibraries(t *testing.T) {
	root, card := t.TempDir(), filepath.Join(t.TempDir(), "Steam Card")
	write := func(path, contents string) {
		must(t, os.MkdirAll(filepath.Dir(path), 0755))
		must(t, os.WriteFile(path, []byte(contents), 0644))
	}
	const acf = "steamapps/appmanifest_1574240.acf"
	const manifest = `"AppState" { "appid" "1574240" "installdir" "Dread Delusion" }`
	for _, library := range []string{root, card} {
		write(filepath.Join(library, acf), manifest)
		write(filepath.Join(library, "steamapps/common/Dread Delusion/Dread Delusion.exe"), "fixture")
	}
	vdf := filepath.Join(root, "steamapps/libraryfolders.vdf")
	write(vdf, fmt.Sprintf(`"libraryfolders" { "1" { "path" %q "apps" { "1574240" "1" } } }`, card))
	dirs := discover([]string{root, root})
	if len(dirs) != 2 || !strings.Contains(dirs[1], "Steam Card") {
		t.Fatal(dirs)
	}
	if selectGame(dirs, func(string) string { return "2" }) != dirs[1] ||
		selectGame(dirs, func(string) string { return "3" }) != "" ||
		selectGame(nil, func(string) string { return root }) != root {
		t.Fatal("folder selection")
	}
	// Steam on the Deck keeps the game one level deeper.
	common := filepath.Join(card, "steamapps/common")
	deep := filepath.Join(common, "Dread Delusion/windows_content")
	must(t, os.Remove(filepath.Join(common, "Dread Delusion/Dread Delusion.exe")))
	write(filepath.Join(deep, executable), "fixture")
	real, err := filepath.EvalSymlinks(deep)
	must(t, err)
	if dirs := discover([]string{root}); len(dirs) != 2 || dirs[1] != real {
		t.Fatal(dirs)
	}
	for _, selected := range []string{common, filepath.Dir(deep), deep} {
		if gameFolder(selected) != deep {
			t.Fatal("the game is not found from", selected)
		}
	}
	if libraryFolder([]string{"relative", filepath.Join(root, "absent"), card}) != common || gameFolder(root) != root {
		t.Fatal("wrong start folder")
	}
	for _, bad := range []string{manifest + "{", strings.Replace(manifest, "1574240", "7", 1), strings.Replace(manifest, "Dread Delusion", "../common/Dread Delusion", 1)} {
		write(filepath.Join(card, acf), bad)
		if len(discover([]string{root})) != 1 {
			t.Fatal("invalid manifest accepted", bad)
		}
	}
	write(filepath.Join(card, acf), manifest)
	write(vdf, `"libraryfolders" { "1" { "path" "unterminated`)
	if len(discover([]string{root})) != 1 {
		t.Fatal("malformed library metadata accepted")
	}
}

func TestGuidedCycle(t *testing.T) {
	g := newInstall(t)
	payload, id := testPayload("first")
	packageID = id
	calls := 0
	execute := func(action, dir string) error {
		calls++
		if dir != g.dir {
			t.Fatal(dir)
		}
		return change(g.root, action, payload, packageID, nil)
	}
	check := func(want, answer string) {
		t.Helper()
		must(t, guide([]string{g.dir}, func(prompt string) string {
			if !strings.Contains(prompt, "to "+want+",") {
				t.Fatal(prompt)
			}
			return answer
		}, execute))
	}
	check("install", "")
	if calls != 0 {
		t.Fatal("cancel wrote files")
	}
	check("install", "y")
	g.state(true)
	predecessors[id] = true
	payload, packageID = testPayload("second")
	check("update", "y")
	g.state(true)
	check("remove", "y")
	g.state(true)
	check("remove", "remove")
	g.state(false)
	if calls != 3 {
		t.Fatal(calls)
	}
	must(t, g.root.WriteFile(journal, []byte("invalid"), 0600))
	check("recover", "")
	must(t, g.root.Remove(journal))
	must(t, g.root.WriteFile("Dread Delusion.exe", []byte("changed"), 0644))
	if err := guide([]string{g.dir}, func(string) string { return "y" }, execute); err == nil || calls != 3 {
		t.Fatal("unsupported build accepted")
	}
}
