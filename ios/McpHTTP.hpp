#pragma once
#include "voicemcp/Mcp.hpp"
#include <memory>
namespace voicemcp {
// Blocking worker-thread transport. HTTPS endpoints only. The optional token
// is a user-supplied MCP server credential, not an AI provider token.
class McpHTTP final : public McpWire {
public:
    explicit McpHTTP(std::string endpoint, std::string bearer = {});
    ~McpHTTP() override;
    InitResult initialize(std::uint64_t, const std::string&) override;
    void initialized() override;
    std::pair<std::vector<Tool>,std::optional<std::string>>
        list(std::uint64_t,const std::optional<std::string>&) override;
    ToolResult call(std::uint64_t,const ToolCall&) override;
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};
}
