package main

import (
	"errors"
	"fmt"
	raster "image"
	"image/color"
	"image/png"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"syscall"
	"testing"
	"time"
	"unsafe"
)

var gdi = syscall.NewLazyDLL("gdi32.dll")

const sampleFolder = `C:\Program Files (x86)\Steam\steamapps\common\Dread Delusion\windows_content`

func waitWindow(title string) uintptr {
	for range 100 {
		hwnd, _, _ := user32.NewProc("FindWindowW").Call(0, uintptr(unsafe.Pointer(wide(title))))
		visible, _, _ := user32.NewProc("IsWindowVisible").Call(hwnd)
		if hwnd != 0 && visible != 0 {
			return hwnd
		}
		time.Sleep(50 * time.Millisecond)
	}
	return 0
}

// capture saves a window as a picture when UA_SHOTS names a folder.
func capture(t *testing.T, hwnd uintptr, name string) {
	dir := os.Getenv("UA_SHOTS")
	if dir == "" {
		return
	}
	time.Sleep(700 * time.Millisecond) // The window fades in.
	var box struct{ left, top, right, bottom int32 }
	user32.NewProc("GetWindowRect").Call(hwnd, uintptr(unsafe.Pointer(&box)))
	w, h := int(box.right-box.left), int(box.bottom-box.top)
	if w <= 0 || h <= 0 {
		t.Error("empty window", name)
		return
	}
	screen, _, _ := user32.NewProc("GetDC").Call(0)
	defer user32.NewProc("ReleaseDC").Call(0, screen)
	memory, _, _ := gdi.NewProc("CreateCompatibleDC").Call(screen)
	defer gdi.NewProc("DeleteDC").Call(memory)
	bitmap, _, _ := gdi.NewProc("CreateCompatibleBitmap").Call(screen, uintptr(w), uintptr(h))
	defer gdi.NewProc("DeleteObject").Call(bitmap)
	old, _, _ := gdi.NewProc("SelectObject").Call(memory, bitmap)
	user32.NewProc("PrintWindow").Call(hwnd, memory, 2) // PW_RENDERFULLCONTENT
	gdi.NewProc("SelectObject").Call(memory, old)
	// BITMAPINFOHEADER for 32 bits, top row first.
	header := struct {
		size          uint32
		width, height int32
		planes, bits  uint16
		rest          [6]uint32
	}{40, int32(w), int32(-h), 1, 32, [6]uint32{}}
	pixels := make([]byte, w*h*4)
	gdi.NewProc("GetDIBits").Call(memory, bitmap, 0, uintptr(h), uintptr(unsafe.Pointer(&pixels[0])), uintptr(unsafe.Pointer(&header)), 0)
	picture := raster.NewRGBA(raster.Rect(0, 0, w, h))
	for i := 0; i < w*h; i++ {
		picture.Set(i%w, i/w, color.RGBA{pixels[i*4+2], pixels[i*4+1], pixels[i*4], 255})
	}
	f, err := os.Create(filepath.Join(dir, name+".png"))
	must(t, err)
	must(t, png.Encode(f, picture))
	must(t, f.Close())
}

func testUI(t *testing.T) windowsUI {
	ui, err := newWindowsUI()
	must(t, err)
	number, err := os.ReadFile("VERSION")
	must(t, err)
	old := version
	version = strings.TrimSpace(string(number))
	t.Cleanup(func() { version = old })
	return ui
}

// TestWindowsCycle presses the real buttons through a whole installation.
func TestWindowsCycle(t *testing.T) {
	ui := testUI(t)
	g := newInstall(t)
	p, id := testPayload("first")
	packageID = id
	running := true
	execute := func(action, dir string) error {
		if running {
			running = false
			return errRunning
		}
		return change(g.root, action, p, id, nil)
	}
	walk := func(name string, steps ...uintptr) {
		t.Helper()
		ended := make(chan struct{})
		seen := make(chan int, 1)
		go func() {
			last, count := uintptr(0), 0
			for _, button := range steps {
				for hwnd := uintptr(0); ; time.Sleep(20 * time.Millisecond) {
					select {
					case <-ended:
						seen <- count
						return
					default:
					}
					hwnd, _, _ = user32.NewProc("FindWindowW").Call(0, uintptr(unsafe.Pointer(wide(caption()))))
					busy := current.Load()
					if hwnd == 0 || hwnd == last || busy != nil && busy.window.Load() == hwnd {
						continue
					}
					if visible, _, _ := user32.NewProc("IsWindowVisible").Call(hwnd); visible == 0 {
						continue
					}
					last = hwnd
					break
				}
				count++
				capture(t, last, fmt.Sprintf("%s-%d", name, count))
				user32.NewProc("PostMessageW").Call(last, clickButton, button, 0)
			}
			seen <- count
		}()
		err := graphical(ui, []string{g.dir}, suggested, execute)
		close(ended)
		if count := <-seen; err != nil || count != len(steps) {
			t.Fatalf("%d of %d dialogs, error %v", count, len(steps), err)
		}
	}
	// Install, close the game and try again, finish.
	walk("40-install", firstButton, firstButton, dismissButton)
	g.state(true)
	// Remove, go back, close. Then remove, confirm, finish.
	walk("41-back", secondButton, firstButton, secondButton, dismissButton)
	g.state(true)
	walk("42-remove", secondButton, secondButton, dismissButton)
	g.state(false)
}

// press waits for the dialog, captures it and sends a message to it.
func press(t *testing.T, name string, message, value uintptr) chan bool {
	found := make(chan bool, 1)
	go func() {
		hwnd := waitWindow(caption())
		if hwnd != 0 {
			capture(t, hwnd, name)
			user32.NewProc("PostMessageW").Call(hwnd, message, value, 0)
		}
		found <- hwnd != 0
	}()
	return found
}

func TestWindowsDialogs(t *testing.T) {
	ui := testUI(t)
	for i, tc := range []struct {
		name string
		d    dialog
	}{
		{"not-found", dialog{title: "Гру не знайдено", text: missing, primary: choose, dismiss: cancel}},
		{"install", screen("install", nil, sampleFolder)},
		{"update", screen("update", nil, sampleFolder)},
		{"installed", screen("remove", nil, sampleFolder)},
		{"other", screen("remove", errOther, sampleFolder)},
		{"leftovers", screen("remove", errDetached, sampleFolder)},
		{"recover", screen("recover", errPending, sampleFolder)},
		{"unsupported", screen("", fmt.Errorf("%w: UnityPlayer.dll", errBuild), sampleFolder)},
		{"another-mod", screen("", fmt.Errorf("%w: %s", errAnother, manager), sampleFolder)},
		{"unexpected", screen("", errors.New(strings.Repeat("a long technical reason ", 12)), sampleFolder)},
	} {
		for _, want := range []int{0, 1, 2} {
			button := map[int]uintptr{0: dismissButton, 1: firstButton, 2: secondButton}[want]
			if want == 2 && tc.d.secondary == "" {
				continue
			}
			name := fmt.Sprintf("%02d-%s", i+1, tc.name)
			found := press(t, name, clickButton, button)
			got, err := ui.prompt(tc.d)
			if err != nil || got != want || !<-found {
				t.Fatalf("%s: answer %d, want %d, error %v", name, got, want, err)
			}
		}
	}
	for action, d := range success {
		d.dismiss = "Готово"
		found := press(t, "20-done-"+action, clickButton, dismissButton)
		if err := ui.notice(d); err != nil || !<-found {
			t.Fatal(err)
		}
	}
	found := press(t, "21-close", 0x10, 0) // WM_CLOSE
	if got, err := ui.prompt(screen("install", nil, sampleFolder)); err != nil || got != 0 || !<-found {
		t.Fatal("closing a dialog started an operation", got, err)
	}
}

func TestWindowsBusy(t *testing.T) {
	ui := testUI(t)
	for range 2 {
		done := ui.busy(working)
		hwnd := waitWindow(caption())
		if hwnd == 0 {
			t.Fatal("no window during the work")
		}
		capture(t, hwnd, "30-busy")
		user32.NewProc("PostMessageW").Call(hwnd, 0x10, 0, 0) // WM_CLOSE
		time.Sleep(200 * time.Millisecond)
		if open, _, _ := user32.NewProc("IsWindow").Call(hwnd); open == 0 {
			t.Fatal("the player closed the progress window")
		}
		done()
		if open, _, _ := user32.NewProc("IsWindow").Call(hwnd); open != 0 {
			t.Fatal("the window remains after the work")
		}
	}
}

func TestWindowsFolder(t *testing.T) {
	ui := testUI(t)
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	start := t.TempDir()
	for _, tc := range []struct {
		button uintptr
		want   string
	}{{2, ""}, {1, start}} {
		go func() {
			if hwnd := waitWindow("Виберіть теку з Dread Delusion.exe"); hwnd != 0 {
				capture(t, hwnd, "31-folder")
				time.Sleep(500 * time.Millisecond)
				user32.NewProc("PostMessageW").Call(hwnd, 0x111, tc.button, 0) // WM_COMMAND
			}
		}()
		path, err := ui.folder(start)
		must(t, err)
		if filepath.Base(path) != filepath.Base(tc.want) && path != tc.want {
			t.Fatalf("selected %q, want %q", path, tc.want)
		}
	}
}
