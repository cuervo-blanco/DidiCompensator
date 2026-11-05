#include "DidiCompensator/editor/EditorTelemetryPresenter.h"
#include <doctest/doctest.h>

#include <array>

namespace {
using didi_compensator::editor::EditorTelemetryPresenter;
using didi_compensator::editor::TelemetryInput;

// Four active inputs: reference 0, measured 1 and 2, channel 3 excluded from alignment.
auto lockedFourChannelInput() -> TelemetryInput
{
    TelemetryInput input;
    auto& state = input.state;
    state.inputChannelCount = 4;
    state.referenceChannel = 0;
    state.compensationEnabled = true;
    state.analysisPrimed = true;
    state.sampleRateHz = 48000.0f;
    for(size_t channel = 1; channel < 4; ++channel) {
        state.channels[channel].signalPresent = true;
        state.channels[channel].estimateAccepted = true;
        state.channels[channel].postCorrelationAvailable = true;
    }
    state.channels[1].postCorrelation = 0.8f;
    state.channels[2].postCorrelation = 0.3f;
    state.channels[3].postCorrelation = 0.1f;
    input.channelNames = {"Boom", "Lav A", "Lav B", "Plant", "Channel 5", "Channel 6", "Channel 7", "Channel 8"};
    input.channelAlignmentEnabled = {true, true, true, false, true, true, true, true};
    return input;
}
} // namespace

TEST_CASE("telemetry presenter maps each channel's name and alignment flag to its own row")
{
    EditorTelemetryPresenter presenter;
    const auto presentation = presenter.build(lockedFourChannelInput(), 25.0, 1);
    const auto& rows = presentation.channelRows;

    CHECK(rows[0].titleText == "Boom");
    CHECK(rows[1].titleText == "Lav A");
    CHECK(rows[3].titleText == "Plant");
    CHECK(rows[5].titleText == "Channel 6");
    CHECK(rows[0].roleText == "Reference path");
    CHECK(rows[1].roleText == "Measured path");
    CHECK(rows[3].roleText == "Excluded path");
    CHECK(rows[5].roleText == "Unavailable");
    CHECK(rows[2].alignmentEnabled);
    CHECK_FALSE(rows[3].alignmentEnabled);
    CHECK(rows[3].alignmentButtonEnabled);
    CHECK_FALSE(rows[5].alignmentButtonEnabled);
    CHECK(presentation.referenceChannelSelectable
          == std::array<bool, 8> {true, true, true, false, false, false, false, false});
    CHECK(presentation.overview.statusText == "Locked");
    // Channel 3 correlates worst but is excluded, so channel 2 is the weakest measured path.
    CHECK(presentation.overview.weakestPathValueText == "0.30");
    CHECK(presentation.overview.weakestPathDetailText == "Lav B");
}

TEST_CASE("telemetry presenter names a blank weakest path by its channel number")
{
    auto input = lockedFourChannelInput();
    input.channelNames[2] = "  ";
    EditorTelemetryPresenter presenter;
    CHECK(presenter.build(input, 25.0, 1).overview.weakestPathDetailText == "Channel 3");
}

TEST_CASE("telemetry presenter keeps an excluded reference selectable and reports a missing measured path")
{
    auto input = lockedFourChannelInput();
    input.channelAlignmentEnabled.fill(false);
    EditorTelemetryPresenter presenter;
    const auto presentation = presenter.build(input, 25.0, 1);

    CHECK(presentation.referenceChannelSelectable
          == std::array<bool, 8> {true, false, false, false, false, false, false, false});
    CHECK(presentation.channelRows[1].roleText == "Excluded path");
    CHECK(presentation.overview.statusText == "Need path");
    CHECK(presentation.overview.weakestPathDetailText == "--");
}
