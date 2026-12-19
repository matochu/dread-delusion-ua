package main

import (
	"os/exec"
	"slices"
	"testing"
	"time"
)

func TestDesktopButtons(t *testing.T) {
	for _, tc := range []struct {
		kde        bool
		out        string
		code, want int
	}{
		{true, "", 0, 1}, {true, "", 1, 2}, {true, "", 2, 0},
		{false, "", 0, 1}, {false, another, 1, 2}, {false, "", 1, 0},
	} {
		ui := linuxUI{kde: tc.kde, call: func(args ...string) (string, int, error) {
			for _, label := range []string{"Встановити", another, shut} {
				if !slices.Contains(args, label) {
					t.Fatal(args)
				}
			}
			if slices.Contains(args, "--default-cancel") == tc.kde {
				t.Fatal("wrong default button", args)
			}
			return tc.out, tc.code, nil
		}}
		d := dialog{text: "Game", primary: "Встановити", secondary: another, dismiss: shut, closing: true}
		if got, err := ui.prompt(d); err != nil || got != tc.want {
			t.Fatal(tc, got, err)
		}
	}
}

func TestDesktopFolder(t *testing.T) {
	for _, kde := range []bool{true, false} {
		ui := linuxUI{kde: kde, call: func(args ...string) (string, int, error) {
			if !slices.Contains(args, "/steam/common") && !slices.Contains(args, "/steam/common/") {
				t.Fatal("no start folder", args)
			}
			return "/steam/common/game", 0, nil
		}}
		if path, err := ui.folder("/steam/common"); err != nil || path != "/steam/common/game" {
			t.Fatal(path, err)
		}
	}
}

// The window waits for its input, so it must end only when it is closed.
func TestDesktopBackground(t *testing.T) {
	cmd := exec.Command("cat")
	done := background(cmd)
	time.Sleep(50 * time.Millisecond)
	if cmd.ProcessState != nil {
		t.Fatal("the window closed itself")
	}
	done()
	if cmd.ProcessState == nil {
		t.Fatal("the window is still open")
	}
	background(exec.Command("/no/such/program"))()
}
