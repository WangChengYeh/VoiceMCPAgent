#include "voicemcp/SSE.hpp"
#include <stdexcept>
#include <utility>
namespace voicemcp {
constexpr size_t maxEvent=8*1024*1024;
SSEDecoder::SSEDecoder(std::function<void(const std::string&)> callback)
    :callback_(std::move(callback)) {
    if(!callback_) throw std::invalid_argument("Missing SSE callback");
}
void SSEDecoder::line(std::string_view s) {
    if(s.empty()) {
        if(hasData_) { data_.pop_back(); callback_(data_); }
        data_.clear(); hasData_=false; return;
    }
    if(s.substr(0,5)!="data:"&&s!="data") return;
    auto v=s=="data"?std::string_view{}:s.substr(5);
    if(!v.empty()&&v.front()==' ') v.remove_prefix(1);
    if(v.size()+data_.size()+1>maxEvent) throw std::runtime_error("SSE event too large");
    data_+=v; data_+='\n'; hasData_=true;
}
void SSEDecoder::feed(std::string_view chunk) {
    for(char c:chunk) {
        if(skipLF_) { skipLF_=false; if(c=='\n') continue; }
        if(c=='\r'||c=='\n') {
            line(pending_); pending_.clear(); skipLF_=c=='\r';
        } else {
            if(pending_.size()==maxEvent) throw std::runtime_error("SSE line too large");
            pending_+=c;
        }
    }
}
void SSEDecoder::finish() {
    if(!pending_.empty()||hasData_) throw std::runtime_error("Truncated SSE event");
}
}
