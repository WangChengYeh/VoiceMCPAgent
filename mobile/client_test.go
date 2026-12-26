package mobile

import (
	"context"
	"encoding/json"
	"testing"
	"time"
)

func snapshot(t *testing.T, c *Client) state {
	t.Helper()
	var s state
	if err := json.Unmarshal([]byte(c.StatusJSON()), &s); err != nil {
		t.Fatal(err)
	}
	return s
}
func waitPhase(t *testing.T, c *Client, want string) {
	t.Helper()
	deadline := time.Now().Add(2 * time.Second)
	for time.Now().Before(deadline) {
		if snapshot(t, c).Phase == want {
			return
		}
		time.Sleep(time.Millisecond)
	}
	t.Fatalf("expected %s, got %s", want, c.StatusJSON())
}
func startTest(c *Client, url, allow string) error {
	return c.Start("tunnel_test", "restricted-key", "org-test", url, "local-secret", allow)
}
func TestLifecycle(t *testing.T) {
	c := NewClient()
	gate := make(chan struct{})
	c.run = func(ctx context.Context, _ config, ready func()) (string, bool) {
		select {
		case <-ctx.Done():
			return "", false
		case <-gate:
			ready()
		}
		<-ctx.Done()
		return "", false
	}
	if err := startTest(c, "http://127.0.0.1:47200/mcp", `["status"]`); err != nil {
		t.Fatal(err)
	}
	if s := snapshot(t, c); s.Phase != "starting" || s.FirstPollSucceeded {
		t.Fatal(s)
	}
	if err := startTest(c, "http://127.0.0.1:47200/mcp", `["status"]`); err == nil {
		t.Fatal("duplicate start accepted")
	}
	close(gate)
	waitPhase(t, c, "ready")
	if !snapshot(t, c).FirstPollSucceeded {
		t.Fatal("no readiness evidence")
	}
	c.Stop()
	c.Stop()
	waitPhase(t, c, "stopped")
	if err := startTest(c, "http://127.0.0.1:47200/mcp", `["status"]`); err != nil {
		t.Fatal(err)
	}
	c.Stop()
	waitPhase(t, c, "stopped")
}
func TestFailedCleanupPreventsRestart(t *testing.T) {
	c := NewClient()
	c.run = func(context.Context, config, func()) (string, bool) { return "test_error", true }
	if err := startTest(c, "http://127.0.0.1:47200/mcp", `["status"]`); err != nil {
		t.Fatal(err)
	}
	waitPhase(t, c, "cleanup_failed")
	if err := startTest(c, "http://127.0.0.1:47200/mcp", `["status"]`); err == nil {
		t.Fatal("unsafe restart accepted")
	}
}
func TestInputRestrictions(t *testing.T) {
	for _, url := range []string{"http://example.com/mcp", "http://localhost:80/mcp", "http://127.0.0.1:80/mcp?token=x", "http://user@127.0.0.1:80/mcp", "file:///mcp", "http://127.0.0.1/mcp"} {
		if _, err := parseConfig("t", "k", "", url, "", `["status"]`); err == nil {
			t.Errorf("accepted %s", url)
		}
	}
	for _, allow := range []string{`[]`, `["*"]`, `["status","status"]`, `null`} {
		if _, err := parseConfig("t", "k", "", "http://127.0.0.1:47200/mcp", "", allow); err == nil {
			t.Errorf("accepted %s", allow)
		}
	}
}
