// Offline installer for one verified game build. Never ship a Unity settings file.
package main

import (
	"archive/tar"
	"bufio"
	"bytes"
	"crypto/rand"
	"crypto/sha256"
	"encoding/binary"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"maps"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"slices"
	"strings"
)

const (
	data    = "Dread Delusion_Data/"
	plugins = data + "Plugins/x86_64/"
	manager = data + "globalgamemanagers"
	backup  = data + "DelusionUA.original"
	receipt = data + "DelusionUA.install"
	journal = data + "DelusionUA.pending"
	choice  = plugins + "DelusionUA.choice"
	plugin  = "DelusionLanguageProbe"

	executable = "Dread Delusion.exe"
)

// The supported game build. Tests replace these values with a synthetic one.
var (
	stock      = "943fba3f2b88893d44355063b801f17a366244985486549cb893917e41aa0835"
	registered = "e0ec1b0aa4ebf630ce543ec63d9c15a94eb0972f6492370e16d0088b5a55ec9f"
	register   = registerPlugin
)

var game = map[string]string{
	data + "resources.assets": "c05186b4f7402ebc436159309607e1cb4155b868843ba6f1d8443721b7c3f1e3",
	executable:                "0125ac741a7a31eeba0f0c17cb38076f71ec25be72c8f8dca904b04acc304356",
	"UnityPlayer.dll":         "c444a4581d17e56dcc70a69aeac06c0b8335c02386c65877b0d9a59b183b4011",
	"GameAssembly.dll":        "0d8fa5d4e25d58f47799679ca99ca84f588db9d98bc3d5cbcacf9d9305faf0d1",
}
var names = []string{plugin + ".dll", "DelusionMenu.tsv", "AlagardUA.ttf"}
var paths = []string{backup, plugins + names[0], plugins + names[1], plugins + names[2], choice, receipt, manager}
var packageID string // Set at link time. No unverified install from a developer build.
var version = "development"

// Both 0.1.0 private builds installed this payload. Compiler changes may
// change the DLL hash even when only the installer source changed.
const private010 = "568930fc918e5ea0a8d5cc244021b379939d697223c510cb926b3b0e3bdfe675"

// Only these reviewed predecessors can be upgraded into the linked package.
var predecessors = map[string]bool{
	"08516e64a625a657a1c58333a40324eae7d7a67be397f9d4cba16c593ec841fe": true,
	"6d7c428b447979185b9c4f920d9e56fdcbd765cbccaa9683d73c4352baf0fc07": true,
	"4c30ca8a94749fb9a851ea3d30839c6c62c7419e504d320684c25c804cb5f671": true,
	"0e1176a8d1e6f50e7f7296aeec74a90d268c98b9f463463a91eedb7acd5c4ce1": true, // Release 0.1.3.
}

// The states a player can act on. The dialogs explain each of them.
var (
	errNoGame   = errors.New("no Dread Delusion.exe in this folder")
	errBuild    = errors.New("unsupported build or modified game file")
	errLocation = errors.New("use Steam to move the game to a shorter ASCII-only library path, then retry")
	errRunning  = errors.New("close Dread Delusion first")
	errModified = errors.New("unknown manager, backup, choice or modified installation")
	errForeign  = errors.New("refusing to overwrite an existing file")
	errOther    = errors.New("another version installed, this installer can only remove it")
	errPackage  = errors.New("package integrity check failed")
	errPending  = errors.New("pending operation, use recover")
	errJournal  = errors.New("the journal does not belong to this installer")

	// The programs of the game match, only its data differ.
	errAnother = fmt.Errorf("%w: game data changed, perhaps by another mod", errBuild)
)

func canUpgrade(prior, incoming string) bool {
	return prior != incoming && (prior == private010 || predecessors[prior])
}

func digest(b []byte) string { return fmt.Sprintf("%x", sha256.Sum256(b)) }

// The exact stock digest pins all offsets. Object 11 grows by 28 bytes,
// consuming four alignment bytes before object 12. Verify against the
// independently serialized reference before writing anything.
func registerPlugin(src []byte) ([]byte, error) {
	if digest(src) != stock {
		return nil, errors.New("unsupported or modified Unity settings")
	}
	dst := make([]byte, len(src)+28)
	copy(dst, src[:129128])
	binary.BigEndian.PutUint64(dst[24:], uint64(len(dst)))
	binary.LittleEndian.PutUint32(dst[768:], 1320)
	for i := 784; i <= 952; i += 24 {
		binary.LittleEndian.PutUint64(dst[i:], binary.LittleEndian.Uint64(src[i:])+24)
	}
	dst[129124] = 1
	dst[129128] = byte(len(plugin))
	copy(dst[129132:], plugin)
	copy(dst[129156:], src[129128:129260])
	copy(dst[129288:], src[129264:])
	if digest(dst) != registered {
		return nil, errors.New("registration result mismatch")
	}
	return dst, nil
}

func checkBuild(root *os.Root) error {
	var changed error
	for _, path := range slices.Sorted(maps.Keys(game)) {
		want := game[path]
		f, err := root.Open(path)
		if errors.Is(err, os.ErrNotExist) {
			if path == executable {
				return errNoGame
			}
			return fmt.Errorf("%w: missing %s", errBuild, path)
		}
		if err != nil {
			return err
		}
		h := sha256.New()
		_, err = io.Copy(h, f)
		f.Close()
		if err != nil {
			return err
		}
		if fmt.Sprintf("%x", h.Sum(nil)) == want {
			continue
		}
		// Another program file means another build, whatever the data hold.
		if !strings.HasPrefix(path, data) {
			return fmt.Errorf("%w: %s", errBuild, path)
		}
		changed = fmt.Errorf("%w: %s", errAnother, path)
	}
	return changed
}

// The Unity font indexer only accepts narrow ASCII paths. Validate the real
// library path and the supplied spelling before creating any files.
func checkLocation(dir string) error {
	abs, err := filepath.Abs(dir)
	if err != nil {
		return err
	}
	real, err := filepath.EvalSymlinks(abs)
	if err != nil {
		return err
	}
	for _, path := range []string{abs, real} {
		full := filepath.Join(path, plugins, names[0]+".ua-tmp-0123456789abcdef")
		if len(full) >= 258 || strings.IndexFunc(full, func(c rune) bool { return c > 127 }) >= 0 {
			return errLocation
		}
	}
	return nil
}

func stopped() error {
	var cmd *exec.Cmd
	switch runtime.GOOS {
	case "windows":
		cmd = exec.Command(filepath.Join(os.Getenv("SystemRoot"), "System32", "tasklist.exe"), "/FO", "CSV", "/NH")
	case "linux", "darwin":
		cmd = exec.Command("/bin/ps", "-A", "-o", "comm=")
	default:
		return errors.New("unsupported platform")
	}
	quiet(cmd)
	out, err := cmd.Output()
	if err != nil || len(out) == 0 {
		return errors.New("could not check running processes")
	}
	if strings.Contains(strings.ToLower(string(out)), "dread delusion") {
		return errRunning
	}
	return nil
}

type image map[string][]byte
type transaction struct {
	Before, After image
	Detached      bool
}

func read(r *os.Root, path string) ([]byte, error) {
	info, err := r.Lstat(path)
	if errors.Is(err, os.ErrNotExist) {
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	if !info.Mode().IsRegular() || info.Size() > 8<<20 {
		return nil, fmt.Errorf("unsafe file %s", path)
	}
	return r.ReadFile(path)
}

func snapshot(r *os.Root) (image, error) {
	result := image{}
	for _, p := range paths {
		b, err := read(r, p)
		if err != nil {
			return nil, err
		}
		result[p] = b
	}
	return result, nil
}

func same(a, b []byte) bool { return (a == nil) == (b == nil) && bytes.Equal(a, b) }

func manifest(img image) []byte {
	var s string
	for _, name := range names {
		s += digest(img[plugins+name]) + "  " + name + "\n"
	}
	return []byte(s)
}

func validate(img image) (bool, error) {
	if len(img) != len(paths) {
		return false, errors.New("incomplete state")
	}
	for _, p := range paths {
		if _, ok := img[p]; !ok {
			return false, errors.New("unknown state")
		}
	}
	if digest(img[manager]) == stock {
		for _, p := range paths {
			if p != manager && img[p] != nil {
				return false, fmt.Errorf("%w: %s", errForeign, p)
			}
		}
		return false, nil
	}
	if digest(img[manager]) != registered || digest(img[backup]) != stock ||
		!bytes.Equal(img[receipt], manifest(img)) || (string(img[choice]) != "0" && string(img[choice]) != "1") {
		return false, errModified
	}
	for _, n := range names {
		if len(img[plugins+n]) == 0 {
			return false, errors.New("missing plugin file")
		}
	}
	return true, nil
}

// Steam replaced the settings file, by a repair or a game update, and left the
// files of the mod. They belong to the mod when the receipt describes them
// exactly. Settings that still name the plugin need a restore, not a cleanup.
func leftovers(img image) bool {
	settings := img[manager]
	if settings == nil || digest(settings) == registered || bytes.Contains(settings, []byte(plugin)) {
		return false
	}
	for _, n := range names {
		if len(img[plugins+n]) == 0 {
			return false
		}
	}
	return img[backup] != nil && bytes.Equal(img[receipt], manifest(img)) &&
		(string(img[choice]) == "0" || string(img[choice]) == "1")
}

// absent reports a game without any file of the mod, whatever its build.
func absent(img image) bool {
	for _, p := range paths {
		if p != manager && img[p] != nil {
			return false
		}
	}
	return img[manager] != nil && !bytes.Contains(img[manager], []byte(plugin)) && digest(img[manager]) != registered
}

func plan(before image, action string, payload image, id string) (image, error) {
	installed, err := validate(before)
	if err != nil {
		return nil, err
	}
	// Any intact version can be removed: validate compared the files with the
	// receipt and the backup with the original settings.
	if installed && action != "remove" {
		prior := digest(before[receipt])
		if action == "install" && canUpgrade(prior, id) {
			return nil, errors.New("another version installed, use update")
		}
		if prior != id && (action != "update" || !canUpgrade(prior, id)) {
			return nil, errOther
		}
	}
	after := image{}
	for _, p := range paths {
		after[p] = before[p]
	}
	switch action {
	case "remove":
		if !installed {
			return after, nil
		}
		for _, p := range paths {
			after[p] = nil
		}
		after[manager] = before[backup]
	case "install", "update":
		if digest(manifest(payload)) != id {
			return nil, errPackage
		}
		if !installed {
			if action == "update" {
				return nil, errors.New("install first")
			}
			after[backup] = before[manager]
			after[manager], err = register(before[manager])
			if err != nil {
				return nil, err
			}
			// Who installs the translation wants to see it. An update and the
			// option in the game keep the choice of the player.
			after[choice] = []byte("1")
		}
		for _, n := range names {
			after[plugins+n] = payload[plugins+n]
		}
		after[receipt] = manifest(after)
	default:
		return nil, errors.New("unknown action")
	}
	_, err = validate(after)
	return after, err
}

// Tests terminate a subprocess here without running deferred cleanup.
var stageEvent = func(path, phase string) {}

func reportStages(w io.Writer, r *os.Root) error {
	for _, dir := range []string{data, plugins} {
		f, err := r.Open(strings.TrimSuffix(dir, "/"))
		if err != nil {
			return err
		}
		entries, err := f.ReadDir(-1)
		f.Close()
		if err != nil {
			return err
		}
		for _, entry := range entries {
			for _, path := range append([]string{journal}, paths[:]...) {
				if strings.HasPrefix(dir+entry.Name(), path+".ua-tmp") {
					fmt.Fprintf(w, "Possible interrupted write, left untouched: %q\n", dir+entry.Name())
				}
			}
		}
	}
	return nil
}

// Tests replace this to act as a filesystem without hard links.
var link = (*os.Root).Link

func replace(r *os.Root, p string, old, next []byte) error {
	current, err := read(r, p)
	if err != nil {
		return err
	}
	if !same(current, old) {
		return fmt.Errorf("changed during operation: %s", p)
	}
	if same(old, next) {
		return nil
	}
	if next == nil {
		return r.Remove(p)
	}
	var nonce [8]byte
	if _, err := rand.Read(nonce[:]); err != nil {
		return err
	}
	tmp := fmt.Sprintf("%s.ua-tmp-%x", p, nonce)
	f, err := r.OpenFile(tmp, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0644)
	if err != nil {
		return err
	}
	defer r.Remove(tmp)
	stageEvent(p, "open")
	_, err = f.Write(next)
	if err == nil {
		err = f.Sync()
		if err == nil {
			stageEvent(p, "sync")
		}
	}
	closeErr := f.Close()
	if err != nil {
		return err
	}
	if closeErr != nil {
		return closeErr
	}
	b, err := r.ReadFile(tmp)
	if err != nil || !same(b, next) {
		return errors.New("temporary file verification failed")
	}
	// Do not replace a newly appeared file between staging and committing.
	if old == nil {
		err = link(r, tmp, p)
		if err == nil {
			stageEvent(p, "link")
			return nil
		}
		// exFAT has no hard links. Check again that the name is free.
		if _, missing := r.Lstat(p); !errors.Is(missing, os.ErrNotExist) {
			return err
		}
		if err = r.Rename(tmp, p); err == nil {
			stageEvent(p, "rename")
		}
		return err
	}
	current, err = read(r, p)
	if err != nil || !same(current, old) {
		return fmt.Errorf("changed while staging: %s", p)
	}
	err = r.Rename(tmp, p)
	if err == nil {
		stageEvent(p, "rename")
	}
	return err
}

func apply(r *os.Root, tx transaction, rollback bool, hook func(int) error) error {
	now, err := snapshot(r)
	if err != nil {
		return err
	}
	for _, p := range paths {
		if !same(now[p], tx.Before[p]) && !same(now[p], tx.After[p]) {
			return fmt.Errorf("unrecognized change: %s", p)
		}
	}
	want := tx.After
	if rollback {
		want = tx.Before
	}
	for i := range paths {
		j := i
		if digest(want[manager]) == stock {
			j = len(paths) - 1 - i
		}
		p := paths[j]
		if hook != nil {
			if err := hook(i); err != nil {
				return err
			}
		}
		if err := replace(r, p, now[p], want[p]); err != nil {
			return err
		}
	}
	final, err := snapshot(r)
	if err != nil {
		return err
	}
	for _, p := range paths {
		if !same(final[p], want[p]) {
			return fmt.Errorf("verification failed: %s", p)
		}
	}
	return nil
}

func transition(tx transaction, id string) (string, error) {
	old, err := validate(tx.Before)
	if err != nil {
		return "", err
	}
	next, err := validate(tx.After)
	if err != nil {
		return "", err
	}
	action := "install"
	if old && next {
		action = "update"
	} else if old {
		action = "remove"
	}
	if (!old && !next) || same(tx.Before[receipt], tx.After[receipt]) {
		return "", errors.New("invalid journal transition")
	}
	expected, err := plan(tx.Before, action, tx.After, id)
	if err != nil {
		return "", err
	}
	if action == "install" {
		// Installers up to 0.1.4 started with Ukrainian off and can hold the
		// same package. The state above accepts only a valid choice.
		expected[choice] = tx.After[choice]
	}
	for _, path := range paths {
		if !same(expected[path], tx.After[path]) {
			return "", errors.New("journal does not match package operation")
		}
	}
	return action, nil
}

func change(r *os.Root, action string, payload image, id string, hook func(int) error) error {
	for _, d := range []string{"Dread Delusion_Data", data + "Plugins", data + "Plugins/x86_64"} {
		info, err := r.Lstat(d)
		if err != nil || !info.IsDir() {
			return fmt.Errorf("missing or linked folder %s", d)
		}
	}
	if action == "recover" {
		info, err := r.Lstat(journal)
		if err != nil || !info.Mode().IsRegular() || info.Size() > 32<<20 {
			return errors.New("no valid pending operation")
		}
		raw, err := r.ReadFile(journal)
		if err != nil {
			return err
		}
		var tx transaction
		if err := json.Unmarshal(raw, &tx); err != nil {
			return fmt.Errorf("%w: %w", errJournal, err)
		}
		rollback := true
		if tx.Detached {
			if len(tx.Before) != len(paths) || len(tx.After) != 1 ||
				!leftovers(tx.Before) || !same(tx.Before[manager], tx.After[manager]) {
				return errors.New("unverified cleanup journal")
			}
			for _, p := range paths {
				if p != manager && tx.After[p] != nil {
					return errors.New("unexpected cleanup payload")
				}
			}
		} else {
			op, err := transition(tx, id)
			if err != nil {
				return fmt.Errorf("%w: %w", errJournal, err)
			}
			if op != "install" && checkBuild(r) != nil {
				if op != "remove" {
					return errors.New("game changed during upgrade, keep the journal and backup and request help")
				}
				rollback = false // Finish verified removal without reactivating the plugin.
			}
		}
		if err := apply(r, tx, rollback, nil); err != nil {
			return err
		}
		return r.Remove(journal)
	}
	if _, err := r.Lstat(journal); !errors.Is(err, os.ErrNotExist) {
		return errPending
	}
	before, err := snapshot(r)
	if err != nil {
		return err
	}
	if action == "remove" && absent(before) {
		return nil
	}
	cleanup := action == "remove" && leftovers(before)
	var after image
	if cleanup {
		after = image{manager: before[manager]}
	} else {
		after, err = plan(before, action, payload, id)
	}
	if err != nil {
		return err
	}
	if same(before[manager], after[manager]) && same(before[receipt], after[receipt]) {
		return nil
	}
	tx := transaction{Before: before, After: after, Detached: cleanup}
	raw, err := json.Marshal(tx)
	if err != nil {
		return err
	}
	if err := replace(r, journal, nil, raw); err != nil {
		return err
	}
	if err := apply(r, tx, false, hook); err != nil {
		if digest(tx.Before[manager]) == registered && checkBuild(r) != nil {
			return fmt.Errorf("%w, game build changed, journal retained for recovery", err)
		}
		if back := apply(r, tx, true, nil); back != nil {
			return fmt.Errorf("%w, recovery required: %v", err, back)
		}
		return errors.Join(err, r.Remove(journal))
	}
	return r.Remove(journal)
}

var embedded []byte

// Decode only the expected files into memory. The linked ID is independent
// of the embedded data and covers all three contents in installation order.
func unpack(raw []byte, id string) (image, error) {
	out := image{}
	r := tar.NewReader(bytes.NewReader(raw))
	for _, name := range names {
		h, err := r.Next()
		if err != nil || h.Name != "payload/"+name || h.Typeflag != tar.TypeReg || h.Size <= 0 || h.Size > 8<<20 {
			return nil, errors.New("invalid embedded file: " + name)
		}
		b, err := io.ReadAll(r)
		if err != nil {
			return nil, err
		}
		out[plugins+name] = b
	}
	if _, err := r.Next(); err != io.EOF || digest(manifest(out)) != id {
		return nil, fmt.Errorf("embedded files: %w", errPackage)
	}
	return out, nil
}

func run(action, dir string) error {
	if action == "install" || action == "update" {
		if err := checkLocation(dir); err != nil {
			return err
		}
	}
	r, err := os.OpenRoot(dir)
	if err != nil {
		return err
	}
	defer r.Close()
	buildErr := checkBuild(r)
	if buildErr != nil && action != "status" && action != "remove" && action != "recover" {
		return buildErr
	}
	if action == "status" {
		_, err := inspect(os.Stdout, r, buildErr)
		return err
	}
	if err := stopped(); err != nil {
		return err
	}
	payload := image{}
	if action == "install" || action == "update" {
		payload, err = unpack(embedded, packageID)
		if err != nil {
			return err
		}
	}
	return change(r, action, payload, packageID, nil)
}

func main() {
	args := os.Args[1:]
	if len(args) == 1 && args[0] == "verify" {
		img, err := unpack(embedded, packageID)
		if err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
		fmt.Print(string(manifest(img)))
		return
	}
	if len(args) == 0 {
		runtime.LockOSThread()
		if ui := nativeDesktop(); ui != nil {
			if err := graphical(ui, discover(steamRoots()), suggested, run); err != nil {
				fmt.Fprintln(os.Stderr, err)
				os.Exit(1)
			}
			return
		}
		runtime.UnlockOSThread()
	}
	if len(args) == 1 && args[0] == "--cli" {
		args = nil
	}
	input := bufio.NewReader(os.Stdin)
	ask := func(prompt string) string {
		fmt.Print(prompt)
		s, err := input.ReadString('\n')
		if err != nil {
			return ""
		}
		return strings.Trim(strings.TrimSpace(s), "\"")
	}
	if len(args) == 0 {
		err := guide(discover(steamRoots()), ask, run)
		if err != nil {
			fmt.Fprintln(os.Stderr, err)
		}
		ask("Press Enter to exit.")
		if err != nil {
			os.Exit(1)
		}
		return
	}
	if len(args) != 2 || args[1] == "" {
		fmt.Fprintln(os.Stderr, "Usage: DelusionUA status|install|update|remove|recover GAME_FOLDER")
		os.Exit(2)
	}
	if err := run(args[0], gameFolder(args[1])); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	fmt.Println("Verified.")
}
