package main

import (
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
)

type linuxUI struct {
	kde  bool
	call func(...string) (string, int, error)
}

func nativeDesktop() desktop {
	if os.Getenv("DISPLAY") == "" && os.Getenv("WAYLAND_DISPLAY") == "" {
		return nil
	}
	for _, path := range []string{"/usr/bin/kdialog", "/usr/bin/zenity"} {
		if f, err := os.Stat(path); err == nil && f.Mode().IsRegular() && f.Mode()&0111 != 0 {
			return linuxUI{filepath.Base(path) == "kdialog", func(args ...string) (string, int, error) {
				out, err := exec.Command(path, append([]string{"--title", caption()}, args...)...).Output()
				var exit *exec.ExitError
				if errors.As(err, &exit) && (exit.ExitCode() == 1 || exit.ExitCode() == 2) {
					return strings.TrimSuffix(string(out), "\n"), exit.ExitCode(), nil
				}
				return strings.TrimSuffix(string(out), "\n"), 0, err
			}}
		}
	}
	return nil
}

func (ui linuxUI) prompt(text, primary, secondary string) (int, error) {
	const cancel = "Скасувати"
	var args []string
	switch {
	case ui.kde && secondary != "":
		args = []string{"--yesnocancel", text, "--yes-label", primary, "--no-label", secondary, "--cancel-label", cancel}
	case ui.kde:
		args = []string{"--yesno", text, "--yes-label", primary, "--no-label", cancel}
	default:
		args = []string{"--question", "--no-markup", "--width=450", "--text", text, "--ok-label", primary, "--cancel-label", cancel}
		if secondary != "" {
			args = append(args, "--extra-button", secondary)
		}
	}
	out, code, err := ui.call(args...)
	if err != nil {
		return 0, err
	}
	if secondary != "" && ((ui.kde && code == 1) || (!ui.kde && out == secondary)) {
		return 2, nil
	}
	if code == 0 && out == "" {
		return 1, nil
	}
	return 0, nil
}

func (ui linuxUI) folder() (string, error) {
	args := []string{"--file-selection", "--directory"}
	if ui.kde {
		args = []string{"--getexistingdirectory"}
	}
	out, code, err := ui.call(args...)
	if err != nil || code != 0 || !filepath.IsAbs(out) {
		return "", err
	}
	return out, nil
}

func (ui linuxUI) notice(text string, failed bool) error {
	args := []string{"--info", "--no-markup", "--text", text}
	if ui.kde {
		args = []string{"--msgbox", text}
	}
	if failed {
		args[0] = "--error"
	}
	_, _, err := ui.call(args...)
	return err
}
