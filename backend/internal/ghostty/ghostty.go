// Package ghostty drives the Ghostty terminal (1.3 and later) through its
// AppleScript dictionary: find the terminal showing a tty and bring it
// forward, or open a new tab running a command. macOS asks once to let
// agentctl control Ghostty.
package ghostty

import (
	"errors"
	"os/exec"
	"runtime"
	"strings"
)

// ErrNotShown: Ghostty isn't running, or none of its terminals shows the tty.
var ErrNotShown = errors.New("no Ghostty terminal shows that tty")

// osascript runs script with args as its argv; a variable so tests can fake it.
var osascript = func(script string, args ...string) (string, error) {
	out, err := exec.Command("osascript", append([]string{"-e", script}, args...)...).CombinedOutput()
	if err != nil {
		return "", errors.New("Ghostty: " + strings.TrimSpace(string(out)))
	}
	return strings.TrimSpace(string(out)), nil
}

// running reports whether Ghostty is open, without starting it.
var running = func() bool {
	return runtime.GOOS == "darwin" && exec.Command("pgrep", "-xq", "ghostty").Run() == nil
}

// Installed reports whether macOS can find the Ghostty app.
func Installed() bool {
	return runtime.GOOS == "darwin" && exec.Command("open", "-Ra", "Ghostty").Run() == nil
}

// InsteadOfITerm: open new terminal tabs in Ghostty, because iTerm isn't
// installed and Ghostty is.
func InsteadOfITerm() bool {
	return Installed() && exec.Command("open", "-Ra", "iTerm").Run() != nil
}

const focusScript = `on run argv
	tell application "Ghostty"
		repeat with t in terminals
			if tty of t is (item 1 of argv) then
				focus t
				activate
				return "ok"
			end if
		end repeat
	end tell
	return "none"
end run`

// Focus selects the Ghostty tab and split showing tty and brings its window
// to the front.
func Focus(tty string) error {
	if !running() {
		return ErrNotShown
	}
	out, err := osascript(focusScript, tty)
	if err != nil {
		return err
	}
	if out != "ok" {
		return ErrNotShown
	}
	return nil
}

const openScript = `on run argv
	tell application "Ghostty"
		set cfg to new surface configuration
		set command of cfg to (item 1 of argv)
		if (count of windows) is 0 then
			new window with configuration cfg
		else
			new tab in front window with configuration cfg
		end if
		activate
	end tell
end run`

// Open runs command (a shell command line) in a new Ghostty tab, or a new
// window when Ghostty has none, and brings it to the front.
func Open(command string) error {
	_, err := osascript(openScript, command)
	return err
}
