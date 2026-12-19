package main

import (
	"encoding/binary"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"sync/atomic"
	"syscall"
	"unsafe"
)

var (
	user32 = syscall.NewLazyDLL("user32.dll")
	kernel = syscall.NewLazyDLL("kernel32.dll")
	shell  = syscall.NewLazyDLL("shell32.dll")
	ole    = syscall.NewLazyDLL("ole32.dll")
	common = syscall.NewLazyDLL("comctl32.dll")
)

// windowsUI shows task dialogs. They exist only in version 6 of the common
// controls, which a program gets through the manifest in context.
type windowsUI struct{ context uintptr }

const controls = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
<dependency><dependentAssembly><assemblyIdentity type="win32" name="Microsoft.Windows.Common-Controls"
 version="6.0.0.0" processorArchitecture="*" publicKeyToken="6595b64144ccf1df" language="*"/></dependentAssembly></dependency>
</assembly>`

// nativeDesktop returns nil when the dialogs are missing. The installer then
// asks in the console.
func nativeDesktop() desktop {
	ui, err := newWindowsUI()
	if err != nil {
		fmt.Fprintln(os.Stderr, "No desktop dialogs:", err)
		return nil
	}
	// Close only a private console created for an Explorer launch. Hiding its
	// window does not work when Windows Terminal hosts the console.
	var pids [2]uint32
	n, _, _ := kernel.NewProc("GetConsoleProcessList").Call(uintptr(unsafe.Pointer(&pids[0])), 2)
	if n == 1 {
		kernel.NewProc("FreeConsole").Call()
	}
	return ui
}

func newWindowsUI() (windowsUI, error) {
	// Without this call Windows stretches the dialogs on scaled displays.
	user32.NewProc("SetProcessDPIAware").Call()
	dir, err := os.MkdirTemp("", "DelusionUA-")
	if err != nil {
		return windowsUI{}, err
	}
	defer os.RemoveAll(dir)
	path := filepath.Join(dir, "controls.manifest")
	if err := os.WriteFile(path, []byte(controls), 0600); err != nil {
		return windowsUI{}, err
	}
	request := struct {
		size, flags                              uint32
		source                                   *uint16
		architecture, language                   uint16
		directory, resource, application, module uintptr
	}{source: wide(path)}
	request.size = uint32(unsafe.Sizeof(request))
	context, _, err := kernel.NewProc("CreateActCtxW").Call(uintptr(unsafe.Pointer(&request)))
	if context == ^uintptr(0) {
		return windowsUI{}, fmt.Errorf("CreateActCtxW: %w", err)
	}
	ui := windowsUI{context}
	defer ui.activate()()
	return ui, common.NewProc("TaskDialogIndirect").Find()
}

// activate selects the new controls for the current thread.
func (ui windowsUI) activate() func() {
	runtime.LockOSThread()
	var cookie uintptr
	kernel.NewProc("ActivateActCtx").Call(ui.context, uintptr(unsafe.Pointer(&cookie)))
	return func() {
		kernel.NewProc("DeactivateActCtx").Call(0, cookie)
		runtime.UnlockOSThread()
	}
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

// The dismiss button has the number of IDCANCEL, like Escape and the cross.
const (
	firstButton   = 101
	secondButton  = 102
	dismissButton = 2
)

// Messages to a task dialog, from commctrl.h.
const (
	clickButton  = 0x400 + 102
	setMarquee   = 0x400 + 107
	enableButton = 0x400 + 111
)

// taskDialog fills TASKDIALOGCONFIG and TASKDIALOG_BUTTON, which have no
// padding, so Go structures cannot describe them.
func (ui windowsUI) taskDialog(d dialog, moving bool) (int, error) {
	var keep []*uint16
	text := func(s string) uint64 {
		if s == "" {
			return 0
		}
		p := wide(s)
		keep = append(keep, p)
		return uint64(uintptr(unsafe.Pointer(p)))
	}
	var buttons, config []byte
	count, standard := uint32(0), uint32(firstButton)
	for _, b := range []struct {
		id    uint32
		label string
	}{{firstButton, d.primary}, {secondButton, d.secondary}, {dismissButton, d.dismiss}} {
		if b.label != "" {
			buttons = binary.LittleEndian.AppendUint32(buttons, b.id)
			buttons = binary.LittleEndian.AppendUint64(buttons, text(b.label))
			count++
		}
	}
	if d.closing || d.primary == "" {
		standard = dismissButton
	}
	flags, icon, hook := uint32(0x8), uint64(0xfffd), frontCallback // Escape closes, information icon.
	if d.warning {
		icon = 0xffff
	}
	if moving {
		flags, hook = 0x400, progressCallback // A bar without an end.
	}
	put := func(values ...any) {
		for _, v := range values {
			switch v := v.(type) {
			case uint32:
				config = binary.LittleEndian.AppendUint32(config, v)
			case uint64:
				config = binary.LittleEndian.AppendUint64(config, v)
			}
		}
	}
	const none, zero = uint64(0), uint32(0)
	// The body has one font, so a label and an empty line set the folder apart.
	// The details stay folded until the player opens them.
	content, details, show, hide := d.text, d.detail, "", ""
	if d.folder != "" {
		label := d.label
		if label == "" {
			label = "Тека гри:"
		}
		content = label + "\n" + d.place() + "\n\n" + content
	}
	if d.problem != nil {
		details = d.reason()
	}
	if details != "" {
		show, hide = technical, "Сховати подробиці"
	}
	put(uint32(160), none, none, flags, zero, text(caption()), icon, text(d.title), text(content),
		count, uint64(uintptr(unsafe.Pointer(&buttons[0]))), standard, zero, none, zero,
		none, text(details), text(hide), text(show), none, none, uint64(hook), none, uint32(300))
	defer ui.activate()()
	var pressed int32
	result, _, _ := common.NewProc("TaskDialogIndirect").Call(uintptr(unsafe.Pointer(&config[0])), uintptr(unsafe.Pointer(&pressed)), 0, 0)
	runtime.KeepAlive(keep)
	runtime.KeepAlive(buttons)
	if int32(result) < 0 {
		return 0, fmt.Errorf("TaskDialogIndirect: %#x", uint32(result))
	}
	switch pressed {
	case firstButton:
		return 1, nil
	case secondButton:
		return 2, nil
	}
	return 0, nil
}

func (ui windowsUI) prompt(d dialog) (int, error) { return ui.taskDialog(d, false) }

func (ui windowsUI) notice(d dialog) error {
	_, err := ui.taskDialog(d, false)
	return err
}

// A new dialog must not open behind the window that had the focus before.
var frontCallback = syscall.NewCallback(func(hwnd, msg, w, l, data uintptr) uintptr {
	if msg == 0 { // TDN_CREATED
		user32.NewProc("SetForegroundWindow").Call(hwnd)
	}
	return 0
})

// progress is the state of a window that only the installer can close.
type progress struct {
	window  atomic.Uintptr
	created chan struct{}
	done    atomic.Bool
}

// The window runs in its own thread, so it keeps moving during the work. Only
// one exists at a time, and its state stays reachable through current.
var current atomic.Pointer[progress]

var progressCallback = syscall.NewCallback(func(hwnd, msg, w, l, data uintptr) uintptr {
	p := current.Load()
	if p == nil {
		return 0
	}
	switch msg {
	case 0: // TDN_CREATED
		user32.NewProc("SendMessageW").Call(hwnd, setMarquee, 1, 0)
		user32.NewProc("SendMessageW").Call(hwnd, enableButton, dismissButton, 0)
		p.window.Store(hwnd)
		close(p.created)
	case 2: // TDN_BUTTON_CLICKED
		if !p.done.Load() {
			return 1 // S_FALSE keeps the window open.
		}
	}
	return 0
})

// busy shows a progress window. Its failure is not an error.
func (ui windowsUI) busy(work string) func() {
	p := &progress{created: make(chan struct{})}
	current.Store(p)
	ended := make(chan struct{})
	go func() {
		defer close(ended)
		_, _ = ui.taskDialog(dialog{title: work, text: "Змінюємо та перевіряємо файли. " + keepShut, dismiss: shut}, true)
	}()
	select {
	case <-p.created:
	case <-ended:
	}
	return func() {
		p.done.Store(true)
		if hwnd := p.window.Load(); hwnd != 0 {
			user32.NewProc("PostMessageW").Call(hwnd, enableButton, dismissButton, 1)
			user32.NewProc("PostMessageW").Call(hwnd, clickButton, dismissButton, 0)
		}
		<-ended
	}
}

// object is a COM object: a pointer to the table of its methods.
type object struct{ methods *[32]uintptr }

func (o *object) call(method int, args ...uintptr) error {
	result, _, _ := syscall.SyscallN(o.methods[method], append([]uintptr{uintptr(unsafe.Pointer(o))}, args...)...)
	if int32(result) < 0 {
		return failure(uint32(result))
	}
	return nil
}

type failure uint32

func (f failure) Error() string { return fmt.Sprintf("folder dialog: %#x", uint32(f)) }

var (
	openDialogClass = syscall.GUID{Data1: 0xdc1c5a9c, Data2: 0xe88a, Data3: 0x4dde, Data4: [8]byte{0xa5, 0xa1, 0x60, 0xf8, 0x2a, 0x20, 0xae, 0xf7}}
	openDialogType  = syscall.GUID{Data1: 0xd57c7288, Data2: 0xd4ad, Data3: 0x4768, Data4: [8]byte{0xbe, 0x02, 0x9d, 0x96, 0x95, 0x32, 0xd9, 0x60}}
	shellItemType   = syscall.GUID{Data1: 0x43826d1e, Data2: 0xe718, Data3: 0x42ee, Data4: [8]byte{0xbc, 0x55, 0xa1, 0xe2, 0x61, 0xc3, 0x7b, 0xfe}}
)

// folder uses IFileOpenDialog. The numbers are positions in its method table.
func (ui windowsUI) folder(start string) (string, error) {
	const release, show, setOptions, setFolder, setTitle, setButton, getResult = 2, 3, 9, 12, 17, 18, 20
	defer ui.activate()()
	if result, _, _ := ole.NewProc("OleInitialize").Call(0); int32(result) < 0 {
		return "", failure(uint32(result))
	}
	defer ole.NewProc("OleUninitialize").Call()
	var box *object
	result, _, _ := ole.NewProc("CoCreateInstance").Call(uintptr(unsafe.Pointer(&openDialogClass)), 0, 1,
		uintptr(unsafe.Pointer(&openDialogType)), uintptr(unsafe.Pointer(&box)))
	if int32(result) < 0 {
		return "", failure(uint32(result))
	}
	defer box.call(release)
	if start != "" {
		var item *object
		result, _, _ := shell.NewProc("SHCreateItemFromParsingName").Call(uintptr(unsafe.Pointer(wide(filepath.Clean(start)))), 0,
			uintptr(unsafe.Pointer(&shellItemType)), uintptr(unsafe.Pointer(&item)))
		if int32(result) >= 0 {
			_ = box.call(setFolder, uintptr(unsafe.Pointer(item)))
			_ = item.call(release)
		}
	}
	// Folders only, in the file system, that exist.
	if err := errors.Join(box.call(setOptions, 0x20|0x40|0x800),
		box.call(setTitle, uintptr(unsafe.Pointer(wide("Виберіть теку з Dread Delusion.exe")))),
		box.call(setButton, uintptr(unsafe.Pointer(wide(choose))))); err != nil {
		return "", err
	}
	if err := box.call(show, 0); err != nil {
		if errors.Is(err, failure(0x800704c7)) { // The player closed the dialog.
			return "", nil
		}
		return "", err
	}
	var item *object
	if err := box.call(getResult, uintptr(unsafe.Pointer(&item))); err != nil {
		return "", err
	}
	defer item.call(release)
	const getDisplayName, fileSystemPath = 5, 0x80058000
	var name *uint16
	if err := item.call(getDisplayName, fileSystemPath, uintptr(unsafe.Pointer(&name))); err != nil {
		return "", err
	}
	defer ole.NewProc("CoTaskMemFree").Call(uintptr(unsafe.Pointer(name)))
	length, _, _ := kernel.NewProc("lstrlenW").Call(uintptr(unsafe.Pointer(name)))
	return syscall.UTF16ToString(unsafe.Slice(name, length)), nil
}
