#pragma once
#include <functional>
#include <string>
#include <string_view>
namespace voicemcp {
// Incremental SSE framing; emits only completed events, accepts arbitrary
// transport chunk boundaries and CRLF. No assumption that a chunk is JSON.
class SSEDecoder {
public:
    explicit SSEDecoder(std::function<void(const std::string&)> callback);
    void feed(std::string_view chunk);
    void finish();
private:
    void line(std::string_view);
    std::string pending_, data_;
    bool hasData_=false, skipLF_=false;
    std::function<void(const std::string&)> callback_;
};
}
