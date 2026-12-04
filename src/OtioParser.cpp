#include "OtioParser.h"
#include "common/ReaConvUtils.h"
#include <opentimelineio/errorStatus.h>
#include <opentimelineio/clip.h>
#include <opentimelineio/externalReference.h>
#include <opentimelineio/anyDictionary.h>
#include <opentimelineio/marker.h>
#include <opentimelineio/stack.h>
#include <iostream>
#include <cmath>
#include <map>
#include <algorithm>

namespace reaconv {

OtioParser::OtioParser() {}
OtioParser::~OtioParser() {}

static long long ToSamples(otio::RationalTime time, int sampleRate) {
    return (long long)std::round(time.to_seconds() * sampleRate);
}

static ColorRGB GetRGBFromOtioColor(const std::string& otioColor) {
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

    auto it = colorMap.find(otioColor);
    if (it != colorMap.end()) {
        return it->second;
    }
    return ColorRGB(); // Default (no color)
}

bool OtioParser::Parse(const std::string& otioFilePath, ProjectInfo& projectInfo) {
    otio::ErrorStatus error_status;
    auto timeline = dynamic_cast<otio::Timeline*>(
        otio::Timeline::from_json_file(otioFilePath, &error_status));

    if (!timeline || otio::is_error(error_status)) {
        std::cerr << "OtioParser: Error loading " << otioFilePath << " : "
                  << otio::ErrorStatus::outcome_to_string(error_status.outcome)
                  << ": " << error_status.details << std::endl;
        return false;
    }

    projectInfo.sampleRate = 44100; // Default sample rate
    projectInfo.tempo = 120.0;
    projectInfo.timeSigNumerator = 4;
    projectInfo.timeSigDenominator = 4;
    
    // Extract frame rate
    projectInfo.frameRate = 24.0; // Default
    projectInfo.dropFrame = false;

    if (timeline->global_start_time().has_value()) {
        projectInfo.frameRate = timeline->global_start_time()->rate();
    } else if (timeline->tracks() && !timeline->tracks()->children().empty()) {
        for (auto const& track_child : timeline->tracks()->children()) {
            if (auto track = dynamic_cast<otio::Track*>(track_child.value)) {
                if (track->source_range().has_value()) {
                    projectInfo.frameRate = track->source_range()->duration().rate();
                    break;
                }
                // Try clips
                for (auto const& clip_child : track->children()) {
                    if (auto clip = dynamic_cast<otio::Item*>(clip_child.value)) {
                        if (clip->source_range().has_value()) {
                            projectInfo.frameRate = clip->source_range()->duration().rate();
                            break;
                        }
                    }
                }
                if (projectInfo.frameRate != 24.0) break;
            }
        }
    }
    
    // Drop frame detection
    // Strictly speaking, drop-frame is only for 29.97 and 59.94.
    if (std::abs(projectInfo.frameRate - 29.97) < 0.01 || std::abs(projectInfo.frameRate - 59.94) < 0.01) {
        // We'll default to drop-frame for these rates if they are precisely these non-integers,
        // although OTIO can have non-drop NTSC.
        // For now, we'll assume drop frame for 29.97 as requested in the examples (29.97DF).
        projectInfo.dropFrame = true; 
    }

    // Initialize Master Track defaults
    projectInfo.masterTrack.name = "Master";
    projectInfo.masterTrack.volume = 1.0f;
    projectInfo.masterTrack.pan = 0.0f;
    projectInfo.masterTrack.mute = false;
    projectInfo.masterTrack.solo = false;
    projectInfo.masterTrack.visible = false;
    projectInfo.masterTrack.armed = false;
    projectInfo.masterTrack.monitoring = false;
    projectInfo.masterTrack.automationMode = 0;
    projectInfo.masterTrack.sumToMono = false;

    ProcessTimeline(timeline, projectInfo);
    return true;
}

void OtioParser::ProcessTimeline(otio::Timeline* timeline, ProjectInfo& projectInfo) {
    projectInfo.projectName = timeline->name();

    // Process Timeline Markers (from the top-level Stack)
    if (timeline->tracks()) {
        for (const auto& otioMarker : timeline->tracks()->markers()) {
            Marker marker;
            marker.name = otioMarker->name();
            marker.color = GetRGBFromOtioColor(otioMarker->color());
            marker.positionSamples = ToSamples(otioMarker->marked_range().start_time(), projectInfo.sampleRate);
            
            auto otioDuration = otioMarker->marked_range().duration();
            if (otioDuration.value() <= 1.0) {
                marker.durationSamples = 0;
            } else {
                marker.durationSamples = ToSamples(otioDuration, projectInfo.sampleRate);
            }
            
            marker.index = (int)projectInfo.markers.size() + 1;
            projectInfo.markers.push_back(marker);
        }
    }

    std::vector<otio::Track*> videoTracks;
    std::vector<otio::Track*> audioTracks;
    // OTIO doesn't have other kinds in the standard video_tracks()/audio_tracks() helpers,
    // but a generic stack can contain any track.
    
    for (auto track : timeline->video_tracks()) {
        videoTracks.push_back(track);
    }
    for (auto track : timeline->audio_tracks()) {
        audioTracks.push_back(track);
    }

    // Requirement: Video tracks in reverse order (top-down)
    std::reverse(videoTracks.begin(), videoTracks.end());

    auto processOtioTrack = [&](otio::Track* otioTrack) {
        Track track;
        track.name = otioTrack->name();
        track.mute = (otioTrack->enabled() == false);
        
        // Video tracks are pinned and hidden from the mixer; audio tracks
        // keep the Track defaults. Media classification lives on the clip
        // source facts, not on the track.
        if (otioTrack->kind() == otio::Track::Kind::video) {
            track.pinned = true;
            track.showInMixer = false;
        }
        
        // Initialize Track defaults
        track.volume = 1.0f;
        track.pan = 0.0f;
        track.solo = false;
        track.armed = false;
        track.monitoring = false;
        track.isBus = false;
        track.automationMode = 0;
        track.color = ColorRGB(); // Default color (no color)

        for (auto& child : otioTrack->children()) {
            if (auto clip = dynamic_cast<otio::Clip*>(child.value)) {
                MediaClip mediaClip;
                mediaClip.name = clip->name();
                
                // Initialize Clip defaults
                mediaClip.volume = 1.0f;
                mediaClip.fadeInDuration = 0.0;
                mediaClip.fadeOutDuration = 0.0;
                mediaClip.fadeInShape = 0;
                mediaClip.fadeOutShape = 0;
                mediaClip.group = 0;
                mediaClip.mute = !clip->enabled();
                mediaClip.startPositionSamples = 0;
                mediaClip.endPositionSamples = 0;
                mediaClip.sourceOffsetSamples = 0;
                mediaClip.color = ColorRGB(); // Default item color

                // Media-disable flags for the item's <SOURCE> chunk: video
                // items are written video-only (AUDIO 0); audio sources
                // carry neither flag.
                if (otioTrack->kind() == otio::Track::Kind::video) {
                    mediaClip.audioDisabled = true;
                }

                otio::RationalTime mediaStart(0, 1);
                if (auto mediaRef = dynamic_cast<otio::ExternalReference*>(clip->media_reference())) {
                    mediaClip.filePath = mediaRef->target_url();
                    if (mediaRef->available_range().has_value()) {
                        mediaStart = mediaRef->available_range()->start_time();
                    }
                }

                // Record the source media type (same family as the REAPER
                // source types the parser extracts) so track media
                // classification works in both directions.
                if (!mediaClip.filePath.empty()) {
                    std::string ext =
                        mediaClip.filePath.substr(mediaClip.filePath.find_last_of('.') + 1);
                    mediaClip.sourceType = GetSourceFormat(ext);
                }

                // Extract Link Group ID from metadata
                auto const& metadata = clip->metadata();
                bool groupFound = false;
                if (metadata.count("Resolve_OTIO")) {
                    try {
                        auto const& resolve_metadata = std::any_cast<otio::AnyDictionary>(metadata.at("Resolve_OTIO"));
                        if (resolve_metadata.count("Link Group ID")) {
                            auto const& val = resolve_metadata.at("Link Group ID");
                            if (val.type() == typeid(int)) mediaClip.group = std::any_cast<int>(val);
                            else if (val.type() == typeid(long)) mediaClip.group = (int)std::any_cast<long>(val);
                            else if (val.type() == typeid(double)) mediaClip.group = (int)std::any_cast<double>(val);
                            else if (val.type() == typeid(long long)) mediaClip.group = (int)std::any_cast<long long>(val);
                            groupFound = true;
                        }
                    } catch (...) {
                        // Ignore metadata errors
                    }
                }

                if (!groupFound && metadata.count("PremierePro_OTIO")) {
                    try {
                        auto const& premiere_metadata = std::any_cast<otio::AnyDictionary>(metadata.at("PremierePro_OTIO"));
                        if (premiere_metadata.count("LinkID")) {
                            auto const& val = premiere_metadata.at("LinkID");
                            if (val.type() == typeid(std::string)) {
                                mediaClip.group = std::stoi(std::any_cast<std::string>(val));
                            } else if (val.type() == typeid(int)) {
                                mediaClip.group = std::any_cast<int>(val);
                            } else if (val.type() == typeid(long)) {
                                mediaClip.group = (int)std::any_cast<long>(val);
                            } else if (val.type() == typeid(double)) {
                                mediaClip.group = (int)std::any_cast<double>(val);
                            } else if (val.type() == typeid(long long)) {
                                mediaClip.group = (int)std::any_cast<long long>(val);
                            }
                        }
                    } catch (...) {
                        // Ignore metadata errors
                    }
                }

                // Process Clip Markers
                for (const auto& otioMarker : clip->markers()) {
                    Marker marker;
                    marker.name = otioMarker->name();
                    marker.color = GetRGBFromOtioColor(otioMarker->color());
                    
                    // Clip markers should be relative to the media start (as seen by Reaper)
                    otio::RationalTime relPos = otioMarker->marked_range().start_time() - mediaStart;
                    marker.positionSamples = ToSamples(relPos, projectInfo.sampleRate);
                    
                    auto otioDuration = otioMarker->marked_range().duration();
                    if (otioDuration.value() <= 1.0) {
                        marker.durationSamples = 0;
                    } else {
                        marker.durationSamples = ToSamples(otioDuration, projectInfo.sampleRate);
                    }
                    
                    marker.index = (int)mediaClip.markers.size() + 1;
                    mediaClip.markers.push_back(marker);
                }

                // Calculate positions in samples
                otio::ErrorStatus error_status;
                auto rangeInParent = clip->trimmed_range_in_parent(&error_status);
                if (!otio::is_error(error_status) && rangeInParent.has_value()) {
                    mediaClip.startPositionSamples = ToSamples(rangeInParent->start_time(), projectInfo.sampleRate);
                    mediaClip.endPositionSamples = mediaClip.startPositionSamples + ToSamples(rangeInParent->duration(), projectInfo.sampleRate);
                }

                if (clip->source_range().has_value()) {
                    // Subtract media start from source start to get the actual offset into the file
                    otio::RationalTime sourceStart = clip->source_range()->start_time();
                    otio::RationalTime actualOffset = sourceStart - mediaStart;
                    mediaClip.sourceOffsetSamples = ToSamples(actualOffset, projectInfo.sampleRate);
                }

                track.clips.push_back(mediaClip);
            }
        }
        projectInfo.tracks.push_back(track);
    };

    for (auto track : videoTracks) {
        processOtioTrack(track);
    }
    for (auto track : audioTracks) {
        processOtioTrack(track);
    }
}

} // namespace reaconv
