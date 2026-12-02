package main

import (
	"os"
	"path/filepath"
	"testing"
	"time"

	"github.com/JulioCacko/The-Order-1886_pc/launcher-go/internal/updates"
)

func writeManifest(t *testing.T, root, body string) {
	t.Helper()
	if err := os.WriteFile(filepath.Join(root, "package-manifest.json"), []byte("\xef\xbb\xbf"+body), 0o600); err != nil {
		t.Fatal(err)
	}
}

func TestInstalledIsCurrent(t *testing.T) {
	root := t.TempDir()
	published := time.Date(2026, 10, 30, 12, 0, 0, 0, time.UTC)
	release := updates.Release{Tag: "v0.2.5", Published: published, Identity: updates.Identity{SourceRevision: "abc"}}
	if installedIsCurrent(root, release) {
		t.Fatal("missing manifest reported current")
	}
	writeManifest(t, root, `{"source_revision":"abc","built_utc":"2026-10-30T00:27:45Z"}`)
	if !installedIsCurrent(root, release) {
		t.Fatal("same revision reported as an update")
	}
	writeManifest(t, root, `{"source_revision":"old","built_utc":"2026-10-20T00:00:00Z"}`)
	if installedIsCurrent(root, release) {
		t.Fatal("older package reported current")
	}
	writeManifest(t, root, `{"source_revision":"dev","built_utc":"2026-10-31T00:00:00Z"}`)
	if !installedIsCurrent(root, release) {
		t.Fatal("package built after the release reported as outdated")
	}
}

func TestDownloadRefusedWhileBusyOrRunning(t *testing.T) {
	if !updaterEnabled() {
		t.Skip("the updater flow is guarded off here; see TestUpdaterPlatformGuard and TestRecompLauncherTurnsUpdaterOff")
	}
	app := &App{root: t.TempDir(), state: t.TempDir()}
	app.release = updates.Release{Tag: "v9.9.9"}
	app.update.State = "downloading"
	app.update.Downloaded = 42
	if status := app.UpdateDownload(); status.State != "downloading" || status.Downloaded != 42 {
		t.Fatalf("second download disturbed the first: %+v", status)
	}
	app.update.State = "available"
	app.busy = true
	if status := app.UpdateDownload(); status.State != "failed" || status.Error == "" {
		t.Fatalf("download allowed during a session: %+v", status)
	}
	app.busy = false
	app.update.State = "current"
	if status := app.UpdateDownload(); status.State != "failed" {
		t.Fatalf("download of the installed version allowed: %+v", status)
	}
}

func TestUpdaterPlatformGuard(t *testing.T) {
	t.Setenv("RECOMPLAUNCHER", "")
	app := &App{root: t.TempDir(), state: t.TempDir()}
	if got := app.updateStatus().Supported; got != updaterPlatformSupported {
		t.Fatalf("status supported = %v, want %v", got, updaterPlatformSupported)
	}
	if updaterPlatformSupported {
		return // Windows keeps the full flow, covered by the tests above.
	}
	if status := app.UpdateCheck(); status.State != "unsupported" || status.Error == "" {
		t.Errorf("UpdateCheck must refuse without touching the network: %+v", status)
	}
	if status := app.UpdateDownload(); status.State != "unsupported" {
		t.Errorf("UpdateDownload must refuse: %+v", status)
	}
	if err := app.UpdateInstall(); err == nil {
		t.Error("UpdateInstall must refuse on an unsupported platform")
	}
	if err := app.UpdateRestore(); err == nil {
		t.Error("UpdateRestore must refuse on an unsupported platform")
	}
	if _, err := os.Stat(filepath.Join(app.state, "updates")); !os.IsNotExist(err) {
		t.Error("the guarded UpdateDownload created the update stage directory")
	}
}

// Under RecompLauncher the launcher installs every release itself; an in-app update would
// replace files under it (#85). Every entry point must refuse before touching the network or
// creating the update stage, on every platform.
func TestRecompLauncherTurnsUpdaterOff(t *testing.T) {
	t.Setenv("RECOMPLAUNCHER", "1")
	app := &App{root: t.TempDir(), state: t.TempDir()}
	if app.updateStatus().Supported {
		t.Fatal("the update panel must be hidden when RecompLauncher started the launcher")
	}
	status := app.UpdateCheck()
	if status.State != "unsupported" || status.Error == "" {
		t.Errorf("UpdateCheck must refuse without touching the network: %+v", status)
	}
	if updaterPlatformSupported && status.Error != recompLauncherMessage {
		t.Errorf("UpdateCheck must say RecompLauncher updates the game, got %q", status.Error)
	}
	if status := app.UpdateDownload(); status.State != "unsupported" {
		t.Errorf("UpdateDownload must refuse: %+v", status)
	}
	if err := app.UpdateInstall(); err == nil {
		t.Error("UpdateInstall must refuse under RecompLauncher")
	}
	if _, err := os.Stat(filepath.Join(app.state, "updates")); !os.IsNotExist(err) {
		t.Error("the guarded UpdateDownload created the update stage directory")
	}
}
