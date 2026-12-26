#pragma once
#include "Agent.hpp"
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>

namespace voicemcp {
struct SessionKey {
    Provider provider;
    std::string id;
    bool operator==(const SessionKey& other) const {
        return provider == other.provider && id == other.id;
    }
};
struct VoiceTurn { std::uint64_t id; std::string text; };
enum class BridgeState { idle, pending, received, replied, closed };

// One explicitly attached cloud session, one outstanding turn, no inference.
// Transport MUST authenticate separate phone/agent roles before invoking methods.
class CloudSession {
public:
    explicit CloudSession(SessionKey key);
    std::uint64_t submit(const SessionKey&, std::string transcript);
    std::optional<VoiceTurn> receive(const SessionKey&, std::chrono::milliseconds wait);
    void reply(const SessionKey&, std::uint64_t id, std::string text);
    std::optional<VoiceTurn> poll(const SessionKey&, std::chrono::milliseconds wait);
    void acknowledge(const SessionKey&, std::uint64_t id);
    void close(const SessionKey&);
    BridgeState state(const SessionKey&) const;
private:
    void check(const SessionKey&) const;
    const SessionKey key_;
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    BridgeState state_ = BridgeState::idle;
    std::uint64_t next_ = 1;
    std::optional<VoiceTurn> input_, output_;
};
// Schemas for authenticated role-specific MCP endpoints (wire server pending).
const std::vector<Tool>& cloudBridgeTools();
const std::vector<Tool>& phoneBridgeTools();
}
