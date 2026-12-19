package main

import (
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

type fakeUI struct {
	answers []int
	path    string
	shown   []dialog
	notices []string
	open    int
}

func (ui *fakeUI) prompt(d dialog) (int, error) {
	ui.shown = append(ui.shown, d)
	if len(ui.answers) == 0 || d.title == "" || d.text == "" || d.primary == "" || d.dismiss == "" {
		return 0, errors.New("unexpected dialog: " + d.text)
	}
	answer := ui.answers[0]
	ui.answers = ui.answers[1:]
	return answer, nil
}
func (ui *fakeUI) folder(string) (string, error) { return ui.path, nil }
func (ui *fakeUI) busy(string) func()            { ui.open++; return func() { ui.open-- } }
func (ui *fakeUI) notice(d dialog) error {
	if d.title == "" || d.text == "" || d.dismiss == "" || d.primary != "" {
		return errors.New("incomplete notice: " + d.title)
	}
	ui.notices = append(ui.notices, d.title+"\n"+d.text)
	return nil
}

// text returns everything the player saw.
func (ui *fakeUI) text() string {
	var all []string
	for _, d := range ui.shown {
		all = append(all, d.title, d.text)
	}
	return strings.Join(append(all, ui.notices...), "\n")
}

func TestGraphicalCycle(t *testing.T) {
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
	check := func(games []string, confirmed bool, answers ...int) *fakeUI {
		t.Helper()
		ui := &fakeUI{answers: answers, path: g.dir}
		before := calls
		must(t, graphical(ui, games, suggested, execute))
		if len(ui.notices) > 0 != confirmed || (calls != before) != confirmed || len(ui.answers) != 0 || ui.open != 0 {
			t.Fatal(ui, calls, before)
		}
		return ui
	}
	check(nil, false, 0)
	check(nil, false, 1, 0)
	check([]string{"other", g.dir}, true, 2, 1, 1)
	g.state(true)
	predecessors[id] = true
	payload, packageID = testPayload("second")
	check([]string{g.dir}, true, 1)
	g.state(true)
	// The default answers never remove the installed version.
	check([]string{g.dir}, false, 1, 0)
	ui := check([]string{g.dir}, false, 2, 1, 0)
	if !ui.shown[0].closing || ui.shown[0].primary != newFolder || ui.shown[1].primary != "Назад" {
		t.Fatal("removal is a default answer", ui.shown)
	}
	check([]string{g.dir}, false, 2, 0)
	g.state(true)
	check([]string{g.dir}, true, 2, 2)
	g.state(false)
	must(t, g.root.WriteFile(journal, []byte("damaged"), 0600))
	check([]string{g.dir}, false, 0)
	ui = &fakeUI{answers: []int{1, 0}}
	if err := graphical(ui, []string{g.dir}, suggested, execute); !errors.Is(err, errJournal) || len(ui.notices) != 0 {
		t.Fatal("expected recovery to reject the damaged journal", err)
	}
}

func TestGraphicalGuards(t *testing.T) {
	execute := func(string, string) error { t.Fatal("unexpected write"); return nil }
	bad := func(string) (string, error) { return "", errors.New("unknown game") }
	must(t, graphical(&fakeUI{answers: []int{0}}, []string{"unknown"}, bad, execute))
	must(t, graphical(&fakeUI{answers: []int{1}}, nil, bad, execute))
	ui := &fakeUI{answers: []int{1, 0}}
	scan := func(string) (string, error) { return "install", nil }
	if graphical(ui, []string{"game"}, scan, func(string, string) error { return nil }) == nil || len(ui.notices) != 0 {
		t.Fatal("reported success without a verified change")
	}
}

func TestRunningGame(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("first")
	packageID = id
	running := 2
	execute := func(action, dir string) error {
		if running > 0 {
			running--
			return errRunning
		}
		return change(g.root, action, p, id, nil)
	}
	ui := &fakeUI{answers: []int{1, 0}}
	must(t, graphical(ui, []string{g.dir}, suggested, execute))
	g.state(false)
	running = 2
	ui = &fakeUI{answers: []int{1, 1, 1}}
	must(t, graphical(ui, []string{g.dir}, suggested, execute))
	g.state(true)
	if strings.Contains(ui.text(), "не завершено") || ui.open != 0 {
		t.Fatal(ui.text())
	}
}

// A failed write is rolled back, and the player learns that nothing changed.
func TestFailureMessages(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("first")
	packageID = id
	ui := &fakeUI{answers: []int{1, 0}}
	err := graphical(ui, []string{g.dir}, suggested, func(action, dir string) error {
		return change(g.root, action, p, id, failAt(3))
	})
	if err == nil || !strings.Contains(ui.text(), "лишилися такими, як були") {
		t.Fatal(err, ui.text())
	}
	g.state(false)
	for _, err := range []error{errNoGame, errBuild, errLocation, errRunning, errModified, errForeign, errOther, errPackage, errJournal} {
		if strings.Contains(explain(err), "непередбачена") {
			t.Fatal("no advice for", err)
		}
	}
}

// Steam updated the game, so its settings file is new and the mod is inactive.
func TestRemoveAfterGameUpdate(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("first")
	packageID = id
	execute := func(action, dir string) error { return change(g.root, action, p, packageID, nil) }
	const updated = "settings of the next build"
	must(t, change(g.root, "install", p, id, nil))
	must(t, g.root.WriteFile(manager, []byte(updated), 0644))
	must(t, g.root.WriteFile("GameAssembly.dll", []byte("next build"), 0644))

	ui := &fakeUI{answers: []int{1}}
	must(t, graphical(ui, []string{g.dir}, suggested, execute))
	img, err := snapshot(g.root)
	must(t, err)
	if !absent(img) || g.content(manager) != updated || len(ui.notices) != 1 {
		t.Fatal("leftovers remain or the settings changed", ui.notices)
	}
	must(t, change(g.root, "remove", p, id, nil))

	// A later installer for the next build repairs the mod in one step.
	must(t, g.root.WriteFile(manager, []byte(originalSettings), 0644))
	must(t, change(g.root, "install", p, id, nil))
	must(t, g.root.WriteFile(manager, []byte(updated), 0644))
	old := plainSettings
	plainSettings = func(b []byte) bool { return string(b) == updated || old(b) }
	game["GameAssembly.dll"] = digest([]byte("next build"))
	register = func([]byte) ([]byte, error) { return []byte(changedSettings), nil }
	p, packageID = testPayload("second")
	ui = &fakeUI{answers: []int{1}}
	must(t, graphical(ui, []string{g.dir}, suggested, execute))
	g.state(true)
	if g.content(plugins+names[1]) != "second "+names[1] {
		t.Fatal("the new version is not installed")
	}
}

// Another mod changes its own part of the settings file, before or after ours.
func TestOtherModInSettings(t *testing.T) {
	const theirs = " with far details"
	g := newInstall(t)
	p, id := testPayload("first")
	packageID = id
	execute := func(action, dir string) error { return change(g.root, action, p, packageID, nil) }
	run := func(notices int, answers ...int) *fakeUI {
		t.Helper()
		ui := &fakeUI{answers: answers}
		must(t, graphical(ui, []string{g.dir}, suggested, execute))
		if len(ui.notices) != notices || len(ui.answers) != 0 {
			t.Fatal(ui.notices, ui.answers)
		}
		return ui
	}
	// Theirs first: both stay, and the removal leaves theirs.
	must(t, g.root.WriteFile(manager, []byte(originalSettings+theirs), 0644))
	run(1, 1)
	if g.content(manager) != changedSettings+theirs || g.content(choice) != "1" {
		t.Fatal(g.content(manager))
	}
	// They are taken away while ours stays.
	must(t, g.root.WriteFile(manager, []byte(changedSettings), 0644))
	run(1, 2, 2)
	if g.content(manager) != originalSettings {
		t.Fatal("the old settings of the other mod came back", g.content(manager))
	}
	g.state(false)

	// Ours first, then they replace the whole file. One press repairs it.
	run(1, 1)
	must(t, g.root.WriteFile(choice, []byte("0"), 0644))
	must(t, g.root.WriteFile(manager, []byte(originalSettings+theirs), 0644))
	ui := run(1, 1)
	if g.content(manager) != changedSettings+theirs || g.content(choice) != "0" || !strings.Contains(ui.text(), "Повернути українську?") {
		t.Fatal(g.content(manager), ui.text())
	}
	g.state(true)
	// Or the player deletes the rest of the mod.
	must(t, g.root.WriteFile(manager, []byte(originalSettings+theirs), 0644))
	run(1, 2)
	if g.content(manager) != originalSettings+theirs {
		t.Fatal(g.content(manager))
	}
	g.state(false)
}

// A repair that stops halfway returns to the files it started from.
func TestInterruptedRepair(t *testing.T) {
	g := newInstall(t)
	first, firstID := testPayload("first")
	second, secondID := testPayload("second")
	for step := range paths {
		must(t, change(g.root, "install", first, firstID, nil))
		must(t, g.root.WriteFile(choice, []byte("0"), 0644))
		must(t, g.root.WriteFile(manager, []byte(originalSettings+" theirs"), 0644))
		before, err := snapshot(g.root)
		must(t, err)
		if change(g.root, "install", second, secondID, failAt(step)) == nil {
			t.Fatal("missed a failed repair")
		}
		// The same stop without a rollback, as after a power cut.
		after, err := plan(before, "install", second, secondID)
		must(t, err)
		tx := transaction{Before: before, After: after}
		raw, err := json.Marshal(tx)
		must(t, err)
		must(t, g.root.WriteFile(journal, raw, 0600))
		if apply(g.root, tx, false, failAt(step)) == nil {
			t.Fatal("not interrupted")
		}
		must(t, change(g.root, "recover", second, secondID, nil))
		now, err := snapshot(g.root)
		must(t, err)
		for _, path := range paths {
			if !same(now[path], before[path]) {
				t.Fatal("not restored", step, path)
			}
		}
		must(t, change(g.root, "remove", second, secondID, nil))
		must(t, g.root.WriteFile(manager, []byte(originalSettings), 0644))
	}
}

func TestReplaceUnknownVersion(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("newer")
	must(t, change(g.root, "install", p, id, nil))
	p, packageID = testPayload("this")
	ui := &fakeUI{answers: []int{2, 2, 1}}
	must(t, graphical(ui, []string{g.dir}, suggested, func(action, dir string) error {
		return change(g.root, action, p, packageID, nil)
	}))
	g.state(true)
	if g.content(plugins+names[1]) != "this "+names[1] || len(ui.notices) != 2 {
		t.Fatal(ui.notices)
	}
}

// The other files of the game changed, but the settings are still ours.
func TestRemoveFromChangedBuild(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("first")
	packageID = id
	must(t, change(g.root, "install", p, id, nil))
	must(t, g.root.WriteFile("GameAssembly.dll", []byte("next build"), 0644))
	ui := &fakeUI{answers: []int{2, 2}}
	must(t, graphical(ui, []string{g.dir}, suggested, func(action, dir string) error {
		return change(g.root, action, p, id, nil)
	}))
	g.state(false)
	if len(ui.notices) != 1 || !strings.Contains(ui.notices[0], "видалено") {
		t.Fatal(ui.notices)
	}
}

// The programs tell the build apart from a game that another mod changed.
func TestAnotherMod(t *testing.T) {
	const resources = data + "resources.assets"
	execute := func(string, string) error { t.Fatal("unexpected write"); return nil }
	for _, tc := range []struct {
		files   []string
		another bool
	}{{[]string{resources}, true}, {[]string{manager}, true}, {[]string{resources, manager}, true},
		{[]string{"UnityPlayer.dll"}, false}, {[]string{resources, "UnityPlayer.dll"}, false}, {[]string{manager, "GameAssembly.dll"}, false}} {
		g := newInstall(t)
		for _, path := range tc.files {
			must(t, g.root.WriteFile(path, []byte("changed"), 0644))
		}
		action, issue := suggested(g.dir)
		if action != "" || !errors.Is(issue, errBuild) || errors.Is(issue, errAnother) != tc.another {
			t.Fatal(tc.files, action, issue)
		}
		ui := &fakeUI{answers: []int{0}}
		must(t, graphical(ui, []string{g.dir}, suggested, execute))
		if strings.Contains(ui.text(), "інший мод") != tc.another {
			t.Fatal(tc.files, ui.text())
		}
	}
}

// The announced changes are exactly the ones an installation makes.
func TestAnnouncedChanges(t *testing.T) {
	g := newInstall(t)
	p, id := testPayload("first")
	before, err := snapshot(g.root)
	must(t, err)
	must(t, change(g.root, "install", p, id, nil))
	after, err := snapshot(g.root)
	must(t, err)
	for _, path := range paths {
		if path != manager && (before[path] != nil || after[path] == nil) {
			t.Fatal("not an added file", path)
		}
	}
	if same(before[manager], after[manager]) || !same(before[manager], after[backup]) {
		t.Fatal("the copy of the changed file is missing")
	}
	d := screen("install", nil, g.dir)
	if !strings.Contains(d.detail, manager) || strings.Contains(d.text, filepath.Base(manager)) || !strings.Contains(d.text, "один файл гри") {
		t.Fatal(d)
	}
	for _, action := range []string{"install", "update", "remove", "recover"} {
		if working[action] == "" {
			t.Fatal("no name for the work", action)
		}
	}
}

func TestReport(t *testing.T) {
	g := newInstall(t)
	_, packageID = testPayload("first")
	home := filepath.Join(t.TempDir(), "player")
	t.Setenv("HOME", home)
	t.Setenv("USERPROFILE", home)
	must(t, g.root.WriteFile("winhttp.dll", nil, 0644))
	text := report(g.dir, errors.New("cannot open "+filepath.Join(home, "game")))
	for _, want := range []string{packageID, "Installed: false", "winhttp.dll", manager, filepath.Join("~", "game")} {
		if !strings.Contains(text, want) {
			t.Fatalf("no %q in\n%s", want, text)
		}
	}
	if strings.Contains(text, home) {
		t.Fatal("the report names the home folder")
	}
	if !strings.Contains(screen("install", nil, g.dir).text, "winhttp.dll") {
		t.Fatal("no warning about a mod loader")
	}
	old := writeReport
	t.Cleanup(func() { writeReport = old })
	saved := ""
	writeReport = func(text string) (string, error) { saved = text; return "report.txt", nil }
	ui := &fakeUI{answers: []int{2, 0}}
	must(t, graphical(ui, []string{t.TempDir()}, suggested, nil))
	if !strings.Contains(saved, errNoGame.Error()) || len(ui.notices) != 1 {
		t.Fatal(saved, ui.notices)
	}
}

func TestRecoverInterruptedCleanup(t *testing.T) {
	for _, mode := range []string{"desktop", "terminal"} {
		t.Run(mode, func(t *testing.T) {
			g := newInstall(t)
			p, id := testPayload("installed")
			packageID = id
			must(t, change(g.root, "install", p, id, nil))
			must(t, g.root.WriteFile(manager, []byte(originalSettings), 0644))
			before, err := snapshot(g.root)
			must(t, err)
			tx := transaction{Before: before, After: image{manager: before[manager]}, Detached: true}
			raw, err := json.Marshal(tx)
			must(t, err)
			must(t, g.root.WriteFile(journal, raw, 0600))
			must(t, g.root.Remove(receipt))
			calls := 0
			execute := func(action, dir string) error {
				calls++
				if action != "recover" || dir != g.dir {
					t.Fatal("unexpected automatic operation", action)
				}
				return change(g.root, action, p, id, nil)
			}
			if mode == "desktop" {
				ui := &fakeUI{answers: []int{1, 0}}
				must(t, graphical(ui, []string{g.dir}, suggested, execute))
				if len(ui.answers) != 0 {
					t.Fatal("no retry offered")
				}
			} else {
				prompts := 0
				must(t, guide([]string{g.dir}, func(string) string {
					prompts++
					if prompts == 1 {
						return "y"
					}
					return ""
				}, execute))
				if prompts != 2 {
					t.Fatal("no retry offered")
				}
			}
			img, err := snapshot(g.root)
			must(t, err)
			if calls != 1 || !leftovers(img) {
				t.Fatal("recovery did not preserve the verified files")
			}
			must(t, change(g.root, "remove", p, id, nil))
			g.state(false)
		})
	}
}

func TestReportFile(t *testing.T) {
	path, err := writeReport("text")
	must(t, err)
	defer os.Remove(path)
	b, err := os.ReadFile(path)
	must(t, err)
	if string(b) != "text" {
		t.Fatal(string(b))
	}
}
