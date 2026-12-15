// Exercise the record/play transition without opening an audio device.
#include "core/ClientPuduMonitor.h"

#include <QCoreApplication>
#include <cstdio>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    AetherSDR::ClientPuduMonitor monitor;
    int muteRequests = 0;
    int releases = 0;
    int playbackStops = 0;
    QObject::connect(&monitor, &AetherSDR::ClientPuduMonitor::muteRxRequested,
                     [&](bool mute) { mute ? ++muteRequests : ++releases; });
    QObject::connect(&monitor, &AetherSDR::ClientPuduMonitor::playbackStopped,
                     [&] { ++playbackStops; });

    // An empty playback after a failed capture must release any held mute.
    monitor.startPlayback();
    if (releases != 1 || playbackStops != 1) {
        std::fprintf(stderr, "Empty playback did not release the receiver\n");
        return 1;
    }
    // A queued PLAY from the replaced clip can arrive after REC starts.
    monitor.startRecording();
    monitor.startPlayback();
    if (!monitor.isRecording() || monitor.isPlaying() || muteRequests != 1
        || releases != 1 || playbackStops != 1) {
        std::fprintf(stderr, "PLAY interrupted the recording or released its mute\n");
        return 1;
    }
    return 0;
}
