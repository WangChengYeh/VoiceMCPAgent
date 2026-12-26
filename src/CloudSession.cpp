#include "voicemcp/CloudSession.hpp"
#include <limits>
#include <stdexcept>
#include <utility>

namespace voicemcp {
namespace {
void validateText(const std::string& text) {
    if (text.empty() || text.size() > 65536) throw std::invalid_argument("Invalid voice text size");
}
void validateWait(std::chrono::milliseconds wait) {
    if (wait.count() < 0 || wait > std::chrono::seconds(10))
        throw std::invalid_argument("Wait must be 0..10000 ms");
}
}
CloudSession::CloudSession(SessionKey key) : key_(std::move(key)) {
    if (key_.id.empty() || key_.id.size() > 1024) throw std::invalid_argument("Invalid session ID");
}
void CloudSession::check(const SessionKey& key) const {
    if (!(key == key_)) throw std::invalid_argument("Session mismatch");
}
std::uint64_t CloudSession::submit(const SessionKey& key, std::string text) {
    check(key); validateText(text);
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != BridgeState::idle) throw std::logic_error("Session busy or closed");
    if (next_ == std::numeric_limits<std::uint64_t>::max()) throw std::overflow_error("Turn ID exhausted");
    input_ = VoiceTurn{next_++, std::move(text)};
    state_ = BridgeState::pending;
    changed_.notify_all();
    return input_->id;
}
std::optional<VoiceTurn> CloudSession::receive(const SessionKey& key, std::chrono::milliseconds wait) {
    check(key); validateWait(wait);
    std::unique_lock<std::mutex> lock(mutex_);
    changed_.wait_for(lock, wait, [&]{return state_ == BridgeState::pending ||
        state_ == BridgeState::received || state_ == BridgeState::closed;});
    if (state_ != BridgeState::pending && state_ != BridgeState::received) return std::nullopt;
    state_ = BridgeState::received;
    return input_;
}
void CloudSession::reply(const SessionKey& key, std::uint64_t id, std::string text) {
    check(key); validateText(text);
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == BridgeState::replied && output_->id == id && output_->text == text) return;
    if (state_ != BridgeState::received || input_->id != id)
        throw std::logic_error("Reply does not match outstanding turn");
    output_ = VoiceTurn{id, std::move(text)};
    state_ = BridgeState::replied;
    changed_.notify_all();
}
std::optional<VoiceTurn> CloudSession::poll(const SessionKey& key, std::chrono::milliseconds wait) {
    check(key); validateWait(wait);
    std::unique_lock<std::mutex> lock(mutex_);
    changed_.wait_for(lock, wait, [&]{return state_ == BridgeState::replied || state_ == BridgeState::closed;});
    return state_ == BridgeState::replied ? output_ : std::nullopt;
}
void CloudSession::acknowledge(const SessionKey& key, std::uint64_t id) {
    check(key);
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != BridgeState::replied || output_->id != id) throw std::logic_error("Invalid acknowledgement");
    input_.reset(); output_.reset();
    state_ = BridgeState::idle;
    changed_.notify_all();
}
void CloudSession::close(const SessionKey& key) {
    check(key);
    std::lock_guard<std::mutex> lock(mutex_);
    input_.reset(); output_.reset();
    state_ = BridgeState::closed;
    changed_.notify_all();
}
BridgeState CloudSession::state(const SessionKey& key) const {
    check(key);
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}
const std::vector<Tool>& cloudBridgeTools() {
    static const std::vector<Tool> tools{
        {"voice_receive", "Receive one pending user turn; return idle on timeout. Do not loop automatically.",
         R"({"type":"object","properties":{"wait_ms":{"type":"integer","minimum":0,"maximum":10000}},"required":["wait_ms"],"additionalProperties":false})"},
        {"voice_reply", "Publish the answer for the received turn.",
         R"({"type":"object","properties":{"turn_id":{"type":"string","pattern":"^[0-9]+$"},"text":{"type":"string"}},"required":["turn_id","text"],"additionalProperties":false})"}
    };
    return tools;
}
const std::vector<Tool>& phoneBridgeTools() {
    static const std::vector<Tool> tools{
        {"voice_submit", "Submit one user-approved transcript.",
         R"({"type":"object","properties":{"text":{"type":"string"}},"required":["text"],"additionalProperties":false})"},
        {"voice_poll", "Retrieve the corresponding reply, or idle on timeout.",
         R"({"type":"object","properties":{"wait_ms":{"type":"integer","minimum":0,"maximum":10000}},"required":["wait_ms"],"additionalProperties":false})"},
        {"voice_ack", "Acknowledge a received answer.",
         R"({"type":"object","properties":{"turn_id":{"type":"string","pattern":"^[0-9]+$"}},"required":["turn_id"],"additionalProperties":false})"},
        {"voice_close", "Close the attached session mailbox and cancel waits.",
         R"({"type":"object","additionalProperties":false})"}
    };
    return tools;
}
}
