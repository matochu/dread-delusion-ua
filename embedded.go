//go:build bundled

package main

import _ "embed"

//go:embed assets.tar
var assets []byte

func init() { embedded = assets }
