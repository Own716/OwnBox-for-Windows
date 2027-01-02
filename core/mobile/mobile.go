// Package mobile is the gomobile-bound surface of OwnBoxCore for Android. It owns the pure
// official sing-box instance without desktop IPC, signal, or Xray sidecar wiring.
package mobile

import (
	"os"
	"runtime"

	C "github.com/sagernet/sing-box/constant"
	E "github.com/sagernet/sing/common/exceptions"

	// Pins the gomobile bind runtime in go.mod.
	_ "github.com/sagernet/gomobile"
)

type SetupOptions struct {
	BasePath    string
	WorkingPath string
	TempPath    string
	LogMaxLines int32
	Debug       bool
}

var (
	sBasePath    string
	sWorkingPath string
	sTempPath    string
	sDebug       bool
)

func Setup(options *SetupOptions) error {
	if options == nil {
		return E.New("nil setup options")
	}
	sBasePath = options.BasePath
	sWorkingPath = options.WorkingPath
	sTempPath = options.TempPath
	sDebug = options.Debug
	pump.setLimit(int(options.LogMaxLines))
	for _, dir := range []string{sBasePath, sWorkingPath, sTempPath} {
		if dir == "" {
			continue
		}
		if err := os.MkdirAll(dir, 0o755); err != nil {
			return E.Cause(err, "create ", dir)
		}
	}
	return nil
}

func Version() string {
	return C.Version
}

func GoVersion() string {
	return runtime.Version() + ", " + runtime.GOOS + "/" + runtime.GOARCH
}
