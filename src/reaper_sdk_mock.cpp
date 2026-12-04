// Mock REAPER API for running tests and the standalone tool outside REAPER.
//
// Uses the SDK's REAPERAPI_IMPLEMENT to define the API function-pointer
// globals (all initialized to nullptr). Only the functions that ReaConvert's
// RppWriter / RppParser actually dereference at runtime get dummy behavior.
//
// NOTE: do not link this translation unit into a target that also references
// ReaConvert_LoadAPI (e.g. the plugin entry point in src/main.cpp) -- both
// would define the same globals. test_registration compiles main.cpp without
// this file for exactly that reason.

#include "reaper_plugin.h"

// Keep in sync with the REAPERAPI_WANT_* list in extern/ReaConvert/CMakeLists.txt.
#define REAPERAPI_MINIMAL
#define REAPERAPI_WANT_GetAppVersion
#define REAPERAPI_WANT_ShowConsoleMsg
#define REAPERAPI_WANT_ShowMessageBox
#define REAPERAPI_WANT_CountTracks
#define REAPERAPI_WANT_GetTrack
#define REAPERAPI_WANT_GetSetMediaTrackInfo_String
#define REAPERAPI_WANT_GetMediaTrackInfo_Value
#define REAPERAPI_WANT_GetTrackColor
#define REAPERAPI_WANT_GetMasterTrack
#define REAPERAPI_WANT_GetSetProjectInfo_String
#define REAPERAPI_WANT_GetSetProjectInfo
#define REAPERAPI_WANT_GetProjectName
#define REAPERAPI_WANT_GetProjectPath
#define REAPERAPI_WANT_EnumProjects
#define REAPERAPI_WANT_GetProjectLength
#define REAPERAPI_WANT_GetTrackNumMediaItems
#define REAPERAPI_WANT_GetTrackMediaItem
#define REAPERAPI_WANT_GetActiveTake
#define REAPERAPI_WANT_GetSetMediaItemTakeInfo_String
#define REAPERAPI_WANT_GetMediaItemTakeInfo_Value
#define REAPERAPI_WANT_GetMediaItemTake_Item
#define REAPERAPI_WANT_GetMediaItemInfo_Value
#define REAPERAPI_WANT_GetMediaItemTake_Source
#define REAPERAPI_WANT_GetMediaSourceFileName
#define REAPERAPI_WANT_EnumProjectMarkers3
#define REAPERAPI_WANT_GetTrackNumSends
#define REAPERAPI_WANT_GetTrackSendInfo_Value
#define REAPERAPI_WANT_GetTrackEnvelopeByName
#define REAPERAPI_WANT_CountTrackEnvelopes
#define REAPERAPI_WANT_GetTrackEnvelope
#define REAPERAPI_WANT_GetTakeEnvelopeByName
#define REAPERAPI_WANT_CountTakeEnvelopes
#define REAPERAPI_WANT_GetTakeEnvelope
#define REAPERAPI_WANT_GetEnvelopeName
#define REAPERAPI_WANT_GetEnvelopeStateChunk
#define REAPERAPI_WANT_CountEnvelopePoints
#define REAPERAPI_WANT_GetEnvelopePoint
#define REAPERAPI_WANT_GetSetEnvelopeInfo_String
#define REAPERAPI_WANT_CountAutomationItems
#define REAPERAPI_WANT_CountEnvelopePointsEx
#define REAPERAPI_WANT_GetEnvelopePointEx
#define REAPERAPI_WANT_ScaleFromEnvelopeMode
#define REAPERAPI_WANT_plugin_register
#define REAPERAPI_WANT_GetMasterMuteSoloFlags
#define REAPERAPI_WANT_TrackFX_GetCount
#define REAPERAPI_WANT_TrackFX_GetFXName
#define REAPERAPI_WANT_TrackFX_GetParamName
#define REAPERAPI_WANT_TrackFX_GetParam
#define REAPERAPI_WANT_TrackFX_GetEnabled
#define REAPERAPI_WANT_TrackFX_GetNamedConfigParm
#define REAPERAPI_WANT_TrackFX_GetNumParams
#define REAPERAPI_WANT_GetFXEnvelope
#define REAPERAPI_WANT_TakeFX_GetCount
#define REAPERAPI_WANT_TakeFX_GetFXName
#define REAPERAPI_WANT_TakeFX_GetParamName
#define REAPERAPI_WANT_TakeFX_GetParam
#define REAPERAPI_WANT_TakeFX_GetEnabled
#define REAPERAPI_WANT_TakeFX_GetNamedConfigParm
#define REAPERAPI_WANT_TakeFX_GetNumParams
#define REAPERAPI_WANT_TakeFX_GetEnvelope
#define REAPERAPI_WANT_TrackFX_GetPreset
#define REAPERAPI_WANT_TrackFX_GetParamEx
#define REAPERAPI_WANT_TakeFX_GetPreset
#define REAPERAPI_WANT_TakeFX_GetParamEx
#define REAPERAPI_WANT_GetMediaSourceType
#define REAPERAPI_WANT_GetItemStateChunk
#define REAPERAPI_WANT_GetTrackStateChunk
#define REAPERAPI_WANT_ColorFromNative
#define REAPERAPI_WANT_ColorToNative
#define REAPERAPI_WANT_TimeMap_curFrameRate
#define REAPERAPI_WANT_GetNumTakeMarkers
#define REAPERAPI_WANT_GetTakeMarker

#define REAPERAPI_IMPLEMENT
#include "reaper_plugin_functions.h"

// Plugin glue global (declared in reaper_utils.h, defined in the plugin).
HWND g_hwnd = nullptr;

// --- Dummy behavior for functions exercised by RppWriter / RppParser ---
// (Assigned from a static initializer: namespace-scope assignment is not
// legal C++, and this runs before main() in every test/standalone binary.)

namespace {
struct ReaConvertMockInit {
    ReaConvertMockInit() {
        // Project-level info queries return neutral values.
        GetSetProjectInfo = [](ReaProject* p, const char* d, double v, bool s) { return 0.0; };

        // Project timeline runs at 24 fps, non-drop.
        TimeMap_curFrameRate = [](ReaProject* proj, bool* dropFrameOut) {
            if (dropFrameOut) *dropFrameOut = false;
            return 24.0;
        };

        // No item state chunks available outside REAPER.
        GetItemStateChunk = [](MediaItem* i, char* s, int sz, bool u) { return false; };

        // Unknown media sources report an empty type.
        GetMediaSourceType = [](PCM_source* s, char* b, int sz) {
            if (b && sz > 0) b[0] = 0;
        };

        // Colors use REAPER's native BGR order.
        ColorToNative = [](int r, int g, int b) {
            return (b << 16) | (g << 8) | r;
        };

        ColorFromNative = [](int col, int* rOut, int* gOut, int* bOut) {
            if (rOut) *rOut = col & 0xFF;
            if (gOut) *gOut = (col >> 8) & 0xFF;
            if (bOut) *bOut = (col >> 16) & 0xFF;
        };
    }
};
static ReaConvertMockInit g_reaconvertMockInit;
} // namespace
