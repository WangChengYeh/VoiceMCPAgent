package mobile

import (
	"context"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"sync/atomic"
	"testing"
	"time"

	"github.com/modelcontextprotocol/go-sdk/mcp"
	tunnelclient "github.com/openai/tunnel-client"
)

func TestLocalMCPBridge(t *testing.T) {
	var calls atomic.Int32
	local := mcp.NewServer(&mcp.Implementation{Name: "local-yoga-test", Version: "1"}, &mcp.ServerOptions{Logger: silentLogger})
	local.AddTool(&mcp.Tool{Name: "pose", InputSchema: map[string]any{"type": "object", "properties": map[string]any{"name": map[string]any{"type": "string"}}}}, func(_ context.Context, req *mcp.CallToolRequest) (*mcp.CallToolResult, error) {
		calls.Add(1)
		return &mcp.CallToolResult{Content: []mcp.Content{&mcp.TextContent{Text: string(req.Params.Arguments)}}}, nil
	})
	local.AddTool(&mcp.Tool{Name: "private", InputSchema: map[string]any{"type": "object"}}, func(context.Context, *mcp.CallToolRequest) (*mcp.CallToolResult, error) {
		t.Error("private tool invoked")
		return toolError("private"), nil
	})
	handler := mcp.NewStreamableHTTPHandler(func(*http.Request) *mcp.Server { return local }, &mcp.StreamableHTTPOptions{Stateless: true, JSONResponse: true, Logger: silentLogger})
	fixture := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Header.Get("Authorization") != "Bearer local-secret" {
			w.WriteHeader(401)
			return
		}
		handler.ServeHTTP(w, r)
	}))
	defer fixture.Close()
	cfg, err := parseConfig("tunnel_test", "runtime-key", "", fixture.URL+"/mcp", "local-secret", `["pose"]`)
	if err != nil {
		t.Fatal(err)
	}
	httpClient, base := newLocalHTTP(cfg)
	defer base.CloseIdleConnections()
	ctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
	defer cancel()
	localClient := mcp.NewClient(&mcp.Implementation{Name: "bridge-test", Version: "1"}, &mcp.ClientOptions{Logger: silentLogger})
	connectCtx, endConnect := context.WithTimeout(ctx, time.Second)
	session, err := localClient.Connect(connectCtx, &mcp.StreamableClientTransport{Endpoint: cfg.localURL, HTTPClient: httpClient, DisableStandaloneSSE: true, MaxRetries: -1}, nil)
	endConnect()
	if err != nil {
		t.Fatal(err)
	}
	defer session.Close()
	proxy, err := bridgeServer(ctx, session, cfg.allowed)
	if err != nil {
		t.Fatal(err)
	}
	serverSide, clientSide := mcp.NewInMemoryTransports()
	ss, err := proxy.Connect(ctx, serverSide, nil)
	if err != nil {
		t.Fatal(err)
	}
	defer ss.Close()
	remote, err := mcp.NewClient(&mcp.Implementation{Name: "cloud-simulation", Version: "1"}, &mcp.ClientOptions{Logger: silentLogger}).Connect(ctx, clientSide, nil)
	if err != nil {
		t.Fatal(err)
	}
	defer remote.Close()
	list, err := remote.ListTools(ctx, nil)
	if err != nil || len(list.Tools) != 1 || list.Tools[0].Name != "pose" {
		t.Fatalf("incorrect list: %v %v", list, err)
	}
	for i := 0; i < 3; i++ {
		result, err := remote.CallTool(ctx, &mcp.CallToolParams{Name: "pose", Arguments: json.RawMessage(`{"name":"測試"}`)})
		if err != nil || result.IsError {
			t.Fatalf("call failed: %v %v", result, err)
		}
	}
	result, err := remote.CallTool(ctx, &mcp.CallToolParams{Name: "private", Arguments: map[string]any{}})
	if err == nil && !result.IsError {
		t.Fatal("private call passed")
	}
	if calls.Load() != 3 {
		t.Fatalf("unexpected call count %d", calls.Load())
	}
	if _, err := bridgeServer(ctx, session, []string{"missing"}); err == nil {
		t.Fatal("missing approved tool accepted")
	}
}

// This exercises official SDK construction only. It intentionally does not
// start polling a real OpenAI account or call a paid inference endpoint.
func TestOfficialSDKConstruction(t *testing.T) {
	_, transport := mcp.NewInMemoryTransports()
	c, err := tunnelclient.New(tunnelclient.Config{TunnelID: "tunnel_0123456789abcdef0123456789abcdef", APIKey: "test-only-not-a-real-key"}, transport)
	if err != nil {
		t.Fatal(err)
	}
	if err = c.Stop(context.Background()); err != nil {
		t.Fatal(err)
	}
}
