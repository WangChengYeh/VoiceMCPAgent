// Package mobile is the gomobile-bindable surface. No model inference, audio,
// provider-login, CLI subprocess or public listener is created here.
package mobile

import (
	"context"
	"encoding/json"
	"errors"
	"net"
	"net/url"
	"regexp"
	"strings"
	"sync"
)

type config struct {
	tunnelID, runtimeKey, organizationID, localURL, localToken string
	allowed                                                    []string
}

type runner func(context.Context, config, func()) (code string, cleanupFailed bool)

type state struct {
	Phase              string `json:"phase"`
	ErrorCode          string `json:"errorCode,omitempty"`
	FirstPollSucceeded bool   `json:"firstPollSucceeded"`
}

// Client owns a single explicitly enabled tunnel. Create a fresh library
// instance in the native host; keep its configuration out of page JS.
type Client struct {
	mu     sync.Mutex
	state  state
	cancel context.CancelFunc
	run    runner
}

func NewClient() *Client {
	return &Client{state: state{Phase: "stopped"}, run: runOpenAI}
}

var toolName = regexp.MustCompile(`^[A-Za-z0-9_.-]{1,128}$`)

// Validate a fixed loopback HTTP(S) MCP endpoint and an explicit tool allowlist.
// The native host selects the endpoint, credentials and user-authorized tools.
func parseConfig(tunnelID, runtimeKey, organizationID, localURL, localToken, allowedToolsJSON string) (config, error) {
	c := config{tunnelID: strings.TrimSpace(tunnelID), runtimeKey: runtimeKey, organizationID: strings.TrimSpace(organizationID), localURL: localURL, localToken: localToken}
	if c.tunnelID == "" || strings.TrimSpace(runtimeKey) == "" || len(runtimeKey) > 8192 || len(tunnelID) > 256 || len(localToken) > 8192 ||
		strings.ContainsAny(runtimeKey, "\r\n") || strings.ContainsAny(localToken, "\r\n") {
		return config{}, errors.New("invalid_tunnel_credentials")
	}
	u, err := url.Parse(localURL)
	if err != nil || u.User != nil || u.RawQuery != "" || u.ForceQuery || u.Fragment != "" || u.Opaque != "" ||
		(u.Scheme != "http" && u.Scheme != "https") || (u.Hostname() != "127.0.0.1" && u.Hostname() != "::1") || u.Port() == "" || u.Path == "" || net.ParseIP(u.Hostname()) == nil {
		return config{}, errors.New("invalid_local_mcp_url")
	}
	if len(allowedToolsJSON) > 32768 || json.Unmarshal([]byte(allowedToolsJSON), &c.allowed) != nil || len(c.allowed) == 0 || len(c.allowed) > 128 {
		return config{}, errors.New("invalid_tool_allowlist")
	}
	seen := make(map[string]bool)
	for _, name := range c.allowed {
		if !toolName.MatchString(name) || seen[name] {
			return config{}, errors.New("invalid_tool_allowlist")
		}
		seen[name] = true
	}
	return c, nil
}

// Start schedules asynchronous initialization. A successful return means the
// start request was accepted, not that the tunnel is online. Poll StatusJSON.
// Only native code should call this credential-bearing method.
func (c *Client) Start(tunnelID, runtimeKey, organizationID, localURL, localToken, allowedToolsJSON string) error {
	cfg, err := parseConfig(tunnelID, runtimeKey, organizationID, localURL, localToken, allowedToolsJSON)
	if err != nil {
		return err
	}
	c.mu.Lock()
	defer c.mu.Unlock()
	if c.cancel != nil || c.state.Phase == "cleanup_failed" {
		return errors.New("tunnel_busy_or_cleanup_failed")
	}
	ctx, cancel := context.WithCancel(context.Background())
	c.cancel = cancel
	c.state = state{Phase: "starting"}
	go func() {
		code, cleanupFailed := c.run(ctx, cfg, func() {
			c.mu.Lock()
			defer c.mu.Unlock()
			if c.state.Phase == "starting" {
				c.state.Phase = "ready"
				c.state.FirstPollSucceeded = true
			}
		})
		c.mu.Lock()
		defer c.mu.Unlock()
		cancelled := ctx.Err() != nil
		cancel()
		c.cancel = nil
		switch {
		case cleanupFailed:
			c.state.Phase = "cleanup_failed"
			c.state.ErrorCode = "cleanup_failed"
		case cancelled:
			c.state = state{Phase: "stopped"}
		default:
			if code == "" {
				code = "runtime_ended"
			}
			c.state.Phase = "failed"
			c.state.ErrorCode = code
		}
	}()
	return nil
}

// Stop cancels pending initialization/forwarding, or is a no-op if stopped.
// The host must wait for phase=stopped before starting a new runtime.
func (c *Client) Stop() {
	c.mu.Lock()
	defer c.mu.Unlock()
	if c.cancel != nil {
		c.state.Phase = "stopping"
		c.cancel()
	}
}

// StatusJSON is safe for JS; never includes credentials, paths or raw SDK
// errors. "ready" records first successful poll only, not a live health probe.
func (c *Client) StatusJSON() string {
	c.mu.Lock()
	defer c.mu.Unlock()
	b, _ := json.Marshal(c.state)
	return string(b)
}
