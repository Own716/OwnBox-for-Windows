package fetch

import (
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
)

func TestDownload(t *testing.T) {
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		switch r.URL.Path {
		case "/start":
			http.Redirect(w, r, "/result", http.StatusFound)
		case "/result":
			if r.Referer() != "" {
				t.Error("leaked subscription URL")
			}
			io.WriteString(w, "ok")
		case "/stall":
			w.WriteHeader(http.StatusOK)
			w.(http.Flusher).Flush()
			<-r.Context().Done()
		}
	}))
	defer srv.Close()
	res, err := Open(t.Context(), Options{URL: srv.URL + "/start?key=private"})
	if err != nil {
		t.Fatal(err)
	}
	body, err := io.ReadAll(res.Body)
	res.Body.Close()
	if err != nil || string(body) != "ok" {
		t.Fatalf("redirect: %q %v", body, err)
	}
	res, err = Open(t.Context(), Options{URL: srv.URL + "/stall?key=private", IdleTimeout: 40 * time.Millisecond})
	if err != nil {
		t.Fatal(err)
	}
	_, err = io.ReadAll(res.Body)
	res.Body.Close()
	if err == nil || strings.Contains(err.Error(), "private") {
		t.Fatalf("idle timeout: %v", err)
	}
}

func TestInvalidURL(t *testing.T) {
	for _, url := range []string{"file:///private", "http://%xx/private"} {
		if _, err := Open(t.Context(), Options{URL: url}); err == nil || strings.Contains(err.Error(), "private") {
			t.Fatalf("invalid URL: %v", err)
		}
	}
	from, _ := http.NewRequest("GET", "https://example.invalid/private", nil)
	to, _ := http.NewRequest("GET", "http://example.invalid/result", nil)
	if checkRedirect(to, []*http.Request{from}) == nil {
		t.Fatal("allowed HTTPS downgrade")
	}
}
