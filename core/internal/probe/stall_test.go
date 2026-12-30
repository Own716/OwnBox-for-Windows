package probe

import (
	"context"
	"io"
	"net/http"
	"strings"
	"testing"
	"testing/synctest"
	"time"
)

type silentBody struct{ ctx context.Context }

func (s silentBody) Read([]byte) (int, error) {
	<-s.ctx.Done()
	return 0, s.ctx.Err()
}

type probeTransport func(*http.Request) (*http.Response, error)

func (rt probeTransport) RoundTrip(r *http.Request) (*http.Response, error) { return rt(r) }

func TestStall(t *testing.T) {
	for _, test := range []struct {
		name                  string
		first, second, status int
		deadline              time.Duration
		stalled               bool
	}{
		{"full", stallLoadSize, 0, 206, stallTimeout, false},
		{"both freeze", 16384, 16384, 206, stallTimeout, true},
		{"second delivers", 16384, stallLoadSize, 206, stallTimeout, false},
		{"refused", 0, 0, 403, stallTimeout, false},
		{"headers only", 0, 0, 206, stallTimeout, true},
		{"cancelled", 16384, 0, 206, time.Second, false},
	} {
		t.Run(test.name, func(t *testing.T) {
			synctest.Test(t, func(t *testing.T) {
				ctx, cancel := context.WithTimeout(t.Context(), test.deadline)
				defer cancel()
				rt := probeTransport(func(r *http.Request) (*http.Response, error) {
					n := test.first
					if r.URL.String() == stallURLs[1] {
						n = test.second
					}
					body := io.NopCloser(io.MultiReader(strings.NewReader(strings.Repeat("x", n)), silentBody{r.Context()}))
					return &http.Response{StatusCode: test.status, Body: body}, nil
				})
				c := stallCheck{batch: &stallBatch{loading: 1}, client: &http.Client{Transport: rt}}
				if got := c.run(ctx); got != test.stalled {
					t.Fatalf("stalled = %v, want %v", got, test.stalled)
				}
			})
		})
	}
}
