#pragma once

#include "TapeState.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace tape
{
using FrameIndex = std::int64_t;
using Stereo = std::array<float, 2>;
using TapeFrame = std::array<Stereo, trackCount>;
inline constexpr FrameIndex tapeFrameCount = static_cast<FrameIndex>(tapeEnd);
inline constexpr float maximumStoredSample = 64.0f;
inline constexpr std::size_t diskBlockFrames = 1024;

class TrackStorage
{
public:
    explicit TrackStorage(std::filesystem::path folder);

    // Use only from one thread at a time. Each published take is immutable.
    void read(FrameIndex start, TapeFrame* destination, std::size_t count);
    unsigned revision() const noexcept { return nextGeneration; }
    FrameIndex recordedEnd() const noexcept;
    const std::filesystem::path& directory() const noexcept { return folder; }
    void copyCommittedTo(const std::filesystem::path&) const;
    bool hasAudioAtOrAfter(FrameIndex, TrackMask) const;
    void beginTake(FrameIndex start, TrackMask tracks);
    void append(const TapeFrame* frames, std::size_t count);
    void finishTake(bool publish);

    bool hasInterruptedTake() const { return std::filesystem::exists(folder / "pending"); }

private:
    struct Span
    {
        FrameIndex start = 0;
        FrameIndex end = 0;
        FrameIndex takeStart = 0;
        unsigned generation = 0;
    };
    using Index = std::array<std::vector<Span>, trackCount>;

    static void replace(Index&, Span, TrackMask);
    std::filesystem::path generationPath(unsigned generation) const;
    static std::filesystem::path trackPath(const std::filesystem::path&, std::size_t track);
    void closeWriters();
    void archivePending();

    struct Reader
    {
        unsigned generation = 0;
        std::ifstream input;
    };

    std::filesystem::path folder;
    Index index;
    std::array<Reader, trackCount> readers;
    unsigned nextGeneration = 1;
    FrameIndex takeStart = 0;
    FrameIndex written = 0;
    TrackMask armed = 0;
    std::array<std::ofstream, trackCount> writers;
};
}
