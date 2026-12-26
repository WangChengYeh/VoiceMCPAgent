#import "Voice.h"
#import <AVFoundation/AVFoundation.h>
#import <Speech/Speech.h>

@interface VMVoice ()
@property(nonatomic,strong) AVAudioEngine *engine;
@property(nonatomic,strong) SFSpeechRecognizer *recognizer;
@property(nonatomic,strong) SFSpeechAudioBufferRecognitionRequest *request;
@property(nonatomic,strong) SFSpeechRecognitionTask *task;
@property(nonatomic,strong) AVSpeechSynthesizer *synthesizer;
@property(nonatomic) BOOL tapInstalled;
@property(nonatomic) NSUInteger generation;
@end
@implementation VMVoice
- (instancetype)init {
    if ((self = [super init])) {
        _engine = [[AVAudioEngine alloc] init];
        _synthesizer = [[AVSpeechSynthesizer alloc] init];
    }
    return self;
}
- (NSError *)error:(NSString *)description {
    return [NSError errorWithDomain:@"VoiceMCPAgent.Voice" code:1
                           userInfo:@{NSLocalizedDescriptionKey:description}];
}
- (void)startWithLocale:(NSString *)locale requireOnDevice:(BOOL)onDevice
               handler:(VMTranscriptHandler)handler {
    [self cancel]; [self stopSpeaking];
    NSUInteger generation = self.generation;
    [SFSpeechRecognizer requestAuthorization:^(SFSpeechRecognizerAuthorizationStatus status) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (generation != self.generation) return;
            if (status != SFSpeechRecognizerAuthorizationStatusAuthorized) {
                handler(nil,YES,[self error:@"Speech recognition permission denied"]);
                return;
            }
            [[AVAudioSession sharedInstance] requestRecordPermission:^(BOOL granted) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    if (generation != self.generation) return;
                    if (!granted) {
                        handler(nil,YES,[self error:@"Microphone permission denied"]);
                        return;
                    }
                    [self begin:locale onDevice:onDevice handler:handler generation:generation];
                });
            }];
        });
    }];
}
- (void)begin:(NSString *)locale onDevice:(BOOL)onDevice
       handler:(VMTranscriptHandler)handler generation:(NSUInteger)generation {
    self.recognizer = [[SFSpeechRecognizer alloc] initWithLocale:
        [[NSLocale alloc] initWithLocaleIdentifier:locale]];
    if (!self.recognizer.isAvailable ||
        (onDevice && !self.recognizer.supportsOnDeviceRecognition)) {
        handler(nil,YES,[self error:@"Requested speech recognition is unavailable"]);
        return;
    }
    NSError *error = nil;
    AVAudioSession *session = [AVAudioSession sharedInstance];
    if (![session setCategory:AVAudioSessionCategoryPlayAndRecord
                          mode:AVAudioSessionModeDefault
                       options:AVAudioSessionCategoryOptionDefaultToSpeaker error:&error] ||
        ![session setActive:YES error:&error]) {
        handler(nil,YES,error); return;
    }
    self.request = [[SFSpeechAudioBufferRecognitionRequest alloc] init];
    self.request.shouldReportPartialResults = YES;
    self.request.requiresOnDeviceRecognition = onDevice;
    AVAudioInputNode *node = self.engine.inputNode;
    AVAudioFormat *format = [node outputFormatForBus:0];
    if (format.channelCount == 0 || format.sampleRate == 0) {
        [self cancel]; handler(nil,YES,[self error:@"No audio input"]); return;
    }
    SFSpeechAudioBufferRecognitionRequest *request = self.request;
    [node installTapOnBus:0 bufferSize:1024 format:format
                   block:^(AVAudioPCMBuffer *buffer, AVAudioTime *when) {
        (void)when;
        [request appendAudioPCMBuffer:buffer];
    }];
    self.tapInstalled = YES;
    __weak VMVoice *weakSelf = self;
    self.task = [self.recognizer recognitionTaskWithRequest:request
           resultHandler:^(SFSpeechRecognitionResult *result, NSError *err) {
        dispatch_async(dispatch_get_main_queue(), ^{
            VMVoice *owner = weakSelf;
            if (!owner || generation != owner.generation) return;
            BOOL final = err != nil || result.isFinal;
            NSString *text = result.bestTranscription.formattedString;
            if (final) [owner cancel];
            handler(text,final,err);
        });
    }];
    [self.engine prepare];
    if (![self.engine startAndReturnError:&error]) {
        [self cancel]; handler(nil,YES,error);
    }
}
- (void)finish {
    [self.engine stop];
    if (self.tapInstalled) {
        [self.engine.inputNode removeTapOnBus:0]; self.tapInstalled = NO;
    }
    [self.request endAudio];
}
- (void)cancel {
    ++self.generation;
    [self finish];
    [self.task cancel]; self.task = nil; self.request = nil;
}
- (void)speak:(NSString *)text locale:(NSString *)locale {
    [self cancel];
    [self stopSpeaking];
    AVSpeechUtterance *utterance = [[AVSpeechUtterance alloc] initWithString:text];
    utterance.voice = [AVSpeechSynthesisVoice voiceWithLanguage:locale];
    [self.synthesizer speakUtterance:utterance];
}
- (void)stopSpeaking {
    [self.synthesizer stopSpeakingAtBoundary:AVSpeechBoundaryImmediate];
}
@end
