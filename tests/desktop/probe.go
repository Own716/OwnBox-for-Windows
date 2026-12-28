package main

import (
	"context"
	"fmt"
	box "github.com/sagernet/sing-box"
	"github.com/sagernet/sing-box/adapter"
	"github.com/sagernet/sing-box/include"
	"github.com/sagernet/sing-box/option"
	"github.com/sagernet/sing-tun"
	"github.com/sagernet/sing/common/json"
	"github.com/sagernet/sing/common/logger"
	"github.com/sagernet/sing/service"
	"os"
	"time"
)

// No network change monitor, VPN, interface discovery or device privileges in this loopback test.
type localPlatform struct{ adapter.PlatformInterface }

func (localPlatform) Initialize(adapter.NetworkManager) error  { return nil }
func (localPlatform) UsePlatformDefaultInterfaceMonitor() bool { return true }
func (localPlatform) CreateDefaultInterfaceMonitor(logger.Logger) tun.DefaultInterfaceMonitor {
	return nil
}
func (localPlatform) UsePlatformAutoDetectInterfaceControl() bool { return false }
func (localPlatform) UsePlatformNetworkInterfaces() bool          { return false }
func (localPlatform) UsePlatformConnectionOwnerFinder() bool      { return false }
func (localPlatform) UsePlatformNeighborResolver() bool           { return false }
func (localPlatform) UsePlatformWIFIMonitor() bool                { return false }
func (localPlatform) UsePlatformNotification() bool               { return false }
func (localPlatform) UsePlatformInterface() bool                  { return false }
func (localPlatform) UnderNetworkExtension() bool                 { return false }
func (localPlatform) UnderAppStore() bool                         { return false }
func (localPlatform) NetworkExtensionIncludeAllNetworks() bool    { return false }
func main() {
	ctx := box.Context(context.Background(), include.InboundRegistry(), include.OutboundRegistry(), include.EndpointRegistry(), include.DNSTransportRegistry(), include.ServiceRegistry(), include.CertificateProviderRegistry())
	ctx = service.ContextWith[adapter.PlatformInterface](ctx, localPlatform{})
	content, e := os.ReadFile(os.Args[1])
	if e != nil {
		panic(e)
	}
	options, e := json.UnmarshalExtendedContext[option.Options](ctx, content)
	if e != nil {
		panic(e)
	}
	b, e := box.New(box.Options{Context: ctx, Options: options})
	if e != nil {
		panic(e)
	}
	if e = b.Start(); e != nil {
		panic(e)
	}
	defer b.Close()
	fmt.Println("READY")
	time.Sleep(90 * time.Second)
}
