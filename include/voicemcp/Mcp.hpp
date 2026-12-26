#pragma once
#include "Agent.hpp"
#include <cstdint>
#include <optional>
namespace voicemcp {
// Platform wire codec owns JSON-RPC serialization and HTTP/SSE parsing.
struct InitResult { std::string protocolVersion; };
class McpWire {
public:
    virtual ~McpWire() = default;
    virtual InitResult initialize(std::uint64_t id, const std::string& version) = 0;
    virtual void initialized() = 0;
    virtual std::pair<std::vector<Tool>, std::optional<std::string>>
        list(std::uint64_t id, const std::optional<std::string>& cursor) = 0;
    virtual ToolResult call(std::uint64_t id, const ToolCall&) = 0;
};
class McpClient : public Tools {
public:
    explicit McpClient(McpWire& wire) : wire_(wire) {}
    void connect();
    std::vector<Tool> list() override;
    ToolResult call(const ToolCall&) override;
private:
    McpWire& wire_;
    bool connected_ = false;
    std::uint64_t next_ = 1;
};
}
