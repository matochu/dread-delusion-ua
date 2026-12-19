package main

import (
	"fmt"
	"os/exec"
	"runtime"
	"strings"
	"syscall"
	"unsafe"
)

type windowsUI struct{}

var (
	user32 = syscall.NewLazyDLL("user32.dll")
	gdi    = syscall.NewLazyDLL("gdi32.dll")
	kernel = syscall.NewLazyDLL("kernel32.dll")
	shell  = syscall.NewLazyDLL("shell32.dll")
	ole    = syscall.NewLazyDLL("ole32.dll")
)

func nativeDesktop() desktop {
	// Close only a private console created for an Explorer launch. Hiding its
	// window does not work when Windows Terminal hosts the console.
	var pids [2]uint32
	n, _, _ := kernel.NewProc("GetConsoleProcessList").Call(uintptr(unsafe.Pointer(&pids[0])), 2)
	if n == 1 {
		kernel.NewProc("FreeConsole").Call()
	}
	// Without this call Windows stretches the dialogs on scaled displays.
	user32.NewProc("SetProcessDPIAware").Call()
	return windowsUI{}
}

// quiet stops a console helper from opening its own window.
func quiet(cmd *exec.Cmd) {
	const noWindow = 0x08000000 // CREATE_NO_WINDOW
	cmd.SysProcAttr = &syscall.SysProcAttr{CreationFlags: noWindow}
}

func wide(text string) *uint16 {
	p, _ := syscall.UTF16PtrFromString(strings.ReplaceAll(text, "\x00", ""))
	return p
}

// Standard Win32 DLGTEMPLATE in dialog units. Each child starts on a DWORD
// boundary. The read-only edit control lets a long path or error scroll.
// The first button is the default and takes the focus. A dialog without any
// button shows only its text.
func template(d dialog) []uint16 {
	type button struct {
		x, w, id uint16
		label    string
	}
	var buttons []button
	for _, b := range []button{{12, 104, 1, d.primary}, {122, 104, 3, d.secondary}, {232, 86, 2, d.dismiss}} {
		if b.label != "" {
			buttons = append(buttons, b)
		}
	}
	if last := len(buttons) - 1; d.closing && last > 0 {
		buttons = append([]button{buttons[last]}, buttons[:last]...)
	}
	count := uint16(1 + len(buttons))
	top, parts := uint16(12), append([]string{d.text}, d.notes()...)
	if d.title != "" {
		count++
		top = 32
	}
	buf := []uint16{0x0840, 0x80c8, 0, 0, count, 0, 0, 330, 142, 0, 0}
	put := func(s string) {
		u, _ := syscall.UTF16FromString(strings.ReplaceAll(s, "\x00", ""))
		buf = append(buf, u...)
	}
	put(caption())
	buf = append(buf, 10)
	put("Segoe UI")
	control := func(hi, lo, x, y, w, h, id, class uint16, label string) {
		if len(buf)%2 != 0 {
			buf = append(buf, 0)
		}
		buf = append(buf, lo, hi, 0, 0, x, y, w, h, id, 0xffff, class)
		put(label)
		buf = append(buf, 0)
	}
	if d.title != "" {
		control(0x5000, 0x0080, 12, 10, 306, 16, heading, 0x82, d.title) // SS_NOPREFIX
	}
	control(0x5020, 0x0844, 12, top, 306, 102-top, 100, 0x81, strings.ReplaceAll(strings.Join(parts, "\n\n"), "\n", "\r\n"))
	for i, b := range buttons {
		var style uint16
		if i == 0 {
			style = 1 // BS_DEFPUSHBUTTON
		}
		control(0x5001, style, b.x, 111, b.w, 21, b.id, 0x80, b.label)
	}
	return buf
}

// heading is the control with the title of a dialog.
const heading = 101

// enlarge gives the title a larger bold version of the dialog font.
func enlarge(hwnd uintptr) {
	control, _, _ := user32.NewProc("GetDlgItem").Call(hwnd, heading)
	if control == 0 {
		return
	}
	// LOGFONTW starts with five LONG fields: height, width, two angles, weight.
	var font [23]int32
	current, _, _ := user32.NewProc("SendMessageW").Call(control, 0x31, 0, 0) // WM_GETFONT
	size, _, _ := gdi.NewProc("GetObjectW").Call(current, unsafe.Sizeof(font), uintptr(unsafe.Pointer(&font[0])))
	if size == 0 {
		return
	}
	font[0], font[4] = font[0]*5/4, 700
	// The few fonts live until the program ends.
	if bold, _, _ := gdi.NewProc("CreateFontIndirectW").Call(uintptr(unsafe.Pointer(&font[0]))); bold != 0 {
		user32.NewProc("SendMessageW").Call(control, 0x30, bold, 1) // WM_SETFONT
	}
}

func dialogProc(hwnd, msg, w, l uintptr) uintptr {
	switch msg {
	case 0x110: // WM_INITDIALOG
		enlarge(hwnd)
		return 1
	case 0x111: // WM_COMMAND
		if id := w & 0xffff; id >= 1 && id <= 3 {
			user32.NewProc("EndDialog").Call(hwnd, id)
			return 1
		}
	case 0x10: // WM_CLOSE
		user32.NewProc("EndDialog").Call(hwnd, 2)
		return 1
	}
	return 0
}

var callback = syscall.NewCallback(dialogProc)

func showDialog(buf []uint16, proc uintptr) (int, error) {
	module, _, _ := kernel.NewProc("GetModuleHandleW").Call(0)
	result, _, err := user32.NewProc("DialogBoxIndirectParamW").Call(module, uintptr(unsafe.Pointer(&buf[0])), 0, proc, 0)
	runtime.KeepAlive(buf)
	switch result {
	case 1:
		return 1, nil
	case 2:
		return 0, nil
	case 3:
		return 2, nil
	}
	return 0, fmt.Errorf("DialogBoxIndirectParamW: %w", err)
}

func (windowsUI) prompt(d dialog) (int, error) {
	return showDialog(template(d), callback)
}

// busy paints one window before the work starts. Its failure is not an error.
func (windowsUI) busy(text string) func() {
	module, _, _ := kernel.NewProc("GetModuleHandleW").Call(0)
	buf := template(dialog{text: text})
	hwnd, _, _ := user32.NewProc("CreateDialogIndirectParamW").Call(module, uintptr(unsafe.Pointer(&buf[0])), 0, waiting, 0)
	runtime.KeepAlive(buf)
	if hwnd == 0 {
		return func() {}
	}
	user32.NewProc("ShowWindow").Call(hwnd, 5)
	user32.NewProc("UpdateWindow").Call(hwnd)
	return func() { user32.NewProc("DestroyWindow").Call(hwnd) }
}

// A modeless dialog must not call EndDialog, so it ignores every command.
var waiting = syscall.NewCallback(func(hwnd, msg, w, l uintptr) uintptr { return 0 })

// The old folder dialog has no simple way to set a start folder. Steam
// libraries are not hidden on Windows.
func (windowsUI) folder(string) (string, error) {
	result, _, _ := ole.NewProc("OleInitialize").Call(0)
	if int32(result) < 0 {
		return "", fmt.Errorf("OleInitialize: %#x", result)
	}
	defer ole.NewProc("OleUninitialize").Call()
	var path [260]uint16
	info := struct {
		owner, root    uintptr
		display, title *uint16
		flags          uint32
		callback, data uintptr
		image          int32
	}{display: &path[0], title: wide("Виберіть теку з Dread Delusion.exe"), flags: 0x51}
	pidl, _, _ := shell.NewProc("SHBrowseForFolderW").Call(uintptr(unsafe.Pointer(&info)))
	if pidl == 0 {
		return "", nil
	}
	defer ole.NewProc("CoTaskMemFree").Call(pidl)
	ok, _, _ := shell.NewProc("SHGetPathFromIDListW").Call(pidl, uintptr(unsafe.Pointer(&path[0])))
	if ok == 0 {
		return "", fmt.Errorf("cannot read selected folder")
	}
	return syscall.UTF16ToString(path[:]), nil
}

func (windowsUI) notice(d dialog) error {
	_, err := showDialog(template(d), callback)
	return err
}
