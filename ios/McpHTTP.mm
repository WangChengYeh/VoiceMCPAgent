#import <Foundation/Foundation.h>
#include "McpHTTP.hpp"
#include <stdexcept>

@interface VMNoRedirect : NSObject <NSURLSessionTaskDelegate>
@end
@implementation VMNoRedirect
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
 willPerformHTTPRedirection:(NSHTTPURLResponse *)response
 newRequest:(NSURLRequest *)request
 completionHandler:(void (^)(NSURLRequest * _Nullable))completionHandler {
    (void)session; (void)task; (void)response; (void)request;
    completionHandler(nil);
}
@end

namespace voicemcp {
static NSString *ns(const std::string& value) {
    NSString *s = [[NSString alloc] initWithBytes:value.data() length:value.size()
                                          encoding:NSUTF8StringEncoding];
    if (!s) throw std::runtime_error("Invalid UTF-8");
    return s;
}
static std::string cpp(NSString *value) {
    if (![value isKindOfClass:[NSString class]]) throw std::runtime_error("Expected string");
    return std::string(value.UTF8String);
}
static NSData *encode(id value) {
    NSError *error=nil;
    NSData *data=[NSJSONSerialization dataWithJSONObject:value options:0 error:&error];
    if (!data || error) throw std::runtime_error("JSON encoding failed");
    return data;
}
static id decode(NSData *data) {
    NSError *error=nil;
    id value=[NSJSONSerialization JSONObjectWithData:data options:0 error:&error];
    if (!value || error) throw std::runtime_error("JSON decoding failed");
    return value;
}
static std::string json(id v) {
    return cpp([[NSString alloc] initWithData:encode(v) encoding:NSUTF8StringEncoding]);
}
static NSDictionary *dict(id value) {
    if (![value isKindOfClass:[NSDictionary class]]) throw std::runtime_error("Expected JSON object");
    return value;
}
struct McpHTTP::Impl {
    NSURL *__strong endpoint;
    NSString *__strong bearer;
    NSString *__strong sessionId;
    NSString *__strong version;
    NSURLSession *__strong session;

    NSDictionary *rpc(NSString *method, NSDictionary *params, NSNumber *requestId) {
        if ([NSThread isMainThread]) throw std::logic_error("MCP transport requires worker thread");
        NSMutableDictionary *body=[@{@"jsonrpc":@"2.0",@"method":method} mutableCopy];
        if (params) body[@"params"]=params;
        if (requestId) body[@"id"]=requestId;
        NSMutableURLRequest *req=[NSMutableURLRequest requestWithURL:endpoint];
        req.HTTPMethod=@"POST";
        req.HTTPBody=encode(body);
        req.timeoutInterval=30;
        [req setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
        [req setValue:@"application/json, text/event-stream" forHTTPHeaderField:@"Accept"];
        if (bearer.length) [req setValue:[@"Bearer " stringByAppendingString:bearer]
                           forHTTPHeaderField:@"Authorization"];
        if (sessionId) [req setValue:sessionId forHTTPHeaderField:@"Mcp-Session-Id"];
        if (version) [req setValue:version forHTTPHeaderField:@"MCP-Protocol-Version"];

        dispatch_semaphore_t sem=dispatch_semaphore_create(0);
        __block NSData *data=nil;
        __block NSHTTPURLResponse *response=nil;
        __block NSError *failure=nil;
        NSURLSessionDataTask *task=[session dataTaskWithRequest:req
           completionHandler:^(NSData *d, NSURLResponse *r, NSError *e) {
            data=d; response=(NSHTTPURLResponse *)r; failure=e;
            dispatch_semaphore_signal(sem);
        }];
        [task resume];
        if (dispatch_semaphore_wait(sem,dispatch_time(DISPATCH_TIME_NOW,35*NSEC_PER_SEC))) {
            [task cancel]; throw std::runtime_error("MCP timeout");
        }
        if (failure || ![response isKindOfClass:[NSHTTPURLResponse class]])
            throw std::runtime_error("MCP connection failed");
        if (response.statusCode<200 || response.statusCode>=300)
            throw std::runtime_error("MCP HTTP error "+std::to_string(response.statusCode));
        if ([method isEqualToString:@"initialize"]) {
            sessionId=[response valueForHTTPHeaderField:@"Mcp-Session-Id"];
        }
        if (!requestId) return @{};
        if (data.length>8*1024*1024) throw std::runtime_error("MCP response exceeds limit");
        NSString *type=[response valueForHTTPHeaderField:@"Content-Type"];
        NSDictionary *reply=nil;
        if ([type.lowercaseString hasPrefix:@"application/json"]) {
            reply=dict(decode(data));
        } else if ([type.lowercaseString hasPrefix:@"text/event-stream"]) {
            // Finite POST response streams only. A long-lived stream will time out.
            NSString *events=[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
            NSMutableArray<NSString*> *lines=[NSMutableArray array];
            NSString *normalized=[events stringByReplacingOccurrencesOfString:@"\r\n" withString:@"\n"];
            for (NSString *line in [normalized componentsSeparatedByString:@"\n"]) {
                if ([line hasPrefix:@"data:"]) {
                    NSString *v=[line substringFromIndex:5];
                    if ([v hasPrefix:@" "]) v=[v substringFromIndex:1];
                    [lines addObject:v];
                } else if (line.length==0 && lines.count) {
                    NSDictionary *item=dict(decode([[lines componentsJoinedByString:@"\n"]
                                                    dataUsingEncoding:NSUTF8StringEncoding]));
                    [lines removeAllObjects];
                    if ([item[@"id"] isEqual:requestId]) { reply=item; break; }
                }
            }
        } else throw std::runtime_error("Unexpected MCP response content type");
        if (!reply || ![reply[@"jsonrpc"] isEqual:@"2.0"] ||
            ![reply[@"id"] isEqual:requestId] || reply[@"error"])
            throw std::runtime_error("Invalid or failed MCP response");
        return dict(reply[@"result"]);
    }
};
McpHTTP::McpHTTP(std::string endpoint,std::string bearer):p_(std::make_unique<Impl>()) {
    NSURLComponents *url=[NSURLComponents componentsWithString:ns(endpoint)];
    if (![url.scheme.lowercaseString isEqual:@"https"] || !url.host.length ||
        url.user || url.password || url.fragment)
        throw std::invalid_argument("Use an HTTPS MCP endpoint without userinfo or fragment");
    p_->endpoint=url.URL;
    p_->bearer=ns(bearer);
    NSURLSessionConfiguration *config=[NSURLSessionConfiguration ephemeralSessionConfiguration];
    config.HTTPShouldSetCookies=NO;
    config.URLCredentialStorage=nil;
    config.URLCache=nil;
    p_->session=[NSURLSession sessionWithConfiguration:config
                        delegate:[[VMNoRedirect alloc] init] delegateQueue:nil];
}
McpHTTP::~McpHTTP() { [p_->session invalidateAndCancel]; }
InitResult McpHTTP::initialize(std::uint64_t id,const std::string& version) {
    NSDictionary *result=p_->rpc(@"initialize",@{@"protocolVersion":ns(version),
       @"capabilities":@{},@"clientInfo":@{@"name":@"VoiceMCPAgent",@"version":@"0.1.0"}},@(id));
    p_->version=ns(cpp(result[@"protocolVersion"]));
    return {cpp(p_->version)};
}
void McpHTTP::initialized() { p_->rpc(@"notifications/initialized",nil,nil); }
std::pair<std::vector<Tool>,std::optional<std::string>>
McpHTTP::list(std::uint64_t id,const std::optional<std::string>& cursor) {
    NSDictionary *result=p_->rpc(@"tools/list",cursor ? @{@"cursor":ns(*cursor)} : @{},@(id));
    NSArray *items=result[@"tools"];
    if (![items isKindOfClass:[NSArray class]]) throw std::runtime_error("Invalid MCP tools");
    std::vector<Tool> tools;
    for (NSObject *item in items) {
        NSDictionary *t=dict(item);
        tools.push_back({cpp(t[@"name"]),cpp(t[@"description"] ?: @""),json(dict(t[@"inputSchema"]))});
    }
    std::optional<std::string> next;
    if (result[@"nextCursor"]) next=cpp(result[@"nextCursor"]);
    return {std::move(tools),std::move(next)};
}
ToolResult McpHTTP::call(std::uint64_t id,const ToolCall& call) {
    NSDictionary *args=dict(decode([ns(call.argumentsJson) dataUsingEncoding:NSUTF8StringEncoding]));
    auto result=p_->rpc(@"tools/call",@{@"name":ns(call.name),@"arguments":args},@(id));
    return {call.id,json(result),[result[@"isError"] boolValue]!=NO};
}
}
