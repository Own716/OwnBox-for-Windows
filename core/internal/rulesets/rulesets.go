// Package rulesets triggers remote rule-set updates for a running box.
// Adapted for official sing-box v1.15.0-beta.8, where adapter.Router exposes RuleSet(tag)
// and remote rule-sets update automatically on their configured update_interval.
package rulesets

import (
	"context"
	"fmt"
	"io"
	"net/http"
	"slices"
	"strings"
	"sync"
	"time"

	"github.com/sagernet/sing-box/adapter"
	C "github.com/sagernet/sing-box/constant"
	"github.com/sagernet/sing-box/option"
	"github.com/sagernet/sing/service"
)

const (
	updateTimeout     = 60 * time.Second
	updateConcurrency = 5
)

type remoteRuleSetEntry struct {
	tag string
	url string
}

type remoteSetList struct {
	sets []remoteRuleSetEntry
}

// Register stores the configured remote rule-sets on ctx so UpdateAll can refresh cached entries.
func Register(ctx context.Context, sets []option.RuleSet) {
	var remotes []remoteRuleSetEntry
	for _, s := range sets {
		if s.Type != C.RuleSetTypeRemote || s.RemoteOptions.URL == "" {
			continue
		}
		for _, tag := range s.Tag {
			if tag == "" {
				continue
			}
			remotes = append(remotes, remoteRuleSetEntry{
				tag: tag,
				url: strings.ReplaceAll(s.RemoteOptions.URL, C.RuleSetTagPlaceholder, tag),
			})
		}
	}
	if len(remotes) == 0 {
		return
	}
	service.MustRegister(ctx, &remoteSetList{sets: remotes})
}

func UpdateAll(ctx context.Context, router adapter.Router) (updated int32, errorText string) {
	if router == nil {
		return 0, "no router is running"
	}
	return UpdateAllWithContext(ctx, ctx, router)
}

// UpdateAllWithContext refreshes cached remote rule-sets registered on boxCtx.
// Official sing-box updates live RemoteRuleSet instances on its own background scheduler;
// this downloads fresh copies into adapter.CacheFile when available and validates HTTP reachability.
func UpdateAllWithContext(reqCtx context.Context, boxCtx context.Context, router adapter.Router) (updated int32, errorText string) {
	if router == nil {
		return 0, "no router is running"
	}
	list := service.PtrFromContext[remoteSetList](boxCtx)
	if list == nil || len(list.sets) == 0 {
		return 0, ""
	}
	cacheFile := service.FromContext[adapter.CacheFile](boxCtx)
	ctx, cancel := context.WithTimeout(reqCtx, updateTimeout)
	defer cancel()

	var resultMu sync.Mutex
	var failures []string
	slots := make(chan struct{}, updateConcurrency)
	var wg sync.WaitGroup
	client := &http.Client{Timeout: updateTimeout / 2}

	for _, rs := range list.sets {
		rs := rs
		wg.Add(1)
		go func() {
			defer wg.Done()
			slots <- struct{}{}
			defer func() { <-slots }()

			req, err := http.NewRequestWithContext(ctx, http.MethodGet, rs.url, nil)
			if err != nil {
				resultMu.Lock()
				failures = append(failures, rs.tag+": "+err.Error())
				resultMu.Unlock()
				return
			}
			resp, err := client.Do(req)
			if err != nil {
				resultMu.Lock()
				failures = append(failures, rs.tag+": "+err.Error())
				resultMu.Unlock()
				return
			}
			defer resp.Body.Close()
			if resp.StatusCode != http.StatusOK {
				resultMu.Lock()
				failures = append(failures, fmt.Sprintf("%s: unexpected status %s", rs.tag, resp.Status))
				resultMu.Unlock()
				return
			}
			body, err := io.ReadAll(io.LimitReader(resp.Body, 32<<20))
			if err != nil {
				resultMu.Lock()
				failures = append(failures, rs.tag+": "+err.Error())
				resultMu.Unlock()
				return
			}
			if cacheFile != nil {
				if err := cacheFile.SaveRuleSet(rs.tag, &adapter.SavedBinary{
					Content:     body,
					LastUpdated: time.Now(),
					LastEtag:    resp.Header.Get("Etag"),
				}); err != nil {
					resultMu.Lock()
					failures = append(failures, rs.tag+": "+err.Error())
					resultMu.Unlock()
					return
				}
			}
			resultMu.Lock()
			updated++
			resultMu.Unlock()
		}()
	}
	wg.Wait()
	slices.Sort(failures)
	return updated, strings.Join(failures, "\n")
}
