package rpc

import "OwnBoxCore/internal/elevation"

func isElevated() bool {
	return elevation.Elevated()
}
