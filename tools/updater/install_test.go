package main

import (
	"archive/zip"
	"crypto/sha256"
	"fmt"
	"os"
	"path/filepath"
	"testing"
)

func TestUpdate(t *testing.T) {
	for _, test := range []string{"ok", "rollback", "bad-hash", "../escape", "settings.db", "OwnBox.EXE", "../OwnBox/../bad", "licenses/../data", "tls/extra:stream.dll", "missing-core"} {
		t.Run(test, func(t *testing.T) {
			dir := t.TempDir()
			save := func(name string) {
				t.Helper()
				if err := os.WriteFile(filepath.Join(dir, name), []byte("old"), 0600); err != nil {
					t.Fatal(err)
				}
			}
			save("OwnBox.exe")
			save("settings.db")
			if test == "rollback" {
				if err := os.Mkdir(filepath.Join(dir, "updater.exe"), 0700); err != nil {
					t.Fatal(err)
				}
			}
			files := []string{"OwnBox.exe", "OwnBoxCore.exe", "updater.exe", "platforms/qwindows.dll"}
			switch test {
			case "ok", "rollback", "bad-hash":
			case "missing-core":
				files = append(files[:1], files[2:]...)
			default:
				files = append(files, test)
			}
			path := filepath.Join(dir, "package.zip")
			f, err := os.Create(path)
			if err != nil {
				t.Fatal(err)
			}
			w := zip.NewWriter(f)
			for _, name := range files {
				a, err := w.Create("OwnBox/" + name)
				if err != nil {
					t.Fatal(err)
				}
				if _, err := a.Write([]byte("new")); err != nil {
					t.Fatal(err)
				}
			}
			if err := w.Close(); err != nil {
				t.Fatal(err)
			}
			if err := f.Close(); err != nil {
				t.Fatal(err)
			}
			data, err := os.ReadFile(path)
			if err != nil {
				t.Fatal(err)
			}
			hash := fmt.Sprintf("%x", sha256.Sum256(data))
			if test == "bad-hash" {
				hash = "invalid"
			}
			err = install(dir, "package.zip", hash)
			if (err == nil) != (test == "ok") {
				t.Fatalf("unexpected result: %v", err)
			}
			expected := "old"
			if test == "ok" {
				expected = "new"
			} else if _, err := os.Stat(filepath.Join(dir, "OwnBoxCore.exe")); !os.IsNotExist(err) {
				t.Fatal("new core left behind")
			}
			app, _ := os.ReadFile(filepath.Join(dir, "OwnBox.exe"))
			cfg, _ := os.ReadFile(filepath.Join(dir, "settings.db"))
			if string(app) != expected || string(cfg) != "old" {
				t.Fatal("unexpected application or config change")
			}
		})
	}
}

func TestPackage(t *testing.T) {
	path := os.Getenv("OWNBOX_TEST_PACKAGE")
	if path == "" {
		t.Skip("no release zip supplied")
	}
	dir := t.TempDir()
	apply := func(src string) {
		t.Helper()
		data, err := os.ReadFile(src)
		if err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(filepath.Join(dir, "release.zip"), data, 0600); err != nil {
			t.Fatal(err)
		}
		if err := install(dir, "release.zip", fmt.Sprintf("%x", sha256.Sum256(data))); err != nil {
			t.Fatal(err)
		}
	}
	if old := os.Getenv("OWNBOX_OLD_PACKAGE"); old != "" {
		apply(old)
	}
	if err := os.MkdirAll(filepath.Join(dir, "config"), 0700); err != nil {
		t.Fatal(err)
	}
	config := filepath.Join(dir, "config", "ownbox.db")
	if err := os.WriteFile(config, []byte("saved user data"), 0600); err != nil {
		t.Fatal(err)
	}
	apply(path)
	data, err := os.ReadFile(config)
	if err != nil || string(data) != "saved user data" {
		t.Fatalf("configuration lost: %v", err)
	}
	for _, file := range []string{"OwnBox.exe", "OwnBoxCore.exe", "Qt6Widgets.dll", "platforms/qwindows.dll", "wintun.dll", "libcronet.dll", "rule-sets/geoip-cn.srs"} {
		stat, err := os.Stat(filepath.Join(dir, file))
		if err != nil || !stat.Mode().IsRegular() || stat.Size() == 0 {
			t.Fatalf("missing %s: %v", file, err)
		}
	}
}
