#include "voicemcp/Mcp.hpp"
#include <set>
#include <stdexcept>
namespace voicemcp {
void McpClient::connect() {
    if (connected_) return;
    auto r = wire_.initialize(next_++, "2025-11-25");
    if (r.protocolVersion != "2025-11-25" && r.protocolVersion != "2025-06-18" &&
        r.protocolVersion != "2025-03-26")
        throw std::runtime_error("Unsupported negotiated MCP version");
    wire_.initialized();
    connected_ = true;
}
std::vector<Tool> McpClient::list() {
    if (!connected_) throw std::logic_error("MCP is not initialized");
    std::vector<Tool> all;
    std::optional<std::string> cursor;
    std::set<std::string> seen, names;
    for (unsigned p=0;p<100;++p) {
        auto [batch, next] = wire_.list(next_++, cursor);
        for (auto& t : batch) {
            if (t.name.empty() || !names.insert(t.name).second)
                throw std::runtime_error("Invalid or duplicate MCP tool name");
            all.push_back(std::move(t));
        }
        if (!next) return all;
        if (!seen.insert(*next).second) throw std::runtime_error("Repeated MCP cursor");
        cursor = std::move(next);
    }
    throw std::runtime_error("MCP page limit reached");
}
ToolResult McpClient::call(const ToolCall& call) {
    if (!connected_) throw std::logic_error("MCP is not initialized");
    return wire_.call(next_++, call);
}
}
