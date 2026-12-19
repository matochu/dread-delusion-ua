package main

import (
	"errors"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
)

type linuxUI struct {
	kde  bool
	call func(...string) (string, int, error)
	// start shows a window without waiting and returns a function to close it.
	start func(...string) func()
}

func quiet(*exec.Cmd) {}

func nativeDesktop() desktop {
	if os.Getenv("DISPLAY") == "" && os.Getenv("WAYLAND_DISPLAY") == "" {
		return nil
	}
	for _, path := range []string{"/usr/bin/kdialog", "/usr/bin/zenity"} {
		if f, err := os.Stat(path); err == nil && f.Mode().IsRegular() && f.Mode()&0111 != 0 {
			command := func(args []string) *exec.Cmd {
				return exec.Command(path, append([]string{"--title", caption()}, args...)...)
			}
			return linuxUI{filepath.Base(path) == "kdialog", func(args ...string) (string, int, error) {
				out, err := command(args).Output()
				var exit *exec.ExitError
				if errors.As(err, &exit) && (exit.ExitCode() == 1 || exit.ExitCode() == 2) {
					return strings.TrimSuffix(string(out), "\n"), exit.ExitCode(), nil
				}
				return strings.TrimSuffix(string(out), "\n"), 0, err
			}, func(args ...string) func() { return background(command(args)) }}
		}
	}
	return nil
}

// background runs a window that only informs, so its failure is not an error.
// Zenity reads progress from its input and must not see the end of it.
func background(cmd *exec.Cmd) func() {
	r, w := io.Pipe()
	cmd.Stdin = r
	if cmd.Start() != nil {
		return func() {}
	}
	return func() {
		_ = cmd.Process.Kill()
		w.Close()
		_ = cmd.Wait()
	}
}

func (ui linuxUI) prompt(d dialog) (int, error) {
	var args []string
	switch {
	case ui.kde && d.secondary != "":
		args = []string{"--yesnocancel", d.text, "--yes-label", d.primary, "--no-label", d.secondary, "--cancel-label", d.dismiss}
	case ui.kde:
		args = []string{"--yesno", d.text, "--yes-label", d.primary, "--no-label", d.dismiss}
	default:
		args = []string{"--question", "--no-markup", "--width=450", "--text", d.text, "--ok-label", d.primary, "--cancel-label", d.dismiss}
		if d.secondary != "" {
			args = append(args, "--extra-button", d.secondary)
		}
		if d.closing {
			args = append(args, "--default-cancel")
		}
	}
	out, code, err := ui.call(args...)
	if err != nil {
		return 0, err
	}
	if d.secondary != "" && ((ui.kde && code == 1) || (!ui.kde && out == d.secondary)) {
		return 2, nil
	}
	if code == 0 && out == "" {
		return 1, nil
	}
	return 0, nil
}

func (ui linuxUI) folder(start string) (string, error) {
	args := []string{"--file-selection", "--directory"}
	if ui.kde {
		args = []string{"--getexistingdirectory"}
		if start != "" {
			args = append(args, start)
		}
	} else if start != "" {
		args = append(args, "--filename", start+"/")
	}
	out, code, err := ui.call(args...)
	if err != nil || code != 0 || !filepath.IsAbs(out) {
		return "", err
	}
	return out, nil
}

func (ui linuxUI) notice(text string) error {
	args := []string{"--info", "--no-markup", "--width=450", "--text", text}
	if ui.kde {
		args = []string{"--msgbox", text}
	}
	_, _, err := ui.call(args...)
	return err
}

// KDialog needs D-Bus to close a progress window. Its short notification
// disappears without any help.
func (ui linuxUI) busy(text string) func() {
	if ui.kde {
		return ui.start("--passivepopup", text, "5")
	}
	return ui.start("--progress", "--pulsate", "--no-cancel", "--width=450", "--text", text)
}
