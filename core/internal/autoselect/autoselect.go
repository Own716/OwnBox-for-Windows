// Package autoselect finds a box's URLTest / Selector groups and applies the apps' actions to them.
// Adapted for official sing-box v1.15.0-beta.8 (which provides group.URLTest and group.Selector).
package autoselect

import (
	"time"

	"github.com/sagernet/sing-box/adapter"
	"github.com/sagernet/sing-box/protocol/group"
	"github.com/sagernet/sing/common"
	E "github.com/sagernet/sing/common/exceptions"
	N "github.com/sagernet/sing/common/network"
)

type MemberStatus struct {
	Tag             string
	Rank            int
	State           string
	Selected        bool
	SelectedUDP     bool
	Qualified       bool
	Active          bool
	AverageMs       int
	DeviationMs     int
	MinMs           int
	MaxMs           int
	Samples         int
	Failures        int
	Probes          int
	DialTotal       int
	DialFail        int
	LastOK          time.Time
	LastProbe       time.Time
	CooldownUntil   time.Time
	LastError       string
	Priority        int
	Streak          int
	LastFailure     time.Time
	FirstByteMs     int
	PassiveAnswered int
	PassiveFailed   int
	RecentAnswered  int
	RecentFailed    int
	SuspectUntil    time.Time
}

type Status struct {
	Tag              string
	Phase            string
	Selected         string
	SelectedUDP      string
	Pinned           string
	Strategy         string
	FailbackChecks   int
	FailbackDelay    time.Duration
	Passive          bool
	SitesRemembered  int
	Balance          bool
	BalanceMode      string
	Suspended        bool
	SuspendedSince   time.Time
	MembersTotal     int
	MembersProbed    int
	MembersAlive     int
	MembersQualified int
	MembersCooldown  int
	ProbesInFlight   int
	RoundsCompleted  int
	LastRoundAt      time.Time
	NextRoundAt      time.Time
	LastSwitchAt     time.Time
	LastSwitchReason string
	Members          []MemberStatus
}

// Group is the common interface implemented by wrapped official sing-box group outbounds.
type Group interface {
	Tag() string
	CheckOutbounds()
	SelectOutbound(member string) bool
	Status() Status
}

type urlTestGroup struct {
	g *group.URLTest
}

func (u urlTestGroup) Tag() string { return u.g.Tag() }

func (u urlTestGroup) CheckOutbounds() { u.g.CheckOutbounds() }

func (u urlTestGroup) SelectOutbound(_ string) bool { return false }

func (u urlTestGroup) Status() Status {
	all := u.g.All()
	selTCP := ""
	if ob := u.g.Selected(N.NetworkTCP); ob != nil {
		selTCP = ob.Tag()
	}
	selUDP := ""
	if ob := u.g.Selected(N.NetworkUDP); ob != nil {
		selUDP = ob.Tag()
	}
	members := make([]MemberStatus, 0, len(all))
	alive := 0
	for i, tag := range all {
		isTCP := tag == selTCP
		isUDP := tag == selUDP
		state := "unknown"
		if isTCP || isUDP {
			state = "selected"
			alive++
		}
		members = append(members, MemberStatus{
			Tag:         tag,
			Rank:        i + 1,
			State:       state,
			Selected:    isTCP,
			SelectedUDP: isUDP,
			Qualified:   isTCP || isUDP,
			Active:      isTCP || isUDP,
		})
	}
	return Status{
		Tag:              u.g.Tag(),
		Phase:            "active",
		Selected:         selTCP,
		SelectedUDP:      selUDP,
		Strategy:         "urltest",
		MembersTotal:     len(all),
		MembersAlive:     alive,
		MembersQualified: alive,
		Members:          members,
	}
}

type selectorGroup struct {
	g *group.Selector
}

func (s selectorGroup) Tag() string { return s.g.Tag() }

func (s selectorGroup) CheckOutbounds() {}

func (s selectorGroup) SelectOutbound(member string) bool {
	if member == "" {
		all := s.g.All()
		if len(all) == 0 {
			return false
		}
		member = all[0]
	}
	return s.g.SelectOutbound(member)
}

func (s selectorGroup) Status() Status {
	all := s.g.All()
	sel := ""
	if ob := s.g.Selected(N.NetworkTCP); ob != nil {
		sel = ob.Tag()
	}
	members := make([]MemberStatus, 0, len(all))
	for i, tag := range all {
		isSel := tag == sel
		state := "idle"
		if isSel {
			state = "selected"
		}
		members = append(members, MemberStatus{
			Tag:         tag,
			Rank:        i + 1,
			State:       state,
			Selected:    isSel,
			SelectedUDP: isSel,
			Qualified:   true,
			Active:      isSel,
		})
	}
	return Status{
		Tag:              s.g.Tag(),
		Phase:            "manual",
		Selected:         sel,
		SelectedUDP:      sel,
		Pinned:           sel,
		Strategy:         "selector",
		MembersTotal:     len(all),
		MembersAlive:     len(all),
		MembersQualified: len(all),
		Members:          members,
	}
}

// Of returns URLTest groups (and Selector groups if present) in config order.
func Of(outbounds adapter.OutboundManager) []Group {
	if outbounds == nil {
		return nil
	}
	var selectors []Group
	for _, ob := range outbounds.Outbounds() {
		switch typed := ob.(type) {
		case *group.URLTest:
			selectors = append(selectors, urlTestGroup{g: typed})
		case *group.Selector:
			selectors = append(selectors, selectorGroup{g: typed})
		}
	}
	return selectors
}

// Act: "recheck" re-probes every member now; "select" pins member on selector groups
// (official sing-box urltest groups do not support manual pinning).
func Act(selectors []Group, tag, action, member string) error {
	if len(selectors) == 0 {
		return E.New("no auto selector is running")
	}
	if tag != "" {
		selectors = common.Filter(selectors, func(selector Group) bool { return selector.Tag() == tag })
		if len(selectors) == 0 {
			return E.New("no auto selector with tag ", tag)
		}
	}
	switch action {
	case "recheck":
		for _, selector := range selectors {
			selector.CheckOutbounds()
		}
	case "select":
		for _, selector := range selectors {
			if !selector.SelectOutbound(member) {
				if _, isURLTest := selector.(urlTestGroup); isURLTest {
					return E.New("manual pin is not supported on official sing-box urltest group ", selector.Tag())
				}
				return E.New("no member ", member, " in group ", selector.Tag())
			}
		}
	default:
		return E.New("unknown auto selector action: ", action)
	}
	return nil
}
