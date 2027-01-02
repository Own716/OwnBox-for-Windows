package probe

import "time"

// Kept for shared probe timing logic; pure official sing-box has no Xray sidecar or DNS tunnel startup overhead.
const (
	DNSTunnelStartupTimeout = 30 * time.Second
	MasterDNSStartupTimeout = 90 * time.Second
)

func routeProbeTimeout(_ Box, _ string, timeout time.Duration) (regular, startup time.Duration) {
	return timeout, 0
}
