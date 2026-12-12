#pragma once

#include "TapeStream.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <functional>

namespace tape
{
juce::XmlElement projectState(const Session&);
Session readProjectState(const juce::XmlElement&);
void saveCassetteProject(const juce::File& folder, const TrackStorage&, const juce::XmlElement&);
void exportCassette(const juce::File& destination, const std::filesystem::path& cassette,
                    const Session&, bool stems, const std::function<bool(double)>& progress);
}
