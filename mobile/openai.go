package mobile

import (
	"context"
	"encoding/json"
	"errors"
	"io"
	"log/slog"
	"net"
	"net/http"
	"net/url"
	"time"

	"github.com/modelcontextprotocol/go-sdk/mcp"
	tunnelclient "github.com/openai/tunnel-client"
)

const (
	connectTimeout = 15 * time.Second
	callTimeout    = 20 * time.Second
	readyTimeout   = 60 * time.Second
	stopTimeout    = 10 * time.Second
)

var silentLogger = slog.New(slog.NewTextHandler(io.Discard, nil))

// A fixed endpoint + no proxy/redirects prevents forwarding local credentials
// to another host. The SDK manages MCP protocol headers and sessions.
type localTransport struct {
	base     *http.Transport
	endpoint *url.URL
	token    string
}

func (t *localTransport) RoundTrip(req *http.Request) (*http.Response, error) {
	if req.URL.Scheme != t.endpoint.Scheme || req.URL.Host != t.endpoint.Host || req.URL.Path != t.endpoint.Path {
		return nil, errors.New("local_endpoint_mismatch")
	}
	copy := req.Clone(req.Context())
	copy.Header.Del("Authorization")
	if t.token != "" {
		copy.Header.Set("Authorization", "Bearer "+t.token)
	}
	return t.base.RoundTrip(copy)
}
func newLocalHTTP(c config) (*http.Client, *http.Transport) {
	u, _ := url.Parse(c.localURL)
	base := &http.Transport{
		Proxy: nil, DialContext: (&net.Dialer{Timeout: 5 * time.Second}).DialContext,
		TLSHandshakeTimeout: 5 * time.Second, ResponseHeaderTimeout: 15 * time.Second,
		MaxIdleConns: 4, MaxIdleConnsPerHost: 4, IdleConnTimeout: 30 * time.Second,
	}
	return &http.Client{Transport: &localTransport{base: base, endpoint: u, token: c.localToken},
		CheckRedirect: func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }}, base
}

// Discover and publish only approved Local MCP tools. The upstream remains
// responsible for its tool contracts and side-effect confirmations.
func bridgeServer(ctx context.Context, local *mcp.ClientSession, allowed []string) (out *mcp.Server, errOut error) {
	defer func() {
		if recover() != nil {
			out = nil
			errOut = errors.New("invalid_tool_schema")
		}
	}()
	allow := map[string]bool{}
	for _, n := range allowed {
		allow[n] = true
	}
	discovered := map[string]*mcp.Tool{}
	cursor := ""
	seen := map[string]bool{}
	for page := 0; page < 100; page++ {
		result, err := local.ListTools(ctx, &mcp.ListToolsParams{Cursor: cursor})
		if err != nil {
			return nil, errors.New("local_list_failed")
		}
		for _, tool := range result.Tools {
			if tool == nil || tool.Name == "" || discovered[tool.Name] != nil {
				return nil, errors.New("invalid_tool_list")
			}
			discovered[tool.Name] = tool
		}
		cursor = result.NextCursor
		if cursor == "" {
			break
		}
		if page == 99 || seen[cursor] {
			return nil, errors.New("invalid_tool_pagination")
		}
		seen[cursor] = true
	}
	server := mcp.NewServer(&mcp.Implementation{Name: "VoiceMCPAgent", Version: "0.1.0"}, &mcp.ServerOptions{Logger: silentLogger})
	for _, name := range allowed {
		tool := discovered[name]
		if tool == nil {
			return nil, errors.New("approved_tool_missing")
		}
		// Raw server tool definitions require object input. Check before AddTool.
		data, err := json.Marshal(tool.InputSchema)
		var schema map[string]any
		if err != nil || json.Unmarshal(data, &schema) != nil || schema["type"] != "object" {
			return nil, errors.New("invalid_tool_schema")
		}
		// Strip extension metadata. Only normal MCP tools, not arbitrary app
		// resources, elicitation, roots, sampling or result continuation.
		exported := &mcp.Tool{Name: tool.Name, Description: tool.Description, Title: tool.Title, InputSchema: tool.InputSchema, OutputSchema: tool.OutputSchema, Annotations: tool.Annotations}
		server.AddTool(exported, func(ctx context.Context, req *mcp.CallToolRequest) (*mcp.CallToolResult, error) {
			if req == nil || req.Params == nil || !allow[req.Params.Name] || req.Params.Name != name {
				return toolError("Tool not allowed"), nil
			}
			var args map[string]json.RawMessage
			raw := req.Params.Arguments
			if len(raw) == 0 {
				raw = json.RawMessage("{}")
			}
			if len(raw) > 256*1024 || json.Unmarshal(raw, &args) != nil || args == nil {
				return toolError("Invalid tool arguments"), nil
			}
			callCtx, cancel := context.WithTimeout(ctx, callTimeout)
			defer cancel()
			result, err := local.CallTool(callCtx, &mcp.CallToolParams{Name: name, Arguments: raw})
			if err != nil || result == nil {
				return toolError("Local MCP call failed; outcome may be unknown. Do not retry automatically."), nil
			}
			// Do not forward _meta or any input-required state as if it were a normal
			// terminal result. Only ordinary request -> response calls are supported.
			if result.NeedsInput() || (len(result.Content) == 0 && result.StructuredContent == nil) {
				return toolError("Unsupported or empty Local MCP result"), nil
			}
			return &mcp.CallToolResult{Content: result.Content, StructuredContent: result.StructuredContent, IsError: result.IsError}, nil
		})
	}
	return server, nil
}
func toolError(message string) *mcp.CallToolResult {
	return &mcp.CallToolResult{IsError: true, Content: []mcp.Content{&mcp.TextContent{Text: message}}}
}

// Use the documented in-memory transport with the official SDK, bridged to
// the app's existing Streamable HTTP MCP server.
func runOpenAI(ctx context.Context, c config, ready func()) (code string, cleanupFailed bool) {
	httpClient, base := newLocalHTTP(c)
	defer base.CloseIdleConnections()
	localClient := mcp.NewClient(&mcp.Implementation{Name: "VoiceMCPAgent-local", Version: "0.1.0"}, &mcp.ClientOptions{Logger: silentLogger})
	connectCtx, endConnect := context.WithTimeout(ctx, connectTimeout)
	local, err := localClient.Connect(connectCtx, &mcp.StreamableClientTransport{
		Endpoint: c.localURL, HTTPClient: httpClient, DisableStandaloneSSE: true, MaxRetries: -1,
	}, nil)
	endConnect()
	if err != nil {
		return "local_mcp_connect_failed", false
	}
	defer func() {
		if !closeWithin(local.Close) {
			cleanupFailed = true
		}
	}()
	listCtx, endList := context.WithTimeout(ctx, connectTimeout)
	server, err := bridgeServer(listCtx, local, c.allowed)
	endList()
	if err != nil {
		return "local_mcp_discovery_failed", false
	}
	a, b := mcp.NewInMemoryTransports()
	serverSession, err := server.Connect(ctx, a, nil)
	if err != nil {
		return "mcp_bridge_start_failed", false
	}
	defer func() {
		if !closeWithin(serverSession.Close) {
			cleanupFailed = true
		}
	}()
	runtime, err := tunnelclient.New(tunnelclient.Config{
		TunnelID: c.tunnelID, APIKey: c.runtimeKey, OrganizationID: c.organizationID,
		LogWriter: io.Discard, LogLevel: slog.LevelError,
	}, b)
	if err != nil {
		return "tunnel_configuration_failed", false
	}
	defer func() {
		stopCtx, cancel := context.WithTimeout(context.Background(), stopTimeout)
		defer cancel()
		if runtime.Stop(stopCtx) != nil {
			cleanupFailed = true
		}
	}()
	startCtx, endStart := context.WithTimeout(ctx, connectTimeout)
	err = runtime.Start(startCtx)
	endStart()
	if err != nil {
		return "tunnel_start_failed", false
	}
	// Stop if the embedded MCP session or upstream session ends. A port
	// disconnect is not an invitation to silently retry a side-effecting call.
	localDone, bridgeDone := make(chan error, 1), make(chan error, 1)
	go func() { localDone <- local.Wait() }()
	go func() { bridgeDone <- serverSession.Wait() }()
	timer := time.NewTimer(readyTimeout)
	defer timer.Stop()
	select {
	case <-ctx.Done():
		return "", false
	case <-runtime.Done():
		return "tunnel_ended", false
	case <-localDone:
		return "local_mcp_disconnected", false
	case <-bridgeDone:
		return "mcp_bridge_disconnected", false
	case <-timer.C:
		return "tunnel_first_poll_timeout", false
	case <-runtime.Ready():
		ready()
	}
	select {
	case <-ctx.Done():
		return "", false
	case <-runtime.Done():
		return "tunnel_ended", false
	case <-localDone:
		return "local_mcp_disconnected", false
	case <-bridgeDone:
		return "mcp_bridge_disconnected", false
	}
}

func closeWithin(closeFn func() error) bool {
	done := make(chan error, 1)
	go func() { done <- closeFn() }()
	timer := time.NewTimer(stopTimeout)
	defer timer.Stop()
	select {
	case err := <-done:
		return err == nil
	case <-timer.C:
		return false
	}
}
