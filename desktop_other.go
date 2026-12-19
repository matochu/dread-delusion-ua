//go:build !linux && !windows

package main

import "os/exec"

func nativeDesktop() desktop { return nil }

func quiet(*exec.Cmd) {}
