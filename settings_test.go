package main

import (
	"bytes"
	"encoding/binary"
	"testing"
)

// madeUpSettings has the layout of the real file and none of its contents.
func madeUpSettings(t *testing.T) []byte {
	b := make([]byte, settingsEnd)
	for i := range b {
		b[i] = byte(i*7 + i>>8)
	}
	clear(b[listCount : listCount+4])
	clear(b[listEnd:nextObject])
	binary.BigEndian.PutUint64(b[24:], uint64(len(b)))
	binary.LittleEndian.PutUint32(b[listSize:], sizeBefore)
	table := bytes.Clone(b[:tableEnd])
	clear(table[24:32])
	oldTable, oldList := tableDigest, listDigest
	t.Cleanup(func() { tableDigest, listDigest = oldTable, oldList })
	tableDigest, listDigest = digest(table), digest(b[listStart:listEnd])
	return b
}

func TestSettingsKeepOtherMods(t *testing.T) {
	plain := madeUpSettings(t)
	for name, edit := range map[string]func([]byte) []byte{
		"untouched": func(b []byte) []byte { return b },
		"object 12": func(b []byte) []byte { copy(b[nextObject+300:], "four"); return b },
		"object 1":  func(b []byte) []byte { b[tableEnd+9] ^= 1; return b },
		"saved again": func(b []byte) []byte {
			b = append(b, 0, 0, 0, 0)
			binary.BigEndian.PutUint64(b[24:], uint64(len(b)))
			return b
		},
	} {
		theirs := edit(bytes.Clone(plain))
		both, err := registerPlugin(theirs)
		must(t, err)
		if !hasPlugin(both) || isPlain(both) || isPlain(theirs) == hasPlugin(theirs) || bytes.Count(both, []byte(plugin)) != 1 {
			t.Fatal("wrong state", name)
		}
		// The other mod changes the file while ours is in it.
		later := bytes.Clone(both)
		later[nextObject+growth+500] ^= 1
		for _, b := range [][]byte{both, later} {
			back, err := unregisterPlugin(b)
			must(t, err)
			if !isPlain(back) || bytes.Equal(b, both) != bytes.Equal(back, theirs) {
				t.Fatal("removal changed the settings of the other mod", name)
			}
		}
		if _, err := registerPlugin(both); err == nil {
			t.Fatal("registered twice", name)
		}
	}
}

func TestSettingsRefuseConflicts(t *testing.T) {
	plain := madeUpSettings(t)
	ours, err := registerPlugin(plain)
	must(t, err)
	for name, at := range map[string]int{"file size": 31, "table": 100, "start of an object": firstStart, "plugin count": listCount,
		"object 11": listStart + 40, "end of object 11": listEnd - 1, "free bytes": listEnd} {
		b := bytes.Clone(plain)
		b[at] ^= 1
		if _, err := registerPlugin(b); err == nil || isPlain(b) || hasPlugin(b) {
			t.Fatal("accepted a changed", name)
		}
	}
	for name, at := range map[string]int{"file size": 31, "table": 100, "start of an object": firstStart, "plugin count": listCount,
		"name": listCount + 9, "end of the name": listCount + 8 + len(plugin), "object 11": listStart + 40, "last byte": len(ours) - 1} {
		b := bytes.Clone(ours)
		b[at] ^= 1
		if _, err := unregisterPlugin(b); err == nil || hasPlugin(b) {
			t.Fatal("accepted ours with a changed", name)
		}
	}
	for _, b := range [][]byte{nil, plain[:100], plain[:len(plain)-1], append(bytes.Clone(plain), 0), ours[:len(ours)-1]} {
		if isPlain(b) || hasPlugin(b) {
			t.Fatal("accepted a file of", len(b), "bytes")
		}
	}
}
