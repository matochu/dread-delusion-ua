package main

import (
	"fmt"
	"runtime"
	"strings"
	"syscall"
	"unsafe"
)

type windowsUI struct{}

var (
	user32 = syscall.NewLazyDLL("user32.dll")
	kernel = syscall.NewLazyDLL("kernel32.dll")
	shell  = syscall.NewLazyDLL("shell32.dll")
	ole    = syscall.NewLazyDLL("ole32.dll")
)

func nativeDesktop() desktop {
	// Hide only a private console created for an Explorer launch.
	var pids [2]uint32
	n, _, _ := kernel.NewProc("GetConsoleProcessList").Call(uintptr(unsafe.Pointer(&pids[0])), 2)
	if n == 1 {
		hwnd, _, _ := kernel.NewProc("GetConsoleWindow").Call()
		if hwnd != 0 {
			user32.NewProc("ShowWindow").Call(hwnd, 0)
		}
	}
	return windowsUI{}
}

func wide(text string) *uint16 {
	p, _ := syscall.UTF16PtrFromString(strings.ReplaceAll(text, "\x00", ""))
	return p
}

// Standard Win32 DLGTEMPLATE in dialog units. Each child starts on a DWORD
// boundary. The read-only edit control lets a long path or error scroll.
func template(text, primary, secondary string) []uint16 {
	count := uint16(3)
	if secondary != "" {
		count++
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
	control(0x5020, 0x0844, 12, 12, 306, 90, 100, 0x81, strings.ReplaceAll(text, "\n", "\r\n"))
	control(0x5001, 1, 232, 111, 86, 21, 2, 0x80, "Скасувати")
	control(0x5001, 0, 12, 111, 104, 21, 1, 0x80, primary)
	if secondary != "" {
		control(0x5001, 0, 122, 111, 104, 21, 3, 0x80, secondary)
	}
	return buf
}

func dialogProc(hwnd, msg, w, l uintptr) uintptr {
	switch msg {
	case 0x110: // WM_INITDIALOG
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

func (windowsUI) prompt(text, primary, secondary string) (int, error) {
	return showDialog(template(text, primary, secondary), callback)
}

func (windowsUI) folder() (string, error) {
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

func (windowsUI) notice(text string, failed bool) error {
	icon := uintptr(0x40)
	if failed {
		icon = 0x10
	}
	user32.NewProc("MessageBoxW").Call(0, uintptr(unsafe.Pointer(wide(text))), uintptr(unsafe.Pointer(wide(caption()))), icon)
	return nil
}
