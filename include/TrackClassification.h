#pragma once

#include "common/ProjectInfo.h"

#include <cctype>
#include <string>

namespace reaconv {

// Filetypes that GetSourceFormat() returns as "VIDEO" which are audio-only
inline bool IsAudioOnlyVideoSource(const std::string& filePath) {
    const auto dot = filePath.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = filePath.substr(dot + 1);
    for (auto& c : ext) c = (char)tolower((unsigned char)c);
    return ext == "m4a" || ext == "aac" || ext == "wma" ||
           ext == "ape" || ext == "ac3" || ext == "ec3";
}

// Derive a track's media class from its clips' source facts:
//   1 = all audio-only, 2 = all video-only, 0 = mixed/unknown.
// A VIDEO clip is audio-only if videoDisabled or its extension is
// audio-only (IsAudioOnlyVideoSource); video-only if audioDisabled.
inline int ClassifyTrackType(const Track& track) {
    if (track.clips.empty()) return 0;
    bool allAudioOnly = true;
    bool allVideoOnly = true;
    for (const auto& clip : track.clips) {
        const bool isVideoSource = clip.sourceType == "VIDEO";
        const bool audioOnlyExtension =
            isVideoSource && IsAudioOnlyVideoSource(clip.filePath);
        const bool clipAudioOnly =
            !isVideoSource || clip.videoDisabled || audioOnlyExtension;
        const bool clipVideoOnly =
            isVideoSource && !audioOnlyExtension && clip.audioDisabled &&
            !clip.videoDisabled;
        if (!clipAudioOnly) allAudioOnly = false;
        if (!clipVideoOnly) allVideoOnly = false;
    }
    return allAudioOnly ? 1 : (allVideoOnly ? 2 : 0);
}

} // namespace reaconv
