package main

import (
	"slices"
	"testing"
)

func TestDesktopButtons(t *testing.T) {
	for _, tc := range []struct {
		kde        bool
		out        string
		code, want int
	}{
		{true, "", 0, 1}, {true, "", 1, 2}, {true, "", 2, 0},
		{false, "", 0, 1}, {false, "Інша тека", 1, 2}, {false, "", 1, 0},
	} {
		ui := linuxUI{tc.kde, func(args ...string) (string, int, error) {
			if !slices.Contains(args, "Встановити") || !slices.Contains(args, "Інша тека") {
				t.Fatal(args)
			}
			return tc.out, tc.code, nil
		}}
		if got, err := ui.prompt("Game", "Встановити", "Інша тека"); err != nil || got != tc.want {
			t.Fatal(tc, got, err)
		}
	}
}
