package scan

import (
	"context"
	"errors"
	"fmt"
	"net"
	"net/netip"
	"sync"
	"time"

	M "github.com/sagernet/sing/common/metadata"
)

const (
	DNSProtocolDNSTT     = "dnstt"
	DNSProtocolMasterDNS = "masterdns"
	DNSProtocolXDNS      = "xdns"
)

const (
	dnsDefaultPort   = 53
	dnsTargetTimeout = 10 * time.Second
)

type DNSOptions struct {
	Enabled    bool   `json:"enabled"`
	Protocol   string `json:"protocol"`
	ConfigJSON string `json:"config_json"`
}

type dnsProbe func(ctx context.Context, egress Egress, server netip.AddrPort, result *Result) error

type dnsStageError struct {
	stage string
	err   error
}

func (e *dnsStageError) Error() string {
	return e.stage + ": " + e.err.Error()
}

func (e *dnsStageError) Unwrap() error {
	return e.err
}

func newDNSProbe(options DNSOptions) (dnsProbe, error) {
	switch options.Protocol {
	case DNSProtocolDNSTT:
		return nil, errors.New("dnstt probe is not supported by official sing-box core")
	case DNSProtocolMasterDNS:
		return nil, errors.New("masterdns probe is not supported by official sing-box core")
	case DNSProtocolXDNS:
		return nil, errors.New("xdns probe is not supported by official sing-box core")
	}
	return nil, fmt.Errorf("unsupported DNS tunnel protocol %q", options.Protocol)
}

func (r *probeRun) dnsTarget(ctx context.Context, target Target) Result {
	result := Result{Addr: target.Addr, Port: target.Port}
	port := target.Port
	if port == 0 {
		port = dnsDefaultPort
	}
	result.ProbePort = port
	display := DisplayTarget(target.Addr, port)
	r.session.emit(EventStart, PhaseDNS, display, 0, "")
	probeCtx, cancel := context.WithTimeout(ctx, dnsTargetTimeout)
	defer cancel()
	if err := r.plan.dns(probeCtx, r.egress, netip.AddrPortFrom(target.Addr.Unmap(), port), &result); err != nil {
		return r.fail(ctx, &result, PhaseDNS, display, err)
	}
	r.session.emit(EventOK, PhaseDNS, display, time.Duration(result.DNSMs)*time.Millisecond, "")
	result.Passed = true
	return result
}

func listenUDP(ctx context.Context, egress Egress, destination netip.Addr) (net.PacketConn, error) {
	controlFunc, err := egress.Control()
	if err != nil {
		return nil, err
	}
	network := "udp4"
	if destination.Unmap().Is6() {
		network = "udp6"
	}
	return (&net.ListenConfig{Control: controlFunc}).ListenPacket(ctx, network, "")
}

type egressDialer struct {
	egress Egress
}

func (d egressDialer) DialContext(ctx context.Context, network string, destination M.Socksaddr) (net.Conn, error) {
	if !destination.IsIP() {
		return nil, fmt.Errorf("unexpected destination %s", destination)
	}
	controlFunc, err := d.egress.Control()
	if err != nil {
		return nil, err
	}
	return (&net.Dialer{Control: controlFunc}).DialContext(ctx, network, destination.Unwrap().String())
}

func (d egressDialer) ListenPacket(ctx context.Context, destination M.Socksaddr) (net.PacketConn, error) {
	return listenUDP(ctx, d.egress, destination.Addr)
}

type recordingDialer struct {
	egressDialer
	access sync.Mutex
	err    error
}

func (d *recordingDialer) DialContext(ctx context.Context, network string, destination M.Socksaddr) (net.Conn, error) {
	conn, err := d.egressDialer.DialContext(ctx, network, destination)
	d.record(ctx, err)
	if err != nil {
		return nil, err
	}
	return &recordingConn{Conn: conn, ctx: ctx, dialer: d}, nil
}

func (d *recordingDialer) ListenPacket(ctx context.Context, destination M.Socksaddr) (net.PacketConn, error) {
	conn, err := d.egressDialer.ListenPacket(ctx, destination)
	d.record(ctx, err)
	if err != nil {
		return nil, err
	}
	return &recordingPacketConn{PacketConn: conn, ctx: ctx, dialer: d}, nil
}

type recordingConn struct {
	net.Conn
	ctx    context.Context
	dialer *recordingDialer
}

func (c *recordingConn) Write(p []byte) (int, error) {
	n, err := c.Conn.Write(p)
	c.dialer.record(c.ctx, err)
	return n, err
}

type recordingPacketConn struct {
	net.PacketConn
	ctx    context.Context
	dialer *recordingDialer
}

func (c *recordingPacketConn) WriteTo(p []byte, addr net.Addr) (int, error) {
	n, err := c.PacketConn.WriteTo(p, addr)
	c.dialer.record(c.ctx, err)
	return n, err
}

func (d *recordingDialer) record(ctx context.Context, err error) {
	if err == nil || ctx.Err() != nil {
		return
	}
	d.access.Lock()
	defer d.access.Unlock()
	if d.err == nil {
		d.err = err
	}
}
