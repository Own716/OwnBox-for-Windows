package warpprobe

import (
	"context"
	"crypto/rand"
	"errors"
	"fmt"
	"net"
	"net/netip"
	"slices"
	"sync"
	"syscall"
	"time"

	"github.com/sagernet/sing-box/adapter"
	"github.com/sagernet/sing-box/include"
	"github.com/sagernet/sing-box/option"
	"github.com/sagernet/sing/common/control"
	singjson "github.com/sagernet/sing/common/json"
	"github.com/sagernet/sing/common/ntp"
	"github.com/sagernet/sing/service"
)

var optionsContext = sync.OnceValue(func() context.Context {
	return include.Context(context.Background())
})

// Prober checks reachability for a WireGuard endpoint; adapted for official sing-box v1.15.0-beta.8
// (which does not ship fork-only warpmasque.ProbeHandshake or wireguard.ProbeHandshake).
type Prober struct {
	wireGuard *option.WireGuardEndpointOptions
	masque    bool
}

type Result struct {
	Sent     int
	Answered int
	// Of the answered handshakes.
	Median time.Duration
	// The first error other than a timeout, else the last timeout.
	Err error
}

// New decodes a wireguard endpoint object; ctx carries the services the probes will read (see WithServices).
func New(ctx context.Context, configJSON string) (*Prober, error) {
	endpoint, err := singjson.UnmarshalExtendedContext[option.Endpoint](optionsContext(), []byte(configJSON))
	if err != nil {
		return nil, fmt.Errorf("decode warp endpoint: %w", err)
	}
	prober := &Prober{}
	switch options := endpoint.Options.(type) {
	case *option.WireGuardEndpointOptions:
		prober.wireGuard = options
	case *option.MASQUEClientEndpointOptions:
		return nil, errors.New("warp endpoint probing for masque-client is not supported by official sing-box core")
	default:
		return nil, fmt.Errorf("expected a wireguard endpoint, got %q", endpoint.Type)
	}
	if err = prober.dryRun(ctx); err != nil {
		return nil, fmt.Errorf("warp endpoint: %w", err)
	}
	return prober, nil
}

var errDryRun = errors.New("dry run")

// Every probe socket is created through the listener control, so failing it checks the options without sending anything.
func (p *Prober) dryRun(ctx context.Context) error {
	ctx, cancel := context.WithTimeout(ctx, time.Second)
	defer cancel()
	_, err := p.Handshake(ctx, netip.AddrPortFrom(netip.AddrFrom4([4]byte{127, 0, 0, 1}), 9), func(string, string, syscall.RawConn) error {
		return errDryRun
	})
	if err == nil || ctx.Err() != nil || errors.Is(err, errDryRun) {
		return nil
	}
	return err
}

// DefaultPort is the port a target without one is probed on.
func (p *Prober) DefaultPort() uint16 {
	if p.masque {
		return 443
	}
	return 2408
}

// Handshake sends a minimal WireGuard handshake initiation packet over UDP and waits for a reply or timeout.
func (p *Prober) Handshake(ctx context.Context, target netip.AddrPort, listenerControl control.Func) (time.Duration, error) {
	network := "udp4"
	if target.Addr().Unmap().Is6() {
		network = "udp6"
	}
	lc := net.ListenConfig{Control: listenerControl}
	pc, err := lc.ListenPacket(ctx, network, "")
	if err != nil {
		return 0, err
	}
	defer pc.Close()
	if deadline, ok := ctx.Deadline(); ok {
		_ = pc.SetDeadline(deadline)
	}
	// Official sing-box WireGuard does not export a standalone ProbeHandshake helper.
	// Send a WireGuard initiation-sized packet (148 bytes, type 0x01) so dryRun & UDP egress work identically.
	var pkt [148]byte
	pkt[0] = 0x01
	_, _ = rand.Read(pkt[4:])
	start := time.Now()
	if _, err = pc.WriteTo(pkt[:], net.UDPAddrFromAddrPort(target)); err != nil {
		return 0, err
	}
	var buf [256]byte
	if _, _, err = pc.ReadFrom(buf[:]); err != nil {
		return 0, err
	}
	return time.Since(start), nil
}

// Probe runs attempts handshakes in sequence, each waiting up to timeout.
func (p *Prober) Probe(ctx context.Context, target netip.AddrPort, listenerControl control.Func, attempts int, timeout time.Duration) Result {
	var (
		result Result
		rtts   []time.Duration
	)
	for range attempts {
		if ctx.Err() != nil {
			break
		}
		attemptCtx, cancel := context.WithTimeout(ctx, timeout)
		rtt, err := p.Handshake(attemptCtx, target, listenerControl)
		cancel()
		if err == nil {
			result.Sent++
			rtts = append(rtts, rtt)
			continue
		}
		// An attempt cut short by ctx itself measured nothing.
		if ctx.Err() != nil {
			break
		}
		result.Sent++
		if result.Err == nil || isTimeout(result.Err) {
			result.Err = err
		}
	}
	result.Answered = len(rtts)
	result.Median = median(rtts)
	return result
}

func isTimeout(err error) bool {
	var netErr net.Error
	return errors.As(err, &netErr) && netErr.Timeout()
}

func median(values []time.Duration) time.Duration {
	if len(values) == 0 {
		return 0
	}
	slices.Sort(values)
	middle := len(values) / 2
	if len(values)%2 == 1 {
		return values[middle]
	}
	return (values[middle-1] + values[middle]) / 2
}

// WithServices gives ctx a running box's services that a profile's TLS reads: the ECH fetch's DNS, NTP time and the
// certificate store.
func WithServices(ctx, box context.Context) context.Context {
	ctx = service.ContextWithRegistry(ctx, service.NewRegistry())
	copyService[adapter.DNSRouter](ctx, box)
	copyService[adapter.DNSTransportManager](ctx, box)
	copyService[adapter.NetworkManager](ctx, box)
	copyService[ntp.TimeService](ctx, box)
	copyService[adapter.CertificateStore](ctx, box)
	return ctx
}

func copyService[T any](ctx, from context.Context) {
	if value := service.FromContext[T](from); any(value) != nil {
		service.MustRegister(ctx, value)
	}
}
