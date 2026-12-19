package main

import (
	"runtime"
	"syscall"
	"testing"
	"unsafe"
)

func TestWindowsDialog(t *testing.T) {
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	// The default button has the focus style: the action, or closing.
	for _, tc := range []struct {
		closing bool
		button  uintptr
	}{{false, 1}, {true, 2}} {
		var controls bool
		var standard uintptr
		proc := syscall.NewCallback(func(hwnd, msg, w, l uintptr) uintptr {
			if msg == 0x110 {
				controls = true
				for _, id := range []uintptr{1, 2, 3, 100, heading} {
					child, _, _ := user32.NewProc("GetDlgItem").Call(hwnd, id)
					controls = controls && child != 0
				}
				result, _, _ := user32.NewProc("SendMessageW").Call(hwnd, 0x400, 0, 0) // DM_GETDEFID
				standard = result & 0xffff
				user32.NewProc("PostMessageW").Call(hwnd, 0x10, 0, 0)
			}
			return dialogProc(hwnd, msg, w, l)
		})
		answer, err := showDialog(template(dialog{title: "Заголовок", text: "Перевірка", primary: "Встановити", secondary: another, dismiss: shut, closing: tc.closing}), proc)
		if err != nil || answer != 0 || !controls || standard != tc.button {
			t.Fatalf("Windows dialog: answer %d, controls %v, default %d, error %v", answer, controls, standard, err)
		}
	}
}

func TestWindowsBusy(t *testing.T) {
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	done := windowsUI{}.busy(working)
	find := func() uintptr {
		hwnd, _, _ := user32.NewProc("FindWindowW").Call(0, uintptr(unsafe.Pointer(wide(caption()))))
		return hwnd
	}
	if find() == 0 {
		t.Fatal("no window during the work")
	}
	done()
	if find() != 0 {
		t.Fatal("the window remains after the work")
	}
}
