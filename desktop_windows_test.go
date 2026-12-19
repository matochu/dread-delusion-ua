package main

import (
	"runtime"
	"syscall"
	"testing"
)

func TestWindowsDialog(t *testing.T) {
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	var controls bool
	proc := syscall.NewCallback(func(hwnd, msg, w, l uintptr) uintptr {
		if msg == 0x110 {
			controls = true
			for _, id := range []uintptr{1, 2, 3, 100} {
				child, _, _ := user32.NewProc("GetDlgItem").Call(hwnd, id)
				controls = controls && child != 0
			}
			user32.NewProc("PostMessageW").Call(hwnd, 0x10, 0, 0)
		}
		return dialogProc(hwnd, msg, w, l)
	})
	answer, err := showDialog(template("Перевірка", "Встановити", "Інша тека"), proc)
	if err != nil || answer != 0 || !controls {
		t.Fatalf("Windows dialog: answer %d, controls %v, error %v", answer, controls, err)
	}
}
