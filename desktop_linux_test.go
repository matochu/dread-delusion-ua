package main

import (
	"errors"
	"os/exec"
	"slices"
	"strings"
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
		{false, "", 0, 1}, {false, newFolder, 1, 2}, {false, "", 1, 0},
	} {
		ui := linuxUI{kde: tc.kde, call: func(args ...string) (string, int, error) {
			for _, label := range []string{"Встановити", newFolder, shut} {
				if !slices.Contains(args, label) {
					t.Fatal(args)
				}
			}
			if slices.Contains(args, "--default-cancel") == tc.kde {
				t.Fatal("wrong default button", args)
			}
			return tc.out, tc.code, nil
		}}
		d := dialog{text: "Game", primary: "Встановити", secondary: newFolder, dismiss: shut, closing: true}
		if got, err := ui.prompt(d); err != nil || got != tc.want {
			t.Fatal(tc, got, err)
		}
	}
}

// A path or an error may hold characters of the markup.
func TestDesktopText(t *testing.T) {
	t.Setenv("HOME", "/home/deck")
	d := dialog{title: "A & B", text: "one\n\ntwo", folder: "/home/deck/<b>\\n", problem: errors.New("bad <i>")}
	for _, kde := range []bool{true, false} {
		text := linuxUI{kde: kde}.rich(d)
		for _, want := range []string{"A &amp; B", "~/&lt;b&gt;", "bad &lt;i&gt;"} {
			if !strings.Contains(text, want) {
				t.Fatalf("no %q in %s", want, text)
			}
		}
		// The folder says which game it is, so it comes before the text.
		if title, folder, body, reason := strings.Index(text, "A &amp; B"), strings.Index(text, "~/"), strings.Index(text, "one"), strings.Index(text, "bad"); !(title < folder && folder < body && body < reason) {
			t.Fatal("wrong order", text)
		}
		if kde && strings.Contains(text, `\`) {
			t.Fatal("KDialog would change", text)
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
