#include "voicemcp/Agent.hpp"
#include <algorithm>
#include <set>
#include <stdexcept>
#include <utility>
namespace voicemcp {
const std::vector<ProviderInfo>& providers() {
    static const std::vector<ProviderInfo> values {
        {Provider::ChatGPT, "ChatGPT", SubscriptionAccess::conditional,
         "Official Sign in with ChatGPT plan usage; account/app eligibility required."},
        {Provider::Claude, "Claude", SubscriptionAccess::unavailable,
         "No public native iOS API integration using personal subscription quota."},
        {Provider::Gemini, "Gemini", SubscriptionAccess::unavailable,
         "Developer API quota is separate from personal Gemini subscription."},
        {Provider::Grok, "Grok", SubscriptionAccess::unavailable,
         "No documented third-party personal subscription inference authorization."}
    };
    return values;
}
Agent::Agent(Model& model, Tools& tools, Approve approve)
    : model_(model), tools_(tools), approve_(std::move(approve)) {}
std::string Agent::turn(const std::string& transcript) {
    if (transcript.empty()) throw std::invalid_argument("Empty transcript");
    const auto available = tools_.list();
    history_.push_back({Message::Role::user, transcript, {}, {}});
    std::set<std::string> seen;
    constexpr unsigned maxRounds = 8;
    for (unsigned i=0;i<maxRounds;++i) {
        auto reply = model_.respond(history_, available);
        history_.push_back({Message::Role::assistant, reply.text, reply.calls, {}, reply.providerItemsJson});
        if (reply.calls.empty()) return reply.text;
        Message results{Message::Role::tool, "", {}, {}};
        for (const auto& call : reply.calls) {
            if (call.id.empty() || !seen.insert(call.id).second)
                throw std::runtime_error("Missing or duplicate tool call ID");
            const bool known = std::any_of(available.begin(), available.end(),
                [&](const Tool& t){ return t.name == call.name; });
            if (!known || !approve_ || !approve_(call)) {
                results.results.push_back({call.id, R"({"error":"Tool not authorized"})", true});
                continue;
            }
            try {
                auto result = tools_.call(call);
                result.callId = call.id;
                results.results.push_back(std::move(result));
            } catch (...) {
                results.results.push_back({call.id, R"({"error":"Tool execution failed"})", true});
            }
        }
        history_.push_back(std::move(results));
    }
    throw std::runtime_error("Maximum tool rounds exceeded");
}
}
