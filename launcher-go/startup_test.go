package main

import (
	"context"
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"testing"
	"time"
)

type shutdownInput struct{ closed chan struct{} }

func (input *shutdownInput) Write(data []byte) (int, error) { return len(data), nil }
func (input *shutdownInput) Close() error                   { close(input.closed); return nil }

func TestShutdownClosesWorkerStartedDuringInitialization(t *testing.T) {
	app := &App{}
	app.connectMu.Lock()
	done := make(chan struct{})
	go func() { app.shutdown(context.Background()); close(done) }()
	select {
	case <-done:
		t.Error("shutdown skipped pending worker initialization")
	case <-time.After(50 * time.Millisecond):
	}
	input := &shutdownInput{closed: make(chan struct{})}
	app.worker = &workerClient{input: input}
	app.connectMu.Unlock()
	select {
	case <-done:
	case <-time.After(time.Second):
		t.Fatal("shutdown did not finish")
	}
	select {
	case <-input.closed:
	default:
		t.Fatal("worker input remained open after shutdown")
	}
}

func TestShutdownPreventsLateWorkerCreation(t *testing.T) {
	app := &App{}
	app.shutdown(context.Background())
	if err := app.connect(); err == nil || err.Error() != "Launcher is closing." {
		t.Fatalf("late connection was not refused: %v", err)
	}
}

func TestRecoveredConnectionDoesNotKeepObsoleteStartupError(t *testing.T) {
	app := &App{root: t.TempDir()}
	app.startup(context.Background()) // The worker is initially missing.
	app.connectMu.Lock()
	app.worker = &workerClient{} // A later connection has completed successfully.
	app.connectMu.Unlock()
	if message := app.StartupError(); message != "" {
		t.Fatalf("recovered connection retained an error: %s", message)
	}
	app.connectMu.Lock()
	app.startupError = "Direct play needs setup: select the game folder"
	app.connectMu.Unlock()
	if message := app.StartupError(); message != "Direct play needs setup: select the game folder" {
		t.Fatalf("intentional direct-play notice was lost: %s", message)
	}
}

func TestFrontendWaitsForWorkerConnection(t *testing.T) {
	for _, operation := range []string{"startup status", "state request"} {
		t.Run(operation, func(t *testing.T) {
			app := &App{startupError: "not connected yet"}
			app.connectMu.Lock()
			done := make(chan string, 1)
			started := make(chan struct{})
			go func() {
				close(started)
				if operation == "startup status" {
					done <- app.StartupError()
				} else {
					_, err := app.Call("state.get", json.RawMessage("{}"))
					if err == nil {
						done <- "missing error"
					} else {
						done <- err.Error()
					}
				}
			}()
			<-started
			premature := false
			select {
			case result := <-done:
				t.Errorf("frontend returned before connection completed: %s", result)
				premature = true
			case <-time.After(50 * time.Millisecond):
			}
			app.worker = &workerClient{failure: errors.New("connected worker")}
			app.startupError = "connected status"
			app.connectMu.Unlock()
			if premature {
				return
			}
			want := "connected status"
			if operation == "state request" {
				want = "connected worker"
			}
			select {
			case result := <-done:
				if result != want {
					t.Fatalf("got %q, want %q", result, want)
				}
			case <-time.After(time.Second):
				t.Fatal("frontend did not resume after connection")
			}
		})
	}
}

func TestGameDirIsTheFolderBehindALink(t *testing.T) {
	base, err := filepath.EvalSymlinks(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	varHome := filepath.Join(base, "var", "home")
	homeLink := filepath.Join(base, "home")
	home2 := filepath.Join(base, "home2", "game")
	otherDir := filepath.Join(base, "other", "game")
	game := filepath.Join(varHome, "game")
	for _, dir := range []string{game, home2, otherDir} {
		if err = os.MkdirAll(dir, 0o755); err != nil {
			t.Fatal(err)
		}
	}
	if err = os.Symlink(varHome, homeLink); err != nil {
		t.Skipf("no symbolic links here: %v", err)
	}
	leafLink := filepath.Join(varHome, "link-to-other")
	if err = os.Symlink(otherDir, leafLink); err != nil {
		t.Fatal(err)
	}
	danglingLink := filepath.Join(varHome, "dangling")
	if err = os.Symlink(filepath.Join(base, "does-not-exist"), danglingLink); err != nil {
		t.Fatal(err)
	}
	outsideLink := filepath.Join(base, "outside-link")
	if err = os.Symlink(otherDir, outsideLink); err != nil {
		t.Fatal(err)
	}
	wrongHome := filepath.Join(base, "wrong-home")
	if err = os.Symlink(filepath.Join(base, "other"), wrongHome); err != nil {
		t.Fatal(err)
	}
	missing := filepath.Join(homeLink, "missing")
	traversal := homeLink + string(filepath.Separator) + ".." + string(filepath.Separator) + "other" + string(filepath.Separator) + "game"

	cases := []struct {
		name   string
		input  string
		home   string
		target string
		want   string
	}{
		{"bazzite home symlink", filepath.Join(homeLink, "game"), homeLink, varHome, game},
		{"bazzite home root", homeLink, homeLink, varHome, varHome},
		{"already real path", game, homeLink, varHome, game},
		{"missing path keeps input", missing, homeLink, varHome, missing},
		{"leaf symlink preserved for safe_path", filepath.Join(homeLink, "link-to-other"), homeLink, varHome, leafLink},
		{"dangling symlink preserved for safe_path", filepath.Join(homeLink, "dangling"), homeLink, varHome, danglingLink},
		{"outside symlink untouched", outsideLink, homeLink, varHome, outsideLink},
		{"home2 prefix collision untouched", home2, homeLink, varHome, home2},
		{"traversal cleaned outside home", traversal, homeLink, varHome, otherDir},
		{"non-var-home symlink untouched", filepath.Join(wrongHome, "game"), wrongHome, varHome, filepath.Join(wrongHome, "game")},
	}
	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			if got := realGameDirForHome(tc.input, tc.home, tc.target); got != tc.want {
				t.Errorf("realGameDirForHome(%q, %q, %q) = %q; want %q", tc.input, tc.home, tc.target, got, tc.want)
			}
		})
	}
}
