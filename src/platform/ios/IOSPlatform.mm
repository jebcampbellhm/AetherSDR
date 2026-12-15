#include "core/AppActivity.h"
#include "core/LogManager.h"
#include "IOSMicrophone.h"

#import <AVFoundation/AVFoundation.h>

namespace AetherSDR {

// iOS controls process lifetime. App Nap's macOS activity API is unavailable;
// foreground audio is scheduled by Qt Multimedia's native iOS audio backend.
void keepAppActive()
{
}

// Qt opens the input AudioUnit before QAudioSource::start activates its
// recording session. RemoteIO rejects initialization in playback mode.
bool prepareIOSMicrophone()
{
    if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]
        != AVAuthorizationStatusAuthorized) {
        qCWarning(lcAudio) << "iPad microphone permission unavailable";
        return false;
    }
    AVAudioSession* session = AVAudioSession.sharedInstance;
    NSError* error = nil;
    if (![session setCategory:AVAudioSessionCategoryPlayAndRecord error:&error]
        || ![session setActive:YES error:&error]) {
        qCWarning(lcAudio) << "Cannot prepare iPad microphone session" << error.code;
        finishIOSMicrophone();
        return false;
    }
    return true;
}

void finishIOSMicrophone()
{
    AVAudioSession* session = AVAudioSession.sharedInstance;
    // Qt may already have restored playback when the source was destroyed.
    // Do not deactivate the receiver and sidetone sinks sharing this session.
    NSError* error = nil;
    if ([session.category isEqualToString:AVAudioSessionCategoryPlayAndRecord]
        && ![session setCategory:AVAudioSessionCategoryPlayback error:&error]) {
        qCWarning(lcAudio) << "Cannot restore iPad playback session" << error.code;
    }
}

} // namespace AetherSDR
