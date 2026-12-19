//go:build !linux && !windows

package main

func nativeDesktop() desktop { return nil }
