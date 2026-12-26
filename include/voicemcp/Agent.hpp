#pragma once
#include <functional>
#include <string>
#include <vector>

namespace voicemcp {
enum class Provider { ChatGPT, Claude, Gemini, Grok };
enum class SubscriptionAccess { conditional, unavailable };
struct ProviderInfo {
    Provider provider;
    const char* name;
    SubscriptionAccess subscription;
    const char* note;
};
const std::vector<ProviderInfo>& providers();
struct Tool { std::string name, description, schemaJson; };
struct ToolCall { std::string id, name, argumentsJson; };
struct ToolResult { std::string callId, contentJson; bool isError = false; };
struct Message {
    enum class Role { user, assistant, tool } role;
    std::string text;
    std::vector<ToolCall> calls;
    std::vector<ToolResult> results;
    std::string providerItemsJson{};
};
struct Reply { std::string text; std::vector<ToolCall> calls; std::string providerItemsJson{}; };

// Implementations must only use explicitly authorized subscription credentials.
class Model {
public:
    virtual ~Model() = default;
    virtual Reply respond(const std::vector<Message>& history,
                          const std::vector<Tool>& tools) = 0;
};
class Tools {
public:
    virtual ~Tools() = default;
    virtual std::vector<Tool> list() = 0;
    virtual ToolResult call(const ToolCall&) = 0;
};
using Approve = std::function<bool(const ToolCall&)>;

class Agent {
public:
    Agent(Model& model, Tools& tools, Approve approve);
    std::string turn(const std::string& transcript);
    void clear() { history_.clear(); }
private:
    Model& model_;
    Tools& tools_;
    Approve approve_;
    std::vector<Message> history_;
};
}
