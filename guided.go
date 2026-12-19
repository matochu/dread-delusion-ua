package main

import (
	"errors"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"text/scanner"
)

func steamRoots() []string {
	var roots []string
	if runtime.GOOS == "windows" {
		if sys := os.Getenv("SystemRoot"); filepath.IsAbs(sys) {
			cmd := exec.Command(filepath.Join(sys, "System32", "reg.exe"), "query", "HKCU\\Software\\Valve\\Steam", "/v", "SteamPath")
			quiet(cmd)
			out, err := cmd.Output()
			if err == nil {
				for _, line := range strings.Split(string(out), "\n") {
					if name, value, ok := strings.Cut(line, "REG_SZ"); ok && strings.EqualFold(strings.TrimSpace(name), "SteamPath") {
						roots = append(roots, strings.TrimSpace(value))
					}
				}
			}
		}
		for _, key := range []string{"ProgramFiles(x86)", "ProgramFiles"} {
			roots = append(roots, filepath.Join(os.Getenv(key), "Steam"))
		}
	} else if home, err := os.UserHomeDir(); err == nil {
		for _, path := range []string{".steam/steam", ".local/share/Steam", ".steam/root", ".var/app/com.valvesoftware.Steam/.local/share/Steam"} {
			roots = append(roots, filepath.Join(home, path))
		}
	}
	return roots
}

// Read only quoted scalar fields at the requested depth in Steam KeyValues.
// Unsupported formats fall back to manual selection. Never follow directives.
func steamFields(path, root, key string, depth int) []string {
	f, err := os.Open(path)
	if err != nil {
		return nil
	}
	defer f.Close()
	info, err := f.Stat()
	if err != nil || !info.Mode().IsRegular() || info.Size() > 2<<20 {
		return nil
	}
	var s scanner.Scanner
	s.Init(io.LimitReader(f, 2<<20))
	s.Mode = scanner.ScanStrings | scanner.ScanComments | scanner.SkipComments
	s.Error = func(*scanner.Scanner, string) {}
	if s.Scan() != scanner.String || !strings.EqualFold(s.TokenText(), "\""+root+"\"") || s.Scan() != '{' {
		return nil
	}
	var values []string
	for level := 1; level > 0; {
		switch s.Scan() {
		case '}':
			level--
		case scanner.String:
			name := s.TokenText()
			switch s.Scan() {
			case '{':
				level++
			case scanner.String:
				if level == depth && strings.EqualFold(name, "\""+key+"\"") {
					value, err := strconv.Unquote(s.TokenText())
					if err != nil || strings.IndexFunc(value, func(r rune) bool { return r < 32 || r == 127 }) >= 0 {
						return nil
					}
					values = append(values, value)
				}
			default:
				return nil
			}
		default:
			return nil
		}
	}
	if s.Scan() != scanner.EOF || s.ErrorCount > 0 {
		return nil
	}
	return values
}

func localRoot(path string) bool {
	return filepath.IsAbs(path) && !strings.HasPrefix(filepath.ToSlash(path), "//")
}

func hasGame(dir string) bool {
	info, err := os.Stat(filepath.Join(dir, executable))
	return err == nil && info.Mode().IsRegular()
}

// Steam keeps the Windows files in windows_content. Accept the folder around
// them, so a player can also select the one Steam shows or the library itself.
func gameFolder(dir string) string {
	const steam, content = "Dread Delusion", "windows_content"
	for _, inner := range []string{"", content, steam, filepath.Join(steam, content)} {
		if path := filepath.Join(dir, inner); hasGame(path) {
			return path
		}
	}
	return dir
}

// libraryFolder returns an existing folder to start a manual search from.
func libraryFolder(roots []string) string {
	for _, root := range roots {
		path := filepath.Join(root, "steamapps", "common")
		if info, err := os.Stat(path); localRoot(root) && err == nil && info.IsDir() {
			return path
		}
	}
	return ""
}

// loader names a file that starts another mod loader with the game.
func loader(dir string) string {
	for _, name := range []string{"winhttp.dll", "version.dll"} {
		if _, err := os.Lstat(filepath.Join(dir, name)); err == nil {
			return name
		}
	}
	return ""
}

func discover(roots []string) []string {
	var libraries, games []string
	for _, root := range roots {
		if !localRoot(root) {
			continue
		}
		libraries = append(libraries, root)
		for _, dir := range []string{"steamapps", "config"} {
			libraries = append(libraries, steamFields(filepath.Join(root, dir, "libraryfolders.vdf"), "libraryfolders", "path", 2)...)
		}
	}
	seen := map[string]bool{}
	for _, library := range libraries {
		if !localRoot(library) {
			continue
		}
		apps := filepath.Join(library, "steamapps")
		file := filepath.Join(apps, "appmanifest_1574240.acf")
		ids := steamFields(file, "AppState", "appid", 1)
		dirs := steamFields(file, "AppState", "installdir", 1)
		if len(ids) != 1 || ids[0] != "1574240" || len(dirs) != 1 || !filepath.IsLocal(dirs[0]) || dirs[0] == "." || strings.ContainsAny(dirs[0], "/\\:") {
			continue
		}
		dir, err := filepath.EvalSymlinks(gameFolder(filepath.Join(apps, "common", dirs[0])))
		if err != nil || !localRoot(dir) {
			continue
		}
		key := dir
		if runtime.GOOS == "windows" {
			key = strings.ToLower(key)
		}
		if hasGame(dir) && !seen[key] {
			games = append(games, dir)
			seen[key] = true
		}
	}
	return games
}

func selectGame(games []string, ask func(string) string) string {
	if len(games) == 1 {
		return games[0]
	}
	for i, path := range games {
		fmt.Printf("%d. %s\n", i+1, path)
	}
	answer := ask("Enter a listed number or the full game folder (Enter cancels): ")
	if n, err := strconv.Atoi(answer); err == nil && n > 0 && n <= len(games) {
		return games[n-1]
	}
	if filepath.IsAbs(answer) {
		return gameFolder(answer)
	}
	return ""
}

var errDetached = errors.New("another program replaced globalgamemanagers, the files of the mod remain: install repairs a supported game, remove deletes them")

// Return an available operation separately from the CLI status error.
// A changed build can still allow verified removal or recovery.
func inspect(w io.Writer, r *os.Root, buildErr error) (string, error) {
	fmt.Fprintln(w, "Installer version:", version)
	fmt.Fprintln(w, "Build supported:", buildErr == nil)
	fmt.Fprintln(w, "Incoming package:", packageID)
	if errors.Is(buildErr, errNoGame) {
		return "", buildErr
	}
	if err := reportStages(w, r); err != nil {
		return "", err
	}
	if info, err := r.Lstat(journal); err == nil && info.Mode().IsRegular() {
		return "recover", errPending
	} else if !errors.Is(err, os.ErrNotExist) {
		return "", errors.New("cannot verify pending operation")
	}
	img, err := snapshot(r)
	if err != nil {
		return "", err
	}
	prior := digest(img[receipt])
	if len(img[receipt]) != 0 {
		fmt.Fprintln(w, "Receipt package:", prior)
	}
	if leftovers(img) {
		if buildErr == nil && plainSettings(img[manager]) {
			return "install", errDetached
		}
		return "remove", errDetached
	}
	if absent(img) && !plainSettings(img[manager]) {
		fmt.Fprintln(w, "Installed:", false)
		if buildErr == nil {
			buildErr = fmt.Errorf("%w: %s", errAnother, manager)
		}
		return "", buildErr
	}
	ok, err := validate(img)
	if err != nil {
		return "", err
	}
	fmt.Fprintln(w, "Installed:", ok)
	switch {
	case ok && buildErr != nil:
		return "remove", buildErr
	case ok && prior == packageID:
		return "remove", nil
	case ok && !canUpgrade(prior, packageID):
		return "remove", errOther
	case buildErr != nil:
		return "", buildErr
	case ok:
		return "update", nil
	default:
		return "install", nil
	}
}

func suggested(dir string) (string, error) {
	r, err := os.OpenRoot(dir)
	if err != nil {
		return "", err
	}
	defer r.Close()
	action, err := inspect(os.Stdout, r, checkBuild(r))
	if action == "install" || action == "update" {
		if locationErr := checkLocation(dir); locationErr != nil {
			return "", locationErr
		}
	}
	return action, err
}

// completed checks the state after an operation. A removal succeeds also in a
// game that cannot take the mod again.
func completed(action, next string, issue error) error {
	if action == "remove" && next == "" && (errors.Is(issue, errBuild) || errors.Is(issue, errLocation)) {
		return nil
	}
	if issue != nil {
		return fmt.Errorf("%s completed, follow-up check: %w", action, issue)
	}
	if ((action == "install" || action == "update") && next != "remove") ||
		(action == "remove" && next != "install") ||
		(action == "recover" && next != "install" && next != "remove" && next != "update") {
		return fmt.Errorf("unexpected installation state after %s", action)
	}
	return nil
}

func guide(games []string, ask func(string) string, execute func(string, string) error) error {
	dir := selectGame(games, ask)
	for dir != "" {
		fmt.Printf("Game folder: %q\n", dir)
		action, err := suggested(dir)
		if err != nil {
			fmt.Println(err)
		}
		if action == "" {
			if ask("Type m to choose another folder or Enter to exit: ") != "m" {
				return err
			}
		} else {
			if name := loader(dir); name != "" && action != "remove" {
				fmt.Printf("Found %s of another mod loader. The localization was not tested with it.\n", name)
			}
			if action == "install" {
				fmt.Println("This adds the files of the mod and changes globalgamemanagers, keeping a copy of it. Saves are not touched.")
			}
			confirm := "y"
			if action == "remove" {
				fmt.Println("Removal also deletes your language choice.")
				confirm = "remove"
			}
			answer := ask("Type " + confirm + " to " + action + ", m for another folder, or Enter to exit: ")
			if strings.EqualFold(answer, confirm) {
				if err := execute(action, dir); err != nil {
					return err
				}
				next, err := suggested(dir)
				if action == "recover" && errors.Is(err, errDetached) {
					fmt.Println("Recovery complete. The files of the mod remain.")
					continue
				}
				if err := completed(action, next, err); err != nil {
					return err
				}
				fmt.Println("Verified.")
				return nil
			}
			if answer != "m" {
				return nil
			}
		}
		dir = selectGame(nil, ask)
	}
	return nil
}
