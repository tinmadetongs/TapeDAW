#include "TrackStorage.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace tape
{
namespace fs = std::filesystem;
namespace
{
static_assert(sizeof(Stereo) == 8 && std::numeric_limits<float>::is_iec559,
              "Tape storage uses two IEEE 754 32-bit floats per frame");

void require(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}
}

TrackStorage::TrackStorage(fs::path location) : folder(std::move(location))
{
    fs::create_directories(folder);
    std::vector<unsigned> generations;
    for (const auto& entry : fs::directory_iterator(folder))
    {
        const auto name = entry.path().filename().string();
        if (name.compare(0, 5, "take-") != 0)
            continue;

        unsigned generation = 0;
        const auto end = name.data() + name.size();
        const auto result = std::from_chars(name.data() + 5, end, generation);
        require(fs::is_directory(entry.symlink_status()) && result.ec == std::errc{} && result.ptr == end
                    && generation != 0 && generation < std::numeric_limits<unsigned>::max()
                    && name == generationPath(generation).filename().string(),
                "Invalid take folder in the working cassette.");
        generations.push_back(generation);
    }

    std::sort(generations.begin(), generations.end());
    for (const auto generation : generations)
    {
        const auto path = generationPath(generation);
        require(fs::is_regular_file(fs::symlink_status(path / "take.txt")), "Invalid cassette take header.");
        std::ifstream header(path / "take.txt");
        std::string signature;
        FrameIndex start = -1;
        FrameIndex count = 0;
        TrackMask mask = 0;
        require(static_cast<bool>(header >> signature >> start >> count >> mask)
                    && signature == "TapeDAW-48k-f32-v1"
                    && start >= 0 && start < tapeFrameCount && count > 0
                    && count <= tapeFrameCount - start && mask != 0 && mask <= allTracks,
                "Invalid take header in the working cassette.");
        for (std::size_t track = 0; track < trackCount; ++track)
            if ((mask & (TrackMask{1} << track)) != 0)
            {
                const auto audio = trackPath(path, track);
                require(fs::is_regular_file(fs::symlink_status(audio))
                            && fs::file_size(audio) == static_cast<std::uintmax_t>(count) * sizeof(Stereo),
                        "A committed track file is missing or has the wrong length.");
            }
        replace(index, { start, start + count, start, generation }, mask);
        nextGeneration = generation + 1;
    }
}

fs::path TrackStorage::generationPath(unsigned generation) const
{
    return folder / ("take-" + std::to_string(generation));
}

fs::path TrackStorage::trackPath(const fs::path& path, std::size_t track)
{
    return path / ("track-" + std::to_string(track + 1) + ".f32");
}

void TrackStorage::replace(Index& target, Span added, TrackMask mask)
{
    for (std::size_t track = 0; track < trackCount; ++track)
    {
        if ((mask & (TrackMask{1} << track)) == 0)
            continue;

        auto& spans = target[track];
        const auto first = std::lower_bound(spans.begin(), spans.end(), added.start,
            [](const Span& span, FrameIndex start) { return span.end <= start; });
        const auto last = std::lower_bound(first, spans.end(), added.end,
            [](const Span& span, FrameIndex end) { return span.start < end; });

        std::array<Span, 3> replacement {};
        std::size_t size = 0;
        if (first != last && first->start < added.start)
        {
            replacement[size] = *first;
            replacement[size++].end = added.start;
        }
        replacement[size++] = added;
        if (first != last && (last - 1)->end > added.end)
        {
            replacement[size] = *(last - 1);
            replacement[size++].start = added.end;
        }
        const auto insertion = spans.erase(first, last);
        spans.insert(insertion, replacement.begin(), replacement.begin() + size);
    }
}

void TrackStorage::read(FrameIndex start, TapeFrame* destination, std::size_t count)
{
    require(start >= 0 && start <= tapeFrameCount && count <= diskBlockFrames, "Invalid tape read.");
    std::fill_n(destination, count, TapeFrame{});
    const auto end = start + static_cast<FrameIndex>(count);
    std::array<Stereo, diskBlockFrames> samples {};

    for (std::size_t track = 0; track < trackCount; ++track)
    {
        const auto& spans = index[track];
        auto span = std::lower_bound(spans.begin(), spans.end(), start,
            [](const Span& candidate, FrameIndex first) { return candidate.end <= first; });
        for (; span != spans.end() && span->start < end; ++span)
        {
            const auto first = std::max(start, span->start);
            const auto length = static_cast<std::size_t>(std::min(end, span->end) - first);
            const auto bytes = static_cast<std::streamsize>(length * sizeof(Stereo));
            auto& reader = readers[track];
            if (reader.generation != span->generation || !reader.input.is_open())
            {
                if (reader.input.is_open())
                    reader.input.close();
                reader.input.open(trackPath(generationPath(span->generation), track), std::ios::binary);
                require(static_cast<bool>(reader.input), "Unable to open committed audio.");
                reader.generation = span->generation;
            }
            reader.input.clear();
            reader.input.seekg(static_cast<std::streamoff>(first - span->takeStart)
                                   * static_cast<std::streamoff>(sizeof(Stereo)));
            require(static_cast<bool>(reader.input.read(reinterpret_cast<char*>(samples.data()), bytes)),
                    "Unable to read committed audio from disk.");
            const auto offset = static_cast<std::size_t>(first - start);
            for (std::size_t i = 0; i < length; ++i)
            {
                require(std::isfinite(samples[i][0]) && std::isfinite(samples[i][1])
                            && std::abs(samples[i][0]) <= maximumStoredSample && std::abs(samples[i][1]) <= maximumStoredSample,
                        "A committed track contains invalid audio samples.");
                destination[offset + i][track] = samples[i];
            }
        }
    }
}

FrameIndex TrackStorage::recordedEnd() const noexcept
{
    FrameIndex end = 0;
    for (const auto& spans : index)
        if (!spans.empty())
            end = std::max(end, spans.back().end);
    return end;
}

void TrackStorage::copyCommittedTo(const fs::path& destination) const
{
    require(fs::create_directory(destination), "Could not create the cassette snapshot.");
    for (const auto& entry : fs::directory_iterator(folder))
    {
        const auto name = entry.path().filename().string();
        if (name.compare(0, 5, "take-") != 0)
            continue;
        require(fs::is_directory(entry.symlink_status()), "Invalid cassette take directory.");
        const auto headerPath = entry.path() / "take.txt";
        require(fs::is_regular_file(fs::symlink_status(headerPath)), "Invalid cassette take header.");
        std::ifstream header(headerPath);
        std::string signature;
        FrameIndex start = 0, count = 0;
        TrackMask tracks = 0;
        require(static_cast<bool>(header >> signature >> start >> count >> tracks)
                    && signature == "TapeDAW-48k-f32-v1" && tracks != 0 && tracks <= allTracks,
                "Could not read the cassette take header.");
        const auto copy = destination / entry.path().filename();
        fs::create_directory(copy);
        fs::copy_file(headerPath, copy / "take.txt");
        for (std::size_t track = 0; track < trackCount; ++track)
            if ((tracks & (TrackMask{1} << track)) != 0)
            {
                const auto source = trackPath(entry.path(), track);
                require(fs::is_regular_file(fs::symlink_status(source)), "Invalid cassette audio file.");
                fs::copy_file(source, trackPath(copy, track));
            }
    }
}

bool TrackStorage::hasAudioAtOrAfter(FrameIndex start, TrackMask tracks) const
{
    for (std::size_t track = 0; track < trackCount; ++track)
        if ((tracks & (TrackMask{1} << track)) != 0
            && std::any_of(index[track].begin(), index[track].end(),
                           [start](const Span& span) { return span.end > start; }))
            return true;
    return false;
}

void TrackStorage::beginTake(FrameIndex start, TrackMask tracks)
{
    require(armed == 0 && tracks != 0 && tracks <= allTracks && start >= 0 && start < tapeFrameCount,
            "Invalid recording destination.");
    require(nextGeneration < std::numeric_limits<unsigned>::max(), "The take index is full.");
    archivePending();
    require(fs::create_directory(folder / "pending"), "Unable to reserve a recording folder.");

    takeStart = start;
    written = 0;
    armed = tracks;
    try
    {
        for (std::size_t track = 0; track < trackCount; ++track)
        {
            if ((armed & (TrackMask{1} << track)) == 0)
                continue;
            auto& writer = writers[track];
            writer.clear();
            writer.open(trackPath(folder / "pending", track), std::ios::binary | std::ios::trunc);
            require(static_cast<bool>(writer), "Unable to open a recording file.");
        }
    }
    catch (...)
    {
        closeWriters();
        armed = 0;
        throw;
    }
}

void TrackStorage::append(const TapeFrame* frames, std::size_t count)
{
    require(armed != 0 && count <= diskBlockFrames
                && static_cast<FrameIndex>(count) <= tapeFrameCount - takeStart - written,
            "Recording write exceeds the tape bounds.");
    std::array<Stereo, diskBlockFrames> samples {};
    for (std::size_t track = 0; track < trackCount; ++track)
    {
        if ((armed & (TrackMask{1} << track)) == 0)
            continue;
        for (std::size_t i = 0; i < count; ++i)
            samples[i] = frames[i][track];
        require(static_cast<bool>(writers[track].write(reinterpret_cast<const char*>(samples.data()),
                                                       static_cast<std::streamsize>(count * sizeof(Stereo)))),
                "Unable to write recording data to disk.");
    }
    written += static_cast<FrameIndex>(count);
}

void TrackStorage::closeWriters()
{
    for (auto& writer : writers)
        if (writer.is_open())
            writer.close();
}

void TrackStorage::archivePending()
{
    const auto pending = folder / "pending";
    if (!fs::exists(pending))
        return;

    for (unsigned attempt = 1; attempt < std::numeric_limits<unsigned>::max(); ++attempt)
    {
        const auto archived = folder / ("interrupted-" + std::to_string(attempt));
        if (!fs::exists(archived))
        {
            fs::rename(pending, archived);
            return;
        }
    }
    throw std::runtime_error("Unable to archive an unpublished take.");
}

void TrackStorage::finishTake(bool publish)
{
    if (armed == 0)
        return;

    const auto mask = armed;
    armed = 0;
    closeWriters();
    if (!publish)
        return;
    if (written == 0)
    {
        fs::remove_all(folder / "pending");
        return;
    }

    const auto pending = folder / "pending";
    for (std::size_t track = 0; track < trackCount; ++track)
        if ((mask & (TrackMask{1} << track)) != 0)
            require(!writers[track].fail()
                        && fs::file_size(trackPath(pending, track)) == static_cast<std::uintmax_t>(written) * sizeof(Stereo),
                    "Unable to finalize a recording file.");

    // Prepare the new index before publishing the directory. An allocation
    // failure or a failed rename leaves the previous generation audible.
    Index updated = index;
    replace(updated, { takeStart, takeStart + written, takeStart, nextGeneration }, mask);
    std::ofstream header(pending / "take.txt", std::ios::trunc);
    header << "TapeDAW-48k-f32-v1\n" << takeStart << ' ' << written << ' ' << mask << '\n';
    header.close();
    require(static_cast<bool>(header), "Unable to finalize the take header.");
    fs::rename(pending, generationPath(nextGeneration));
    index.swap(updated);
    ++nextGeneration;
}
}
