package main

import (
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"strconv"
	"syscall"
	"unsafe"
)

func run() error {
	if len(os.Args) != 4 || !regexp.MustCompile("^OwnBox-update-[a-zA-Z0-9]+[.]zip$").MatchString(os.Args[1]) {
		return errors.New("请从应用内检查更新。")
	}
	own, err := os.Executable()
	if err != nil {
		return err
	}
	dir := filepath.Dir(own)
	pid, err := strconv.ParseUint(os.Args[3], 10, 32)
	if err != nil || pid == 0 {
		return errors.New("invalid application PID")
	}
	process, err := syscall.OpenProcess(syscall.SYNCHRONIZE, false, uint32(pid))
	if err == nil {
		defer syscall.CloseHandle(process)
		status, err := syscall.WaitForSingleObject(process, 60000)
		if err != nil || status != syscall.WAIT_OBJECT_0 {
			return errors.New("等待程序退出超时。")
		}
	} else if err != syscall.Errno(87) { // The process may already have exited.
		return err
	}
	if err := install(dir, os.Args[1], os.Args[2]); err != nil {
		return err
	}
	_ = os.Remove(filepath.Join(dir, os.Args[1]))
	app := exec.Command(filepath.Join(dir, "OwnBox.exe"))
	app.Dir = dir
	return app.Start()
}

func main() {
	if err := run(); err != nil {
		message, _ := syscall.UTF16PtrFromString("未能完成更新。请检查安装目录后重试。\n" + err.Error())
		title, _ := syscall.UTF16PtrFromString("OwnBox")
		syscall.NewLazyDLL("user32.dll").NewProc("MessageBoxW").Call(0, uintptr(unsafe.Pointer(message)), uintptr(unsafe.Pointer(title)), 0x10)
		os.Exit(1)
	}
}
