package rpc

import (
	"context"
	"sync"

	"OwnBoxCore/gen"
	"OwnBoxCore/internal/boxmain"

	"github.com/gofrs/uuid/v5"
	"github.com/sagernet/sing-box/common/trafficcontrol"
	"github.com/sagernet/sing/common/observable"
	"github.com/sagernet/sing/service"
)

// outboundTrafficTracker accumulates per-outbound bytes using official sing-box trafficcontrol events
// (official v1.15.0-beta.8 exposes Manager.Total() globally rather than fork-only TotalOutbound(tag)).
type outboundTrafficTracker struct {
	manager      *trafficcontrol.Manager
	subscription observable.Subscription[trafficcontrol.ConnectionEvent]
	mu           sync.Mutex
	active       map[uuid.UUID]*trafficcontrol.TrackerMetadata
	closedUps    map[string]int64
	closedDowns  map[string]int64
	reportedUps  map[string]int64
	reportedDown map[string]int64
}

func watchTraffic(box *boxmain.Box) *outboundTrafficTracker {
	manager := service.PtrFromContext[trafficcontrol.Manager](box.Context())
	if manager == nil {
		return nil
	}
	sub, done, err := manager.SubscribeEvents()
	if err != nil {
		return nil
	}
	tracker := &outboundTrafficTracker{
		manager:      manager,
		subscription: sub,
		active:       make(map[uuid.UUID]*trafficcontrol.TrackerMetadata),
		closedUps:    make(map[string]int64),
		closedDowns:  make(map[string]int64),
		reportedUps:  make(map[string]int64),
		reportedDown: make(map[string]int64),
	}
	for _, m := range manager.Connections() {
		tracker.active[m.ID] = m
	}
	for _, m := range manager.ClosedConnections() {
		if m.Outbound != "" {
			tracker.closedUps[m.Outbound] += m.Upload.Load()
			tracker.closedDowns[m.Outbound] += m.Download.Load()
		}
	}
	go tracker.drain(done)
	return tracker
}

func (t *outboundTrafficTracker) close() {
	if t != nil {
		t.manager.UnSubscribeEvents(t.subscription)
	}
}

func (t *outboundTrafficTracker) drain(done <-chan struct{}) {
	for {
		select {
		case <-done:
			return
		case ev := <-t.subscription:
			t.mu.Lock()
			if ev.Type == trafficcontrol.ConnectionEventNew {
				t.active[ev.ID] = ev.Metadata
			} else if ev.Type == trafficcontrol.ConnectionEventClosed {
				delete(t.active, ev.ID)
				if ev.Metadata != nil && ev.Metadata.Outbound != "" {
					t.closedUps[ev.Metadata.Outbound] += ev.Metadata.Upload.Load()
					t.closedDowns[ev.Metadata.Outbound] += ev.Metadata.Download.Load()
				}
			}
			t.mu.Unlock()
		}
	}
}

func (t *outboundTrafficTracker) deltas() (map[string]int64, map[string]int64) {
	ups := make(map[string]int64)
	downs := make(map[string]int64)
	if t == nil {
		return ups, downs
	}
	curUp := make(map[string]int64)
	curDown := make(map[string]int64)
	t.mu.Lock()
	defer t.mu.Unlock()
	for tag, v := range t.closedUps {
		curUp[tag] += v
	}
	for tag, v := range t.closedDowns {
		curDown[tag] += v
	}
	for _, m := range t.manager.Connections() {
		if m.Outbound != "" {
			curUp[m.Outbound] += m.Upload.Load()
			curDown[m.Outbound] += m.Download.Load()
		}
	}
	for tag, total := range curUp {
		if delta := total - t.reportedUps[tag]; delta > 0 {
			ups[tag] = delta
			t.reportedUps[tag] = total
		}
	}
	for tag, total := range curDown {
		if delta := total - t.reportedDown[tag]; delta > 0 {
			downs[tag] = delta
			t.reportedDown[tag] = total
		}
	}
	return ups, downs
}

func (s *server) QueryStats(ctx context.Context, in *gen.EmptyReq) (out *gen.QueryStatsResp, err error) {
	out = &gen.QueryStatsResp{
		Ups:   make(map[string]int64),
		Downs: make(map[string]int64),
	}
	stateMu.RLock()
	tracker := trafficTracker
	stateMu.RUnlock()
	if tracker != nil {
		out.Ups, out.Downs = tracker.deltas()
	}
	return
}

