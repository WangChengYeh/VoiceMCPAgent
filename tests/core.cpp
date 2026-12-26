#include "voicemcp/Agent.hpp"
#include "voicemcp/Mcp.hpp"
#include "voicemcp/ChatGPTAuth.hpp"
#include <cassert>
#include <iostream>
using namespace voicemcp;
struct FakeWire : McpWire {
    int calls=0; bool notified=false;
    InitResult initialize(std::uint64_t id,const std::string& v) override {
        assert(id==1); return {v};
    }
    void initialized() override { notified=true; }
    std::pair<std::vector<Tool>,std::optional<std::string>>
    list(std::uint64_t,const std::optional<std::string>& cursor) override {
        assert(notified);
        if (!cursor) return {{{"pose","Set pose","{}"}}, "next"};
        return {{{"status","Get status","{}"}}, std::nullopt};
    }
    ToolResult call(std::uint64_t,const ToolCall& c) override {
        ++calls; return {c.id,R"({"ok":true})"};
    }
};
struct FakeModel : Model {
    Reply respond(const std::vector<Message>& h,const std::vector<Tool>& t) override {
        assert(t.size()==2);
        if(h.back().role==Message::Role::tool) {
            assert(h.back().results.size()==2);
            assert(!h.back().results[0].isError && h.back().results[1].isError);
            return {"Done",{}};
        }
        return {"",{{"a","pose","{}"},{"b","unknown","{}"}}};
    }
};
int main() {
    assert(providers().size()==4);
    assert(providers()[0].subscription==SubscriptionAccess::conditional);
    FakeWire w; McpClient m(w); m.connect();
    FakeModel model; Agent a(model,m,[](const auto& c){return c.name=="pose";});
    assert(a.turn("Hello")=="Done" && w.calls==1);
    auto url=chatGPTAuthorizationURL({"urn:uuid:example","","http://127.0.0.1:1455/auth/callback",
        "state","nonce","challenge"});
    assert(url.find("dynamic_agent_client")!=std::string::npos);
    assert(url.find("chatgpt.tokens.use.direct")!=std::string::npos);
    assert(url.find("redirect_uri=http%3A%2F%2F127.0.0.1%3A1455%2Fauth%2Fcallback")!=std::string::npos);
    std::cout<<"Core tests passed\n";
}
