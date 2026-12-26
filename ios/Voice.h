#import <Foundation/Foundation.h>
NS_ASSUME_NONNULL_BEGIN
typedef void (^VMTranscriptHandler)(NSString * _Nullable text, BOOL final, NSError * _Nullable error);
// Main-thread-only push-to-talk. Explicit permission is requested on start.
@interface VMVoice : NSObject
- (void)startWithLocale:(NSString *)locale
      requireOnDevice:(BOOL)requireOnDevice
              handler:(VMTranscriptHandler)handler;
- (void)finish;
- (void)cancel;
- (void)speak:(NSString *)text locale:(NSString *)locale;
- (void)stopSpeaking;
@end
NS_ASSUME_NONNULL_END
