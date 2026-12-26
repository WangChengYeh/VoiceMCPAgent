#import <Foundation/Foundation.h>
#import <WebKit/WebKit.h>

NS_ASSUME_NONNULL_BEGIN

// Host supplies secrets from its native secure store only after explicit
// authorization. Required keys: tunnelID, runtimeKey, localURL, allowedTools.
// Optional keys: organizationID, localToken.
// The resolver must only return profiles authorized for this exact user and
// the native app's chosen Local MCP server. Never source this dictionary from JS.
typedef NSDictionary<NSString *, id> * _Nullable (^VMAProfileResolver)(NSString *profile);
typedef BOOL (^VMATrustCheck)(WKScriptMessage *message);

API_AVAILABLE(ios(14.0))
@interface VMATunnelBridge : NSObject <WKScriptMessageHandlerWithReply>
- (instancetype)initWithProfileResolver:(VMAProfileResolver)resolver
                             trustCheck:(VMATrustCheck)trustCheck NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
- (void)stop; // host lifecycle/consent revocation; non-blocking
@end

NS_ASSUME_NONNULL_END
