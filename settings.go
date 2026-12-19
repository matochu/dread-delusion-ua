package main

import (
	"bytes"
	"encoding/binary"
	"errors"
)

// The file globalgamemanagers holds the settings of the whole game as a list of
// objects. Object 11 names the native plugins that Unity loads at the start.
// The installer adds one name there and takes only that name out again, so the
// settings that another mod changed in the other objects survive both steps.
//
// The positions belong to Steam build 25907859. The digests pin everything they
// rest on: the table of objects and the whole object 11. The contents of the
// other objects are free.
const (
	tableEnd    = 1424   // The header and the table of objects.
	listSize    = 768    // Table field: the size of object 11.
	firstStart  = 784    // Table field: the start of object 12, then every 24 bytes.
	lastStart   = 952    // Table field: the start of the last object.
	listStart   = 127968 // Object 11.
	listCount   = 129124 // The number of plugin names.
	listEnd     = 129260 // The end of object 11, followed by four zero bytes.
	nextObject  = 129264 // Object 12.
	settingsEnd = 242668 // The end of the last object.

	sizeBefore = 1292 // Object 11 without and with the name.
	sizeAfter  = 1320
	growth     = sizeAfter - sizeBefore
)

// Tests replace these digests with those of a made-up file.
var (
	tableDigest = "f3013a5f8dafdef9b17a4429f64562f47f50b9df7e8fceff33289882d3d917ab"
	listDigest  = "0a1c36c620ae8b5ad78a2572441d5509d8a0c58b6fcff93e510495231004c80b"
)

// The operations of the installer. Most tests replace them with short texts.
var (
	plainSettings = isPlain
	hasPlugin     = func(b []byte) bool { _, ok := takeOut(b); return ok }
	register      = registerPlugin
	unregister    = unregisterPlugin
)

func zero(b []byte) bool { return len(bytes.Trim(b, "\x00")) == 0 }

// isPlain accepts the settings without any plugin name, in the known layout.
func isPlain(b []byte) bool {
	// A tool that saves the file again may leave a few bytes at the end.
	if len(b) < settingsEnd || len(b) > settingsEnd+64 || binary.BigEndian.Uint64(b[24:]) != uint64(len(b)) {
		return false
	}
	table := bytes.Clone(b[:tableEnd])
	clear(table[24:32]) // The size of the file, checked above.
	return digest(table) == tableDigest && digest(b[listStart:listEnd]) == listDigest && zero(b[listEnd:nextObject])
}

// putIn adds the name to plain settings. Object 11 grows by 28 bytes and takes
// the four free bytes before object 12, so the later objects move by 24.
func putIn(src []byte) []byte {
	dst := make([]byte, len(src)+growth)
	copy(dst, src[:listCount])
	binary.BigEndian.PutUint64(dst[24:], uint64(len(dst)))
	binary.LittleEndian.PutUint32(dst[listSize:], sizeAfter)
	for i := firstStart; i <= lastStart; i += 24 {
		binary.LittleEndian.PutUint64(dst[i:], binary.LittleEndian.Uint64(src[i:])+growth-4)
	}
	binary.LittleEndian.PutUint32(dst[listCount:], 1)
	binary.LittleEndian.PutUint32(dst[listCount+4:], uint32(len(plugin)))
	copy(dst[listCount+8:], plugin)
	copy(dst[listCount+4+growth:], src[listCount+4:listEnd])
	copy(dst[nextObject+growth-4:], src[nextObject:])
	return dst
}

// takeOut is the reverse of putIn. It accepts only a file that putIn makes.
func takeOut(b []byte) ([]byte, bool) {
	if len(b) < settingsEnd+growth || !bytes.HasPrefix(b[listCount+8:], []byte(plugin)) {
		return nil, false
	}
	src := make([]byte, len(b)-growth)
	copy(src, b[:listCount])
	binary.BigEndian.PutUint64(src[24:], uint64(len(src)))
	binary.LittleEndian.PutUint32(src[listSize:], sizeBefore)
	for i := firstStart; i <= lastStart; i += 24 {
		binary.LittleEndian.PutUint64(src[i:], binary.LittleEndian.Uint64(b[i:])-growth+4)
	}
	copy(src[listCount+4:listEnd], b[listCount+4+growth:])
	copy(src[nextObject:], b[nextObject+growth-4:])
	return src, isPlain(src) && bytes.Equal(putIn(src), b)
}

func registerPlugin(src []byte) ([]byte, error) {
	if !isPlain(src) {
		return nil, errors.New("unsupported or modified Unity settings")
	}
	dst := putIn(src)
	if back, ok := takeOut(dst); !ok || !bytes.Equal(back, src) {
		return nil, errors.New("registration result mismatch")
	}
	return dst, nil
}

func unregisterPlugin(b []byte) ([]byte, error) {
	src, ok := takeOut(b)
	if !ok {
		return nil, errors.New("the plugin is not registered in a known way")
	}
	return src, nil
}
