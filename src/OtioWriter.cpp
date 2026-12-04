#include "OtioWriter.h"
#include "TrackClassification.h"
#include "reaper_plugin_functions.h"
#include <opentimelineio/timeline.h>
#include <opentimelineio/track.h>
#include <opentimelineio/clip.h>
#include <opentimelineio/gap.h>
#include <opentimelineio/stack.h>
#include <opentimelineio/externalReference.h>
#include <opentimelineio/marker.h>
#include <opentimelineio/errorStatus.h>
#include <opentimelineio/anyDictionary.h>
#include <iostream>
#include <filesystem>
#include <map>

namespace fs = std::filesystem;
namespace otio = opentimelineio::OPENTIMELINEIO_VERSION_NS;

namespace reaconv {

OtioWriter::OtioWriter() {}
OtioWriter::~OtioWriter() {}

static std::string GetOtioColorFromColorRGB(const ColorRGB& rgb) {
    if (!rgb.hasColor) return "WHITE";

    static const std::map<std::string, ColorRGB> colorMap = {
        {"PINK",    {255, 192, 203}},
        {"RED",     {255, 0, 0}},
        {"ORANGE",  {255, 165, 0}},
        {"YELLOW",  {255, 255, 0}},
        {"GREEN",   {0, 255, 0}},
        {"CYAN",    {0, 255, 255}},
        {"BLUE",    {0, 0, 255}},
        {"PURPLE",  {128, 0, 128}},
        {"MAGENTA", {255, 0, 255}},
        {"WHITE",   {255, 255, 255}},
        {"BLACK",   {0, 0, 0}}
    };

    for (const auto& pair : colorMap) {
        if (pair.second.r == rgb.r && pair.second.g == rgb.g && pair.second.b == rgb.b) {
            return pair.first;
        }
    }

    return "WHITE"; // Default
}

otio::RationalTime OtioWriter::ToRationalTime(long long samples, int sampleRate, double rate) {
    return otio::RationalTime::from_seconds((double)samples / sampleRate).rescaled_to(rate);
}

void OtioWriter::ProcessProjectMarkers(const ProjectInfo& projectInfo, otio::Stack* stack, double rate) {
    for (const auto& hubMarker : projectInfo.markers) {
        auto startTime = ToRationalTime(hubMarker.positionSamples, projectInfo.sampleRate, rate);
        auto duration = ToRationalTime(hubMarker.durationSamples, projectInfo.sampleRate, rate);
        auto range = otio::TimeRange(startTime, duration);
        
        auto marker = new otio::Marker(hubMarker.name, range, GetOtioColorFromColorRGB(hubMarker.color));
        stack->markers().push_back(marker);
    }
}

void OtioWriter::ProcessClipMarkers(const MediaClip& hubClip, otio::Clip* otioClip, double rate, int sampleRate) {
    for (const auto& hubMarker : hubClip.markers) {
        // Hub position is relative to media start, which maps to source_range
        auto pos = ToRationalTime(hubMarker.positionSamples, sampleRate, rate);
        auto dur = ToRationalTime(hubMarker.durationSamples, sampleRate, rate);
        auto marker = new otio::Marker(hubMarker.name, otio::TimeRange(pos, dur), GetOtioColorFromColorRGB(hubMarker.color));
        otioClip->markers().push_back(marker);
    }
}

void OtioWriter::ProcessTracks(const ProjectInfo& projectInfo, otio::Stack* stack, double rate, const fs::path& otioDir) {
    for (const auto& hubTrack : projectInfo.tracks) {
        // Media classification is derived from the clip source facts
        std::string kind = (ClassifyTrackType(hubTrack) == 2) ? otio::Track::Kind::video : otio::Track::Kind::audio;
        auto track = new otio::Track(hubTrack.name, std::nullopt, kind);
        track->set_enabled(!hubTrack.mute);

        long long currentTimelinePos = 0;

        for (const auto& hubClip : hubTrack.clips) {
            // Check for gaps
            if (hubClip.startPositionSamples > currentTimelinePos) {
                auto gapDuration = ToRationalTime(hubClip.startPositionSamples - currentTimelinePos, projectInfo.sampleRate, rate);
                track->append_child(new otio::Gap(otio::TimeRange(otio::RationalTime(0, rate), gapDuration)));
            }

            auto clipDuration = ToRationalTime(hubClip.endPositionSamples - hubClip.startPositionSamples, projectInfo.sampleRate, rate);
            auto sourceStart = ToRationalTime(hubClip.sourceOffsetSamples, projectInfo.sampleRate, rate);
            
            auto clip = new otio::Clip(hubClip.name);
            clip->set_enabled(!hubClip.mute);
            clip->set_source_range(otio::TimeRange(sourceStart, clipDuration));

            // Media Reference
            if (!hubClip.filePath.empty()) {
                std::string finalPath = hubClip.filePath;
                try {
                    fs::path mediaPath(hubClip.filePath);
                    if (!otioDir.empty()) {
                        fs::path relPath = fs::relative(mediaPath, otioDir);
                        finalPath = relPath.string();
                    }
                } catch (...) {}
                clip->set_media_reference(new otio::ExternalReference(finalPath));
            }

            // Grouping Metadata
            if (hubClip.group > 0) {
                otio::AnyDictionary resolve_metadata;
                resolve_metadata["Link Group ID"] = (int64_t)hubClip.group;
                otio::AnyDictionary premiere_metadata;
                premiere_metadata["LinkID"] = std::to_string(hubClip.group);
                clip->metadata()["Resolve_OTIO"] = resolve_metadata;
                clip->metadata()["PremierePro_OTIO"] = premiere_metadata;
            }

            // Clip Markers
            ProcessClipMarkers(hubClip, clip, rate, projectInfo.sampleRate);

            track->append_child(clip);
            currentTimelinePos = hubClip.endPositionSamples;
        }
        stack->append_child(track);
    }
}

bool OtioWriter::Write(const ProjectInfo& projectInfo, const std::string& otioFilePath) {
    auto timeline = new otio::Timeline(projectInfo.projectName);
    auto stack = new otio::Stack();
    timeline->set_tracks(stack);

    double rate = projectInfo.frameRate;
    if (rate <= 0) rate = 24.0;

    timeline->set_global_start_time(otio::RationalTime(0, rate));

    fs::path otioPath(otioFilePath);
    fs::path otioDir = otioPath.parent_path();

    ProcessProjectMarkers(projectInfo, stack, rate);
    ProcessTracks(projectInfo, stack, rate, otioDir);

    otio::ErrorStatus error_status;
    bool success = timeline->to_json_file(otioFilePath, &error_status);

    if (!success) {
        std::cerr << "OtioWriter: Error saving " << otioFilePath << " : "
                  << otio::ErrorStatus::outcome_to_string(error_status.outcome)
                  << ": " << error_status.details << std::endl;
    }

    return success;
}

} // namespace reaconv
