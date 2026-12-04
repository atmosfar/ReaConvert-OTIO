#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <filesystem>
#include <algorithm>
#include <cmath>
#ifndef _MSC_VER
#include <strings.h> // strcasecmp (not in <cstring> on Linux)
#endif

// Include OTIO first to avoid macro collisions with SWELL min/max
#include "OtioParser.h"
#include "OtioWriter.h"

// REAPER/SWELL includes
#include "reaper_plugin.h"
#include "reaper_plugin_functions.h"

#include "RppWriter.h"
#include "RppParser.h"
#include "common/ProjectInfo.h"
#include "ReaConvert_LoadAPI.h"
#include "reaper_utils.h"

#if defined(__APPLE__) || defined(__linux__)
#include "filebrowse.h"
#endif

#ifdef _MSC_VER
//not #if defined(_WIN32) || defined(_WIN64) because we have strncasecmp in mingw
#define strncasecmp _strnicmp
#define strcasecmp _stricmp
#endif

namespace fs = std::filesystem;

// --- Plugin globals ---

HWND g_hwnd = nullptr;
int g_export_cmd_id = 0;

// --- Export Action ---

void DoExport() {
    ReaProject* proj = (ReaProject*)EnumProjects(-1, nullptr, 0);
    if (!proj) return;

    char proj_dir_buf[1024] = "", proj_name_buf[1024] = "";
    std::string initial_file_str = "";
    if (GetProjectPath) GetProjectPath(proj_dir_buf, sizeof(proj_dir_buf));
    if (GetProjectName) {
        GetProjectName(proj, proj_name_buf, sizeof(proj_name_buf));
        if (proj_name_buf[0]) initial_file_str = fs::path(proj_name_buf).stem().string() + ".otio";
    }

    char save_path[4096] = "";
#if defined(__APPLE__) || defined(__linux__)
    if (!WDL_ChooseFileForSave(g_hwnd, "Export Project to OTIO",
                               proj_dir_buf[0] ? proj_dir_buf : nullptr,
                               initial_file_str.c_str(),
                               "OpenTimelineIO files (*.otio)\0*.otio\0All files (*.*)\0*.*\0",
                               "otio", false, save_path, sizeof(save_path))) {
        return;
    }
#else
    // Windows implementation or fallback (using hardcoded path for now if not on macOS)
    if (proj_dir_buf[0]) {
        fs::path p = fs::path(proj_dir_buf) / initial_file_str;
        strncpy(save_path, p.string().c_str(), sizeof(save_path)-1);
    } else {
        strncpy(save_path, initial_file_str.c_str(), sizeof(save_path)-1);
    }

    if (ShowMessageBox) {
        std::string msg = "Export project to " + std::string(save_path) + "?";
        if (ShowMessageBox(msg.c_str(), "OTIO Export", 1) != 1) return;
    }
#endif

    reaconv::ProjectInfo project;
    reaconv::RppParser parser;
    if (parser.Extract(proj, project)) {
        reaconv::OtioWriter writer;
        if (!writer.Write(project, save_path)) {
            if (ShowMessageBox) ShowMessageBox("Failed to write OTIO file.", "OTIO Export Error", 0);
        }
    } else {
        if (ShowMessageBox) ShowMessageBox("Failed to extract project data.", "OTIO Export Error", 0);
    }
}

bool OnAction(int commandIndex, int flag) {
    if (g_export_cmd_id != 0 && commandIndex == g_export_cmd_id) {
        DoExport();
        return true;
    }
    return false;
}

// --- Registration ---

static project_import_register_t g_import_reg = {
    [](const char* fn) {
        const char *ext = strrchr(fn, '.');
        return (ext && strcasecmp(ext, ".otio") == 0);
    },
    [](int i, char **descptr) {
        if (i == 0) {
            if (descptr) *descptr = (char*)"OpenTimelineIO files (*.otio)";
            return "OTIO";
        }
        return (const char*)nullptr;
    },
    [](const char* fn, ProjectStateContext* genstate) {
        reaconv::OtioParser parser;
        reaconv::RppWriter writer;
        reaconv::ProjectInfo project;
        if (parser.Parse(fn, project)) {
            writer.Write(project, genstate);
            return 0; // Success
        }
        return -1;
    }
};

extern "C" REAPER_PLUGIN_DLL_EXPORT int REAPER_PLUGIN_ENTRYPOINT(REAPER_PLUGIN_HINSTANCE hInstance, reaper_plugin_info_t *rec)
{
    if (!rec || rec->caller_version != REAPER_PLUGIN_VERSION) return 0;
    if (!rec->GetFunc || !rec->Register) return 0;

    g_hwnd = rec->hwnd_main;

    // Hand REAPER's API function table to ReaConvert -- this loads all the
    // REAPER API function pointers the plugin (and ReaConvert) use.
    int errcnt = ReaConvert_LoadAPI(rec->GetFunc);
    if (errcnt > 0) {
        char buf[256]; snprintf(buf, sizeof(buf), "OTIO Converter loaded with %d missing REAPER API functions.\n", errcnt);
        if (ShowConsoleMsg) ShowConsoleMsg(buf);
    }

    rec->Register("projectimport", &g_import_reg);

    g_export_cmd_id = rec->Register("command_id", (void*)"OTIO_EXPORT_ACTION");

    gaccel_register_t* ac_reg = new gaccel_register_t();
    ac_reg->accel.cmd = g_export_cmd_id;
    ac_reg->desc = "OTIO Export: Export current project";
    rec->Register("gaccel", ac_reg);

    plugin_register("hookcommand", (void*)OnAction);

    return 1;
}
