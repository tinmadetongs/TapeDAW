#include "EffectsBus.h"


namespace tape
{
void EffectsBus::prepare(double rate) noexcept
{
    hall.prepare(rate);
    delay.prepare(rate);
    chorus.prepare(rate);
    wet = {};
}

void EffectsBus::publish(const FxRackSettings& fx, const std::array<Track, trackCount>& tracks) noexcept
{
    for (std::size_t i = 0; i < trackCount; ++i)
        for (std::size_t bus = 0; bus < sends[i].size(); ++bus)
            targetSends[i][bus].store(tracks[i].sends[bus], std::memory_order_relaxed);
    hallTime.store(fx.hallTime, std::memory_order_relaxed);
    size.store(fx.hallSize, std::memory_order_relaxed);
    hallQuality.store(fx.hallQuality, std::memory_order_relaxed);
    bypass.store(fx.hallBypassed, std::memory_order_relaxed);
    delayTime.store(fx.delayTime, std::memory_order_relaxed);
    delayQuality.store(fx.delayQuality, std::memory_order_relaxed);
    power.store(fx.delayEnabled, std::memory_order_relaxed);
    width.store(fx.chorusWidth, std::memory_order_relaxed);
    depth.store(fx.chorusDepth, std::memory_order_relaxed);
    chorusTime.store(fx.chorusDelay, std::memory_order_relaxed);
    feedback.store(fx.chorusFeedback, std::memory_order_relaxed);
    chorusBypass.store(fx.chorusBypassed, std::memory_order_relaxed);
    unsigned packed = 0;
    TrackMask assigned = 0;
    for (std::size_t processor = 0; processor < fxProcessorCount; ++processor)
    {
        const auto track = fx.routing.returns[processor];
        if (track < 0 || track >= static_cast<int>(trackCount))
            continue;
        const auto bit = TrackMask{1} << track;
        if ((assigned & bit) == 0)
            packed |= static_cast<unsigned>(track + 1) << (4 * processor);
        assigned |= bit;
    }
    for (std::size_t bus = 0; bus < fx.routing.sends.size(); ++bus)
        packed |= (static_cast<unsigned>(fx.routing.sends[bus]) & 3u) << (12 + 2 * bus);
    routes.store(packed);
}

void EffectsBus::beginBlock() noexcept
{
    const auto assigned = routes.load();
    for (std::size_t processor = 0; processor < fxProcessorCount; ++processor)
        routing.returns[processor] = static_cast<int>((assigned >> (4 * processor)) & 15u) - 1;
    for (std::size_t bus = 0; bus < routing.sends.size(); ++bus)
        routing.sends[bus] = static_cast<FxProcessor>((assigned >> (12 + 2 * bus)) & 3u);
    returnTracks = routing.returnMask();
    for (std::size_t i = 0; i < trackCount; ++i)
        for (std::size_t bus = 0; bus < sends[i].size(); ++bus)
            sends[i][bus] = targetSends[i][bus].load(std::memory_order_relaxed);
    hall.configure(hallTime.load(std::memory_order_relaxed), size.load(std::memory_order_relaxed),
                   hallQuality.load(std::memory_order_relaxed), bypass.load(std::memory_order_relaxed));
    delay.configure(delayTime.load(std::memory_order_relaxed), delayQuality.load(std::memory_order_relaxed),
                    power.load(std::memory_order_relaxed));
    chorus.configure(width.load(std::memory_order_relaxed), depth.load(std::memory_order_relaxed),
                     chorusTime.load(std::memory_order_relaxed), feedback.load(std::memory_order_relaxed),
                     chorusBypass.load(std::memory_order_relaxed));
}

bool EffectsBus::isReturn(std::size_t track) const noexcept
{
    return (returnTracks & (TrackMask{1} << track)) != 0;
}

TrackMask EffectsBus::returnMask() const noexcept { return returnTracks; }

Stereo EffectsBus::output(std::size_t track) const noexcept
{
    for (std::size_t processor = 0; processor < wet.size(); ++processor)
        if (routing.returns[processor] == static_cast<int>(track))
            return wet[processor];
    return {};
}

void EffectsBus::send(std::size_t track, const Stereo& postFader, FxSends& sum) const noexcept
{
    // Excluding all assigned returns keeps the graph free of feedback cycles.
    if (isReturn(track))
        return;
    for (std::size_t bus = 0; bus < routing.sends.size(); ++bus)
    {
        const auto destination = routing.sends[bus];
        if (destination != FxProcessor::off && routing.returns[static_cast<std::size_t>(destination) - 1] >= 0)
            for (std::size_t side = 0; side < postFader.size(); ++side)
                sum[bus][side] += postFader[side] * sends[track][bus];
    }
}

void EffectsBus::advance(const FxSends& input) noexcept
{
    std::array<Stereo, fxProcessorCount> excitation {};
    for (std::size_t bus = 0; bus < routing.sends.size(); ++bus)
    {
        const auto destination = routing.sends[bus];
        if (destination != FxProcessor::off)
        {
            auto& sum = excitation[static_cast<std::size_t>(destination) - 1];
            sum[0] += input[bus][0];
            sum[1] += input[bus][1];
        }
    }

    wet[0] = hall.process(excitation[0]);
    const auto echo = delay.process(0.5f * (excitation[1][0] + excitation[1][1]));
    wet[1] = { echo, echo };
    wet[2] = chorus.process(excitation[2]);
}
}
