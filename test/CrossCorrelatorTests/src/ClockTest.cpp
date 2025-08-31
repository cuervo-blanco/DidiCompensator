#define UNIT_TESTING
#include "doctest/doctest.h"
#include "DidiCompensate/dsp/Clock.h"
#include "DidiCompensate/dsp/CrossCorrelator.h"
#include "Global.h"

using namespace audio_plugin::dsp;
using namespace audio_plugin::core;

TEST_CASE("Clock completes once at target ms across varying block sizes")
{
    Clock clk;
    clk.prepare(sampleRate);
    clk.start(50.0);

    int blocksToEdge = 0;
    int edgeCount = 0;
    int64_t totalSamples = 0;

    const int sizes[] = {128, 256, 64, 512, 32, 256, 128, 1024};

    for(int pass = 0; pass < 64 && ! clk.isDone(); ++pass) {
        const int n = sizes[pass % (int) (sizeof(sizes) / sizeof(sizes[0]))];
        totalSamples += n;
        const bool justFinished = clk.processBlockSamples(n);
        if(justFinished) {
            ++edgeCount;
            blocksToEdge = pass + 1;
        }
    }

    CHECK(clk.isDone());
    CHECK(edgeCount == 1);
    CHECK(totalSamples >= 2400);
    CHECK(totalSamples < 2400 + 1024);
}

TEST_CASE("CrossCorrelator tick flips isReady after 50 ms")
{
    CrossCorrelator xcorr;

    DelayHistory dh;
    const std::atomic<float> threshold = 0.5f;
    const std::atomic<float> referenceTrack = 0;

    xcorr.initialize(sampleRate);
    xcorr.setDelay(&dh, maxDelay);
    xcorr.setSize(bufferSize, windowSize, channelCount);
    xcorr.setParameters(&referenceTrack, &threshold);
    xcorr.clear();

    xcorr._testPrepareClock(sampleRate);
    xcorr._testSetIsReady(false);
    xcorr._testClock().start(50.0);

    int ticks = 0;
    for(; ticks < 64 && ! xcorr._testIsReady(); ++ticks) {
        xcorr.tick(bufferSize);
    }

    CHECK(xcorr._testIsReady());
    CHECK(ticks >= 8);
    CHECK(ticks <= 16);
}
