#ifndef OTIO_WRITER_H
#define OTIO_WRITER_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "common/ProjectInfo.h"
#include <opentimelineio/timeline.h>
#include <string>
#include <filesystem>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

namespace reaconv {

class OtioWriter {
public:
    OtioWriter();
    ~OtioWriter();

    bool Write(const ProjectInfo& projectInfo, const std::string& otioFilePath);

private:
    void ProcessProjectMarkers(const ProjectInfo& projectInfo, opentimelineio::OPENTIMELINEIO_VERSION_NS::Stack* stack, double rate);
    void ProcessTracks(const ProjectInfo& projectInfo, opentimelineio::OPENTIMELINEIO_VERSION_NS::Stack* stack, double rate, const std::filesystem::path& otioDir);
    void ProcessClipMarkers(const MediaClip& hubClip, opentimelineio::OPENTIMELINEIO_VERSION_NS::Clip* otioClip, double rate, int sampleRate);
    
    opentimelineio::OPENTIMELINEIO_VERSION_NS::RationalTime ToRationalTime(long long samples, int sampleRate, double rate);
};

} // namespace reaconv

#endif // OTIO_WRITER_H
