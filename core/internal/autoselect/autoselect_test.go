package autoselect

import (
	"testing"
)

type fakeSelector struct {
	tag, member string
	checks      int
}

func (s *fakeSelector) Tag() string     { return s.tag }
func (s *fakeSelector) CheckOutbounds() { s.checks++ }
func (s *fakeSelector) SelectOutbound(m string) bool {
	if m != "" && m != "member" {
		return false
	}
	s.member = m
	return true
}
func (s *fakeSelector) Status() Status {
	return Status{Tag: s.tag, Selected: s.member, Strategy: "urltest"}
}

func TestSelect(t *testing.T) {
	a, b := &fakeSelector{tag: "a"}, &fakeSelector{tag: "b"}
	all := []Group{a, b}
	if err := Act(all, "b", "select", "member"); err != nil || a.member != "" || b.member != "member" {
		t.Fatalf("targeted select: %v", err)
	}
	if err := Act(all, "b", "select", "missing"); err == nil || b.member != "member" {
		t.Fatal("invalid member changed selection")
	}
	if err := Act(all, "", "recheck", ""); err != nil || a.checks != 1 || b.checks != 1 {
		t.Fatalf("recheck: %v", err)
	}
	if err := Act(all, "b", "select", ""); err != nil || b.member != "" {
		t.Fatalf("back to automatic: %v", err)
	}
	if Act(nil, "", "recheck", "") == nil || Act(all, "missing", "select", "") == nil || Act(all, "a", "bad", "") == nil {
		t.Fatal("invalid request succeeded")
	}
}
