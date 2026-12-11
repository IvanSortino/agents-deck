package daemon

import (
	"os"
	"path/filepath"
	"testing"

	"github.com/brushknight/agents-deck/backend/internal/model"
	"github.com/brushknight/agents-deck/backend/internal/store"
)

// A session the Claude desktop app runs has no terminal: open brings the app
// forward. A terminal session without a known terminal still says so.
func TestFocusLiveOpensTheClaudeApp(t *testing.T) {
	dir := t.TempDir()
	write := func(name, entrypoint string) string {
		p := filepath.Join(dir, name)
		line := `{"type":"user","entrypoint":"` + entrypoint + `","sessionId":"s"}` + "\n"
		if err := os.WriteFile(p, []byte(line), 0o600); err != nil {
			t.Fatal(err)
		}
		return p
	}
	opened := 0
	defer func(f func(store.Entry) error) { openDesktopApp = f }(openDesktopApp)
	openDesktopApp = func(store.Entry) error { opened++; return nil }

	d := &Daemon{Store: store.New("", "test", "0")}
	app := store.Entry{External: true, Transcript: write("app.jsonl", "claude-desktop"),
		A: model.Agent{ID: "lapp", Tool: "claude", External: true}}
	if err := d.focusLive(app); err != nil || opened != 1 {
		t.Fatalf("desktop session: err %v, opened %d", err, opened)
	}
	cli := store.Entry{External: true, Transcript: write("cli.jsonl", "cli"),
		A: model.Agent{ID: "lcli", Tool: "claude", External: true}}
	if err := d.focusLive(cli); err == nil || opened != 1 {
		t.Fatalf("terminal session with no tty: err %v, opened %d", err, opened)
	}
}
