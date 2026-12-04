#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "common/ProjectInfo.h"
#include <opentimelineio/timeline.h>
#include <string>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

namespace otio = opentimelineio::OPENTIMELINEIO_VERSION_NS;

namespace reaconv {

class OtioParser {
public:
    OtioParser();
    ~OtioParser();

    bool Parse(const std::string& otioFilePath, ProjectInfo& projectInfo);

private:
    void ProcessTimeline(otio::Timeline* timeline, ProjectInfo& projectInfo);
};

} // namespace reaconv
