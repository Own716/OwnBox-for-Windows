// Package testenv builds what a probe batch runs against: the running box or a throwaway sing-box box.
package testenv

import (
	"cmp"
	"sync"

	"OwnBoxCore/internal/probe"

	"github.com/sagernet/sing-box/option"
)

type Env[B probe.Box] struct {
	Box   B
	Tags  []string
	close func()
}

func (e *Env[B]) Close() {
	e.close()
}

// Current measures the running box, through "proxy" when it has one, and owns nothing.
func Current[B probe.Box](box B, tags []string, useDefaultOutbound bool) *Env[B] {
	outTags := tags
	if _, exists := box.Outbound().Outbound("proxy"); exists {
		outTags = []string{"proxy"}
	} else {
		useDefaultOutbound = true
	}
	if useDefaultOutbound {
		outTags = []string{box.Outbound().Default().Tag()}
	}
	return &Env[B]{Box: box, Tags: outTags, close: func() {}}
}

type Request struct {
	Tags               []string
	UseDefaultOutbound bool
	BoxRunning         bool
}

// The cache files that test boxes have open. A second box on one file waits ten seconds for it and then fails to start.
var openCacheFiles sync.Map

// Takes away what the running box or another test box can hold; release frees the cache file again.
func isolate(options *option.Options, boxRunning bool) (release func()) {
	release = func() {}
	experimental := options.Experimental
	if experimental == nil {
		return release
	}
	// The API stays without its address: the core takes the Clash mode from it.
	if experimental.ClashAPI != nil {
		experimental.ClashAPI.ExternalController = ""
	}
	if experimental.V2RayAPI != nil {
		experimental.V2RayAPI.Listen = ""
	}
	if experimental.CacheFile == nil || !experimental.CacheFile.Enabled {
		return release
	}
	if !boxRunning {
		path := cmp.Or(experimental.CacheFile.Path, "cache.db")
		if _, open := openCacheFiles.LoadOrStore(path, true); !open {
			return func() { openCacheFiles.Delete(path) }
		}
	}
	experimental.CacheFile = nil
	return release
}

func Prepare[B probe.Box](request Request, build func(isolate func(*option.Options)) (B, func(), error)) (*Env[B], error) {
	releaseCacheFile := func() {}
	box, closeBox, err := build(func(options *option.Options) {
		releaseCacheFile = isolate(options, request.BoxRunning)
	})
	if err != nil {
		releaseCacheFile()
		return nil, err
	}

	outTags := request.Tags
	if request.UseDefaultOutbound {
		outTags = []string{box.Outbound().Default().Tag()}
	}
	return &Env[B]{
		Box:  box,
		Tags: outTags,
		close: func() {
			closeBox()
			releaseCacheFile()
		},
	}, nil
}
