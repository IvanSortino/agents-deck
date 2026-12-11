package ghostty

import (
	"errors"
	"testing"
)

func fake(t *testing.T, isRunning bool, reply string) *[]string {
	t.Helper()
	var got []string
	oldRun, oldScript := running, osascript
	t.Cleanup(func() { running, osascript = oldRun, oldScript })
	running = func() bool { return isRunning }
	osascript = func(script string, args ...string) (string, error) {
		got = append(got, args...)
		return reply, nil
	}
	return &got
}

func TestFocus(t *testing.T) {
	got := fake(t, true, "ok")
	if err := Focus("/dev/ttys012"); err != nil || len(*got) != 1 || (*got)[0] != "/dev/ttys012" {
		t.Fatalf("shown: err %v, args %q", err, *got)
	}
	fake(t, true, "none")
	if err := Focus("/dev/ttys012"); !errors.Is(err, ErrNotShown) {
		t.Fatalf("not shown: %v", err)
	}
	got = fake(t, false, "ok")
	if err := Focus("/dev/ttys012"); !errors.Is(err, ErrNotShown) || len(*got) != 0 {
		t.Fatalf("not running: err %v, args %q (must not start Ghostty)", err, *got)
	}
}

// The command goes to the script as an argument, never pasted into its text.
func TestOpenPassesTheCommandAsAnArgument(t *testing.T) {
	got := fake(t, true, "")
	cmd := `'/opt/agentctl' attach a1 "quoted" \ back`
	if err := Open(cmd); err != nil || len(*got) != 1 || (*got)[0] != cmd {
		t.Fatalf("err %v, args %q", err, *got)
	}
}
