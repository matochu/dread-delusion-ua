package main

import (
	"errors"
	"testing"
)

type fakeUI struct {
	answers []int
	path    string
	success bool
}

func (ui *fakeUI) prompt(text, primary, secondary string) (int, error) {
	if len(ui.answers) == 0 || text == "" || primary == "" {
		return 0, errors.New("unexpected dialog")
	}
	answer := ui.answers[0]
	ui.answers = ui.answers[1:]
	return answer, nil
}
func (ui *fakeUI) folder() (string, error) { return ui.path, nil }
func (ui *fakeUI) notice(text string, failed bool) error {
	ui.success = !failed && text != ""
	return nil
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
	check := func(games []string, confirmed bool, answers ...int) {
		t.Helper()
		ui := &fakeUI{answers: answers, path: g.dir}
		before := calls
		must(t, graphical(ui, games, suggested, execute))
		if ui.success != confirmed || (calls != before) != confirmed || len(ui.answers) != 0 {
			t.Fatal(ui, calls, before)
		}
	}
	check(nil, false, 0)
	check([]string{"other", g.dir}, true, 2, 1, 1)
	g.state(true)
	predecessors[id] = true
	payload, packageID = testPayload("second")
	check([]string{g.dir}, true, 2, 1)
	g.state(true)
	check(nil, false, 1, 0)
	g.state(true)
	check(nil, true, 1, 1)
	g.state(false)
	must(t, g.root.WriteFile(journal, []byte("damaged"), 0600))
	check(nil, false, 0)
	ui := &fakeUI{answers: []int{1}, path: g.dir}
	if graphical(ui, nil, suggested, execute) == nil || ui.success || calls != 4 {
		t.Fatal("expected recovery to reject the damaged journal")
	}
}

func TestGraphicalGuards(t *testing.T) {
	execute := func(string, string) error { t.Fatal("unexpected write"); return nil }
	bad := func(string) (string, error) { return "", errors.New("unknown game") }
	must(t, graphical(&fakeUI{answers: []int{0}}, []string{"unknown"}, bad, execute))
	must(t, graphical(&fakeUI{}, nil, bad, execute))
	ui := &fakeUI{answers: []int{1}}
	scan := func(string) (string, error) { return "install", nil }
	if graphical(ui, []string{"game"}, scan, func(string, string) error { return nil }) == nil || ui.success {
		t.Fatal("reported success without a verified change")
	}
}
