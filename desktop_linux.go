package main

import (
	"errors"
	"fmt"
	"html"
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

// rich formats a dialog for Qt, which reads HTML, or for GTK, which reads Pango
// markup. Every text is escaped, so a path cannot change the format.
func (ui linuxUI) rich(d dialog) string {
	var b strings.Builder
	place, reason := html.EscapeString(d.place()), ""
	if d.label != "" {
		place = html.EscapeString(d.label) + "\n" + place
	}
	if d.problem != nil {
		reason = html.EscapeString(technical + " для звіту: " + d.reason())
	}
	// The small lines keep the colour of the text: no fixed grey is readable
	// on both the light and the dark theme.
	if !ui.kde {
		fmt.Fprintf(&b, "<big><b>%s</b></big>", html.EscapeString(d.title))
		if d.folder != "" {
			fmt.Fprintf(&b, "\n<small>%s</small>", place)
		}
		fmt.Fprintf(&b, "\n\n%s", html.EscapeString(d.text))
		if reason != "" {
			fmt.Fprintf(&b, "\n\n<small>%s</small>", reason)
		}
		return b.String()
	}
	lines := func(s string) string { return strings.ReplaceAll(s, "\n", "<br>") }
	// KDialog has no width option. The table keeps all windows alike.
	fmt.Fprintf(&b, `<html><table width="460"><tr><td><h3 style="margin-bottom:2px">%s</h3>`, html.EscapeString(d.title))
	if d.folder != "" {
		fmt.Fprintf(&b, `<p style="margin-top:0"><small>%s</small></p>`, lines(place))
	}
	for _, part := range strings.Split(d.text, "\n\n") {
		fmt.Fprintf(&b, "<p>%s</p>", lines(html.EscapeString(part)))
	}
	if reason != "" {
		fmt.Fprintf(&b, `<p><small>%s</small></p>`, reason)
	}
	// KDialog turns a backslash with a letter into a control character.
	return strings.ReplaceAll(b.String()+"</td></tr></table></html>", `\`, "&#92;")
}

func (ui linuxUI) prompt(d dialog) (int, error) {
	var args []string
	kind := "--"
	if d.warning {
		kind = "--warning"
	}
	switch {
	case ui.kde && d.secondary != "":
		args = []string{kind + "yesnocancel", ui.rich(d), "--yes-label", d.primary, "--no-label", d.secondary, "--cancel-label", d.dismiss}
	case ui.kde:
		args = []string{kind + "yesno", ui.rich(d), "--yes-label", d.primary, "--no-label", d.dismiss}
	default:
		args = []string{"--question", "--width=460", "--text", ui.rich(d), "--ok-label", d.primary, "--cancel-label", d.dismiss}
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

func (ui linuxUI) notice(d dialog) error {
	args := []string{"--info", "--width=460", "--text", ui.rich(d), "--ok-label", d.dismiss}
	if ui.kde {
		args = []string{"--msgbox", ui.rich(d), "--ok-label", d.dismiss}
	}
	if d.warning {
		args[0] = map[bool]string{true: "--sorry", false: "--warning"}[ui.kde]
	}
	_, _, err := ui.call(args...)
	return err
}

// KDialog needs D-Bus to close a progress window. Its short notification
// disappears without any help.
func (ui linuxUI) busy(work string) func() {
	text := work + ". " + keepShut
	if ui.kde {
		return ui.start("--passivepopup", text, "5")
	}
	return ui.start("--progress", "--pulsate", "--no-cancel", "--width=450", "--text", text)
}
