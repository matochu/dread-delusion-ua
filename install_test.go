package main

import (
	"archive/tar"
	"bytes"
	"encoding/json"
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
)

const (
	originalSettings = "original settings"
	changedSettings  = "settings with the plugin"
)

func must(t *testing.T, err error) {
	t.Helper()
	if err != nil {
		t.Fatal(err)
	}
}

// useSyntheticBuild replaces the supported game build with small text files,
// so the tests need no file of the game.
func useSyntheticBuild(t *testing.T) {
	oldPlain, oldHas, oldRegister, oldUnregister := plainSettings, hasPlugin, register, unregister
	oldID, oldPredecessors, oldStage, oldGame := packageID, predecessors, stageEvent, game
	t.Cleanup(func() {
		plainSettings, hasPlugin, register, unregister = oldPlain, oldHas, oldRegister, oldUnregister
		packageID, predecessors, stageEvent, game = oldID, oldPredecessors, oldStage, oldGame
	})
	// The words after the known start stand for the settings of another mod.
	plainSettings = func(b []byte) bool { return bytes.HasPrefix(b, []byte(originalSettings)) }
	hasPlugin = func(b []byte) bool { return bytes.HasPrefix(b, []byte(changedSettings)) }
	swap := func(from, to string) func([]byte) ([]byte, error) {
		return func(b []byte) ([]byte, error) {
			rest, ok := bytes.CutPrefix(b, []byte(from))
			if !ok {
				return nil, errors.New("unexpected settings")
			}
			return append([]byte(to), rest...), nil
		}
	}
	register, unregister = swap(originalSettings, changedSettings), swap(changedSettings, originalSettings)
	synthetic := map[string]string{}
	for path := range game {
		synthetic[path] = digest([]byte(path))
	}
	game = synthetic
	predecessors = map[string]bool{}
}

func testPayload(version string) (image, string) {
	p := image{}
	for _, n := range names {
		p[plugins+n] = []byte(version + " " + n)
	}
	return p, digest(manifest(p))
}

type install struct {
	*testing.T
	dir  string
	root *os.Root
}

func newInstall(t *testing.T) install {
	useSyntheticBuild(t)
	dir := t.TempDir()
	must(t, os.MkdirAll(filepath.Join(dir, plugins), 0755))
	r, err := os.OpenRoot(dir)
	must(t, err)
	t.Cleanup(func() { r.Close() })
	for path := range game {
		must(t, r.WriteFile(path, []byte(path), 0644))
	}
	must(t, r.WriteFile(manager, []byte(originalSettings), 0644))
	must(t, r.WriteFile("unrelated", []byte("keep"), 0644))
	return install{t, dir, r}
}

func (g install) content(path string) string {
	g.Helper()
	b, err := g.root.ReadFile(path)
	must(g.T, err)
	return string(b)
}

// state checks the whole installation, the journal and a file of the player.
func (g install) state(installed bool) {
	g.Helper()
	img, err := snapshot(g.root)
	must(g.T, err)
	got, err := validate(img)
	must(g.T, err)
	if got != installed {
		g.Fatalf("installed: %v, want %v", got, installed)
	}
	if _, err := g.root.Lstat(journal); !errors.Is(err, os.ErrNotExist) {
		g.Fatal("the journal remains")
	}
	if g.content("unrelated") != "keep" {
		g.Fatal("an unrelated file changed")
	}
}

func failAt(step int) func(int) error {
	return func(i int) error {
		if i == step {
			return errors.New("injected")
		}
		return nil
	}
}

func TestInstallUpdateRemove(t *testing.T) {
	g := newInstall(t)
	first, firstID := testPayload("first")
	second, secondID := testPayload("second")

	if change(g.root, "update", first, firstID, nil) == nil {
		t.Fatal("updated a game without the mod")
	}
	if change(g.root, "install", first, secondID, nil) == nil {
		t.Fatal("accepted a damaged package")
	}
	g.state(false)
	must(t, change(g.root, "install", first, firstID, nil))
	must(t, change(g.root, "install", first, firstID, nil))
	g.state(true)
	if g.content(choice) != "1" {
		t.Fatal("Ukrainian is off after the first install")
	}
	must(t, g.root.WriteFile(choice, []byte("0"), 0644))
	must(t, change(g.root, "install", first, firstID, nil))

	for _, action := range []string{"install", "update"} {
		if !errors.Is(change(g.root, action, second, secondID, nil), errOther) {
			t.Fatal("accepted an unknown installed version:", action)
		}
	}
	predecessors[firstID] = true
	if err := change(g.root, "install", second, secondID, nil); err == nil || !strings.Contains(err.Error(), "use update") {
		t.Fatal("install over another version:", err)
	}
	must(t, change(g.root, "update", second, secondID, nil))
	g.state(true)
	if g.content(choice) != "0" || g.content(plugins+names[1]) != "second "+names[1] {
		t.Fatal("the update lost the choice or the new text")
	}
	must(t, change(g.root, "remove", second, secondID, nil))
	must(t, change(g.root, "remove", second, secondID, nil))
	g.state(false)
	if g.content(manager) != originalSettings {
		t.Fatal("the original settings are not restored")
	}
}

func TestForeignFiles(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("first")
	for _, path := range paths[:len(paths)-1] {
		must(t, g.root.WriteFile(path, []byte("foreign"), 0644))
		if change(g.root, "install", p, id, nil) == nil || g.content(path) != "foreign" {
			t.Fatal("overwrote", path)
		}
		must(t, g.root.Remove(path))
	}
	must(t, change(g.root, "install", p, id, nil))
	for _, path := range paths {
		own := g.content(path)
		// Unknown settings that still name the plugin cannot be cleaned up.
		const foreign = "foreign " + plugin
		must(t, g.root.WriteFile(path, []byte(foreign), 0644))
		for _, action := range []string{"update", "remove"} {
			if change(g.root, action, p, id, nil) == nil || g.content(path) != foreign {
				t.Fatal("ignored a foreign change:", action, path)
			}
		}
		must(t, g.root.WriteFile(path, []byte(own), 0644))
	}
	g.state(true)
}

func TestFailureRollsBack(t *testing.T) {
	g := newInstall(t)
	first, firstID := testPayload("first")
	second, secondID := testPayload("second")
	predecessors[firstID] = true
	for step := range paths {
		if change(g.root, "install", first, firstID, failAt(step)) == nil {
			t.Fatal("missed a failed install")
		}
		g.state(false)
	}
	must(t, change(g.root, "install", first, firstID, nil))
	for step := range paths {
		if change(g.root, "update", second, secondID, failAt(step)) == nil ||
			change(g.root, "remove", first, firstID, failAt(step)) == nil {
			t.Fatal("missed a failed update or removal")
		}
		g.state(true)
		if g.content(plugins+names[1]) != "first "+names[1] {
			t.Fatal("the old version is not restored")
		}
	}
}

// TestInterrupted stops a separate process in the middle of a write.
func TestInterrupted(t *testing.T) {
	p, id := testPayload("first")
	if target := os.Getenv("UA_STAGE"); target != "" {
		useSyntheticBuild(t)
		r, err := os.OpenRoot(os.Getenv("UA_FOLDER"))
		must(t, err)
		stageEvent = func(path, phase string) {
			if path+"@"+phase == target {
				os.Exit(77)
			}
		}
		t.Fatal("not interrupted: ", change(r, "install", p, id, nil))
	}
	exe, err := os.Executable()
	must(t, err)
	for _, target := range []string{journal + "@open", journal + "@sync", journal + "@link",
		backup + "@link", plugins + names[0] + "@sync", receipt + "@link", manager + "@sync", manager + "@rename"} {
		g := newInstall(t)
		cmd := exec.Command(exe, "-test.run=^TestInterrupted$")
		cmd.Env = append(os.Environ(), "UA_STAGE="+target, "UA_FOLDER="+g.dir)
		if out, _ := cmd.CombinedOutput(); cmd.ProcessState.ExitCode() != 77 {
			t.Fatalf("%s: %s", target, out)
		}
		if _, err := g.root.Lstat(journal); err == nil {
			if change(g.root, "install", p, id, nil) == nil {
				t.Fatal("ignored a pending operation", target)
			}
			must(t, change(g.root, "recover", p, id, nil))
		}
		g.state(false)
		must(t, change(g.root, "install", p, id, nil))
		g.state(true)
	}
}

// exFAT and some network drives have no hard links.
func TestWithoutHardLinks(t *testing.T) {
	g := newInstall(t)
	old := link
	t.Cleanup(func() { link = old })
	link = func(*os.Root, string, string) error { return errors.New("not supported") }
	p, id := testPayload("first")
	must(t, change(g.root, "install", p, id, nil))
	g.state(true)
	must(t, change(g.root, "remove", p, id, nil))
	g.state(false)
	must(t, g.root.WriteFile("taken", []byte("foreign"), 0644))
	if replace(g.root, "taken", nil, []byte("new")) == nil || g.content("taken") != "foreign" {
		t.Fatal("overwrote a file")
	}
}

// TestPreviousRelease runs in CI with the package IDs of two releases.
func TestPreviousRelease(t *testing.T) {
	previous, next := os.Getenv("UA_PREVIOUS_ID"), os.Getenv("UA_PACKAGE_ID")
	if previous == "" && next == "" {
		t.Skip("runs before a release")
	}
	if len(previous) != 64 || len(next) != 64 || previous != next && !canUpgrade(previous, next) {
		t.Fatalf("add the previous package %q to predecessors in main.go", previous)
	}
}

// An installation that 0.1.4 began and did not finish has the choice 0.
func TestRecoverOlderChoice(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("first")
	before, err := snapshot(g.root)
	must(t, err)
	for _, value := range []string{"0", "2"} {
		after, err := plan(before, "install", p, id)
		must(t, err)
		after[choice] = []byte(value)
		raw, err := json.Marshal(transaction{Before: before, After: after})
		must(t, err)
		must(t, g.root.WriteFile(journal, raw, 0600))
		must(t, g.root.WriteFile(choice, after[choice], 0644))
		if err := change(g.root, "recover", p, id, nil); (err == nil) != (value == "0") {
			t.Fatal(value, err)
		}
		if value == "0" {
			g.state(false)
		}
	}
}

func TestRecoverChecksJournal(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("first")
	if change(g.root, "recover", p, id, nil) == nil {
		t.Fatal("recovered without a journal")
	}
	before, err := snapshot(g.root)
	must(t, err)
	after, err := plan(before, "install", p, id)
	must(t, err)
	foreign := image{}
	for path, b := range after {
		foreign[path] = b
	}
	foreign[plugins+names[0]] = []byte("foreign")
	foreign[receipt] = manifest(foreign)
	for _, tx := range []transaction{{Before: before, After: foreign}, {Before: after, After: after}, {Before: before, After: before}} {
		raw, err := json.Marshal(tx)
		must(t, err)
		must(t, g.root.WriteFile(journal, raw, 0600))
		if change(g.root, "recover", p, id, nil) == nil {
			t.Fatal("accepted a foreign journal")
		}
	}
	must(t, g.root.Remove(journal))
	g.state(false)
}

func TestGameUpdate(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("first")
	packageID = id
	updateGame := func() { must(t, g.root.WriteFile("UnityPlayer.dll", []byte("new version"), 0644)) }
	must(t, change(g.root, "install", p, id, nil))
	updateGame()
	if checkBuild(g.root) == nil {
		t.Fatal("accepted an unknown game build")
	}
	if change(g.root, "remove", p, id, failAt(len(paths)-1)) == nil {
		t.Fatal("missed an interrupted removal")
	}
	if g.content(manager) != originalSettings {
		t.Fatal("the plugin is active on an unknown build")
	}
	must(t, change(g.root, "recover", p, id, nil))
	g.state(false)

	must(t, g.root.WriteFile("UnityPlayer.dll", []byte("UnityPlayer.dll"), 0644))
	must(t, change(g.root, "install", p, id, nil))
	must(t, g.root.WriteFile(manager, []byte(originalSettings), 0644)) // Steam restored the settings.
	must(t, change(g.root, "remove", p, id, nil))
	g.state(false)
}

func TestEmbeddedIntegrity(t *testing.T) {
	p, id := testPayload("bundle")
	var b bytes.Buffer
	w := tar.NewWriter(&b)
	for _, name := range names {
		data := p[plugins+name]
		must(t, w.WriteHeader(&tar.Header{Name: "payload/" + name, Size: int64(len(data))}))
		_, err := w.Write(data)
		must(t, err)
	}
	must(t, w.Close())
	_, err := unpack(b.Bytes(), id)
	must(t, err)
	b.Bytes()[512] ^= 1
	for _, bad := range [][]byte{nil, b.Bytes()[:520], b.Bytes()} {
		if _, err := unpack(bad, id); err == nil {
			t.Fatal("damaged payload accepted")
		}
	}
}

func TestPrivate010Compatibility(t *testing.T) {
	// Digests of the DLL, translation and font downloaded from both 0.1.0 releases.
	manifest := "b48486dd66c251ea6fa091e9cb00b8231d7887a0838a76c91b6261537e4cdcac  DelusionLanguageProbe.dll\n" +
		"a7fece91b86d2ccdee5d0943ebfa243fda58786acccb5870984f7092c55cf216  DelusionMenu.tsv\n" +
		"ab12f37480884124f37228d2a3693a66a6f29b46af6b568b433787a74a7f4707  AlagardUA.ttf\n"
	old := digest([]byte(manifest))
	if !canUpgrade(old, digest([]byte("next"))) || canUpgrade(old, old) || canUpgrade("unknown", old) {
		t.Fatal("wrong upgrade decision for private 0.1.0")
	}
}
