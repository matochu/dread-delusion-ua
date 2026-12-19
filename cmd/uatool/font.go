package main

import (
	"encoding/binary"
	"errors"
)

var errFont = errors.New("unsupported or damaged font")

// readCmap returns the characters a TrueType font maps to a glyph. It reads
// the Unicode subtables in formats 4 and 12.
func readCmap(b []byte) (chars map[rune]bool, err error) {
	defer func() { // an offset outside the file
		if recover() != nil {
			chars, err = nil, errFont
		}
	}()
	u16 := func(at int) int { return int(binary.BigEndian.Uint16(b[at:])) }
	u32 := func(at int) int { return int(binary.BigEndian.Uint32(b[at:])) }
	cmap := 0
	for i := 0; i < u16(4); i++ {
		if entry := 12 + 16*i; string(b[entry:entry+4]) == "cmap" {
			cmap = u32(entry + 8)
		}
	}
	if cmap == 0 {
		return nil, errFont
	}
	chars = map[rune]bool{}
	for i := 0; i < u16(cmap+2); i++ {
		record := cmap + 4 + 8*i
		platform, encoding := u16(record), u16(record+2)
		if platform != 0 && (platform != 3 || encoding != 1 && encoding != 10) {
			continue
		}
		at := cmap + u32(record+4)
		switch u16(at) {
		case 4:
			size := u16(at + 6) // twice the number of segments
			for k := 0; k < size; k += 2 {
				end, start := u16(at+14+k), u16(at+16+size+k)
				delta, offsetAt := u16(at+16+2*size+k), at+16+3*size+k
				for c := start; c <= end && c != 0xffff; c++ {
					glyph := c + delta
					if offset := u16(offsetAt); offset != 0 {
						glyph = u16(offsetAt + offset + 2*(c-start))
						if glyph != 0 {
							glyph += delta
						}
					}
					if glyph&0xffff != 0 {
						chars[rune(c)] = true
					}
				}
			}
		case 12:
			for k := 0; k < u32(at+12); k++ {
				group := at + 16 + 12*k
				start, end, glyph := u32(group), u32(group+4), u32(group+8)
				if end > 0x10ffff {
					return nil, errFont
				}
				for c := start; c <= end; c++ {
					if glyph+c-start != 0 {
						chars[rune(c)] = true
					}
				}
			}
		}
	}
	return chars, nil
}
