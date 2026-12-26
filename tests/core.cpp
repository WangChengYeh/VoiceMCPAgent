#include "voicemcp/Agent.hpp"
#include "voicemcp/Mcp.hpp"
#include "voicemcp/ChatGPTAuth.hpp"
#include <cassert>
#include "voicemcp/SSE.hpp"
#include "voicemcp/CloudSession.hpp"
#include <future>
#include <stdexcept>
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
    AuthorizationAttempt attempt{"urn:uuid:example","","http://127.0.0.1:1455/auth/callback",
        "state","nonce","challenge"};
    auto callback=validateCallback(attempt,"/auth/callback?code=a%2Bb&state=state&client_id=oaiapp_test");
    assert(callback.code=="a+b" && callback.clientId=="oaiapp_test");
    assert(codeExchangeForm(attempt,callback,std::string(43,'v')).find("code=a%2Bb")!=std::string::npos);
    assert(refreshForm(callback.clientId,"secret").find("grant_type=refresh_token")!=std::string::npos);
    assert(hasPlanScope("openid resource.invoke chatgpt.tokens.use.direct"));
    assert(!hasPlanScope("resource.invoke chatgpt.tokens.use.direct.other"));
    for(const auto* bad:{"/auth/callback?state=wrong&code=abc&client_id=x",
        "/auth/callback?state=state&state=state&code=abc&client_id=x",
        "/auth/callback?state=state&error=access_denied",
        "/auth/callback?state=state&code=abc&client_id=dynamic_agent_client",
        "/other?state=state&code=abc&client_id=x"}) {
        bool failed=false; try { (void)validateCallback(attempt,bad); } catch(const std::exception&) { failed=true; }
        assert(failed);
    }
    std::vector<std::string> events;
    SSEDecoder decoder([&](const std::string& e){events.push_back(e);});
    decoder.feed("data: one\r"); decoder.feed("\ndata: two\r\n\r"); decoder.feed("\n: ping\ndata: last\n\n"); decoder.finish();
    assert((events==std::vector<std::string>{"one\ntwo","last"}));
    using namespace std::chrono_literals;
    for (const auto& provider : providers()) {
        SessionKey key{provider.provider, "cloud-session-1"};
        CloudSession bridge(key);
        assert(!bridge.receive(key, 0ms));
        assert(!bridge.poll(key, 0ms));
        auto rejected = [](auto fn) {
            try { fn(); } catch (const std::exception&) { return true; }
            return false;
        };
        for (int n=0; n<3; ++n) {
            auto waiting = std::async(std::launch::async,[&]{return bridge.receive(key, 1s);});
            auto id = bridge.submit(key, "utterance");
            assert(id == static_cast<unsigned>(n+1));
            assert(rejected([&]{bridge.submit(key, "busy");}));
            auto turn = waiting.get();
            assert(turn && turn->id == id && turn->text == "utterance");
            assert(bridge.receive(key, 0ms)->id == id);
            assert(rejected([&]{bridge.reply(key,id+1,"wrong");}));
            assert(rejected([&]{bridge.reply({key.provider,"different"},id,"wrong");}));
            bridge.reply(key,id,"answer");
            bridge.reply(key,id,"answer");
            assert(rejected([&]{bridge.reply(key,id,"different");}));
            assert(bridge.poll(key,0ms)->text == "answer");
            assert(rejected([&]{bridge.acknowledge(key,id+1);}));
            bridge.acknowledge(key,id);
            assert(bridge.state(key) == BridgeState::idle);
        }
        assert(rejected([&]{bridge.receive(key,10001ms);}));
        auto waiting = std::async(std::launch::async,[&]{return bridge.receive(key,10s);});
        bridge.close(key);
        assert(!waiting.get());
        assert(bridge.state(key) == BridgeState::closed);
        assert(rejected([&]{bridge.submit(key,"closed");}));
    }
    assert(cloudBridgeTools().size()==2 && phoneBridgeTools().size()==4);
    std::cout<<"Core tests passed\n";
}
