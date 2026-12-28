// Package main installs a verified portable build. It has no network client.
package main

import (
	"archive/zip"
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
)

func packagePath(name string) bool {
	if !filepath.IsLocal(name) || strings.ContainsAny(name, "\\:") || filepath.ToSlash(filepath.Clean(name)) != name {
		return false
	}
	for _, part := range strings.Split(name, "/") {
		if strings.TrimRight(part, ". ") != part {
			return false
		}
	}
	dir, file, child := strings.Cut(name, "/")
	if !child {
		switch name {
		case "OwnBox.exe", "OwnBoxCore.exe", "updater.exe", "LICENSE.txt", "PE-check.txt", "README.txt", "SHA256SUMS.txt", "qt.conf":
			return true
		}
		return strings.HasSuffix(name, ".dll")
	}
	if strings.Contains(file, "/") {
		return false
	}
	switch dir {
	case "styles", "imageformats", "networkinformation", "iconengines", "platforms", "tls":
		return strings.HasSuffix(file, ".dll")
	case "rule-sets":
		return strings.HasSuffix(file, ".srs")
	case "translations":
		return strings.HasSuffix(file, ".qm")
	case "licenses":
		return true
	}
	return false
}

func stage(root *os.Root, packageFile, expected, dir string) ([]string, error) {
	f, err := root.Open(packageFile)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	sum := sha256.New()
	n, err := io.Copy(sum, io.LimitReader(f, (192<<20)+1))
	if err != nil || n > 192<<20 || hex.EncodeToString(sum.Sum(nil)) != expected {
		return nil, errors.New("update checksum mismatch")
	}
	archive, err := zip.NewReader(f, n)
	if err != nil {
		return nil, err
	}
	if len(archive.File) > 4096 {
		return nil, errors.New("too many archive entries")
	}
	var files []string
	seen := map[string]bool{}
	var remaining uint64 = 512 << 20
	for _, entry := range archive.File {
		if entry.FileInfo().IsDir() {
			continue
		}
		name, ok := strings.CutPrefix(entry.Name, "OwnBox/")
		key := strings.ToLower(name)
		if !ok || !packagePath(name) || !entry.Mode().IsRegular() || seen[key] || entry.UncompressedSize64 > remaining {
			return nil, fmt.Errorf("unsupported update entry %q", entry.Name)
		}
		remaining -= entry.UncompressedSize64
		seen[key] = true
		name = filepath.FromSlash(name)
		path := filepath.Join(dir, name)
		if err := root.MkdirAll(filepath.Dir(path), 0700); err != nil {
			return nil, err
		}
		src, err := entry.Open()
		if err != nil {
			return nil, err
		}
		dst, err := root.OpenFile(path, os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0700)
		if err != nil {
			src.Close()
			return nil, err
		}
		written, err := io.Copy(dst, io.LimitReader(src, int64(entry.UncompressedSize64)+1))
		err = errors.Join(err, src.Close(), dst.Close())
		if err != nil || uint64(written) != entry.UncompressedSize64 {
			return nil, errors.New("incomplete update")
		}
		files = append(files, name)
	}
	for _, required := range []string{"ownbox.exe", "ownboxcore.exe", "updater.exe", "platforms/qwindows.dll"} {
		if !seen[required] {
			return nil, fmt.Errorf("missing %s", required)
		}
	}
	return files, nil
}

// Work on the same volume. Each original is moved aside before replacement.
// Keep the recovery folder intact if a rollback itself encounters an error.
func install(dir, archive, hash string) error {
	root, err := os.OpenRoot(dir)
	if err != nil {
		return err
	}
	defer root.Close()
	tmp, err := os.MkdirTemp(dir, "OwnBox-recovery-")
	if err != nil {
		return err
	}
	base := filepath.Base(tmp)
	keep := false
	defer func() {
		if !keep {
			_ = root.RemoveAll(base)
		}
	}()
	files, err := stage(root, archive, hash, filepath.Join(base, "new"))
	if err != nil {
		return err
	}
	type change struct {
		name, original string
		installed      bool
	}
	var changes []change
	replace := func(name string) error {
		parent := filepath.Dir(name)
		if parent != "." {
			if err := root.MkdirAll(parent, 0700); err != nil {
				return err
			}
			if info, err := root.Lstat(parent); err != nil || !info.IsDir() {
				return errors.New("invalid package folder")
			}
		}
		old := ""
		if info, err := root.Lstat(name); err == nil {
			if !info.Mode().IsRegular() {
				return errors.New("invalid install destination")
			}
			old = filepath.Join(base, "old", name)
			if err := root.MkdirAll(filepath.Dir(old), 0700); err != nil {
				return err
			}
			if err := root.Rename(name, old); err != nil {
				return err
			}
		} else if !os.IsNotExist(err) {
			return err
		}
		changes = append(changes, change{name, old, false})
		if err := root.Rename(filepath.Join(base, "new", name), name); err != nil {
			return err
		}
		changes[len(changes)-1].installed = true
		return nil
	}
	for _, name := range files {
		if err := replace(name); err != nil {
			var rollback error
			for i := len(changes) - 1; i >= 0; i-- {
				ch := changes[i]
				if ch.installed {
					rollback = errors.Join(rollback, root.Remove(ch.name))
				}
				if ch.original != "" {
					rollback = errors.Join(rollback, root.Rename(ch.original, ch.name))
				}
			}
			keep = rollback != nil
			if keep {
				return fmt.Errorf("recovery files: %s: %w", tmp, errors.Join(err, rollback))
			}
			return err
		}
	}
	return nil
}
