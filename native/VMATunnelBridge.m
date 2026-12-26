#import "VMATunnelBridge.h"
#import <VoiceMCPAgent/VoiceMCPAgent.h>

@interface VMATunnelBridge ()
@property(nonatomic, strong) MobileClient *client;
@property(nonatomic, copy) VMAProfileResolver resolver;
@property(nonatomic, copy) VMATrustCheck trustCheck;
@end

static NSString *VMAString(id value) {
    return [value isKindOfClass:NSString.class] ? value : @"";
}

@implementation VMATunnelBridge
- (instancetype)initWithProfileResolver:(VMAProfileResolver)resolver
                             trustCheck:(VMATrustCheck)trustCheck {
    self = [super init];
    if (self) {
        _resolver = [resolver copy];
        _trustCheck = [trustCheck copy];
        _client = MobileNewClient();
    }
    return self;
}

- (void)stop {
    [self.client stop];
}

- (NSDictionary *)status {
    NSData *data = [[self.client statusJSON] dataUsingEncoding:NSUTF8StringEncoding];
    id value = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
    return [value isKindOfClass:NSDictionary.class] ? value : @{@"phase": @"unavailable"};
}

- (void)userContentController:(WKUserContentController *)controller
     didReceiveScriptMessage:(WKScriptMessage *)message
                replyHandler:(void (^)(id _Nullable, NSString * _Nullable))replyHandler {
    (void)controller;
    if (!message.frameInfo.isMainFrame || !self.trustCheck || !self.trustCheck(message)) {
        replyHandler(nil, @"voice_mcp_origin_not_authorized"); return;
    }
    if (![message.body isKindOfClass:NSDictionary.class]) {
        replyHandler(nil, @"voice_mcp_bad_request"); return;
    }
    NSDictionary *body = message.body;
    NSString *action = VMAString(body[@"action"]);
    if ([action isEqualToString:@"status"] && body.count == 1) {
        replyHandler([self status], nil); return;
    }
    if ([action isEqualToString:@"stop"] && body.count == 1) {
        [self stop]; replyHandler([self status], nil); return;
    }
    if (![action isEqualToString:@"start"] || body.count != 2 || !body[@"credentialProfile"]) {
        replyHandler(nil, @"voice_mcp_bad_request"); return;
    }
    NSString *profile = VMAString(body[@"credentialProfile"]);
    if (profile.length == 0 || profile.length > 256 || !self.resolver) {
        replyHandler(nil, @"voice_mcp_profile_not_authorized"); return;
    }
    NSDictionary *config = self.resolver(profile);
    if (![config isKindOfClass:NSDictionary.class] || ![config[@"allowedTools"] isKindOfClass:NSArray.class] ||
        ![NSJSONSerialization isValidJSONObject:config[@"allowedTools"]]) {
        replyHandler(nil, @"voice_mcp_profile_not_authorized"); return;
    }
    NSData *tools = [NSJSONSerialization dataWithJSONObject:config[@"allowedTools"] options:0 error:NULL];
    NSString *allowlist = tools ? [[NSString alloc] initWithData:tools encoding:NSUTF8StringEncoding] : nil;
    NSError *error = nil;
    BOOL ok = allowlist && [self.client start:VMAString(config[@"tunnelID"])
                                  runtimeKey:VMAString(config[@"runtimeKey"])
                              organizationID:VMAString(config[@"organizationID"])
                                    localURL:VMAString(config[@"localURL"])
                                  localToken:VMAString(config[@"localToken"])
                            allowedToolsJSON:allowlist
                                       error:&error];
    // Never expose raw native/SDK error data or a credential dictionary.
    if (!ok) {replyHandler(nil, @"voice_mcp_start_rejected"); return;}
    replyHandler([self status], nil);
}
@end
