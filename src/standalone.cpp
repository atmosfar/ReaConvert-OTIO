#include <iostream>
#include <iomanip>
#include <string>

// Include OTIO first to avoid macro conflicts with SWELL min/max
#include "OtioParser.h"

#include "RppWriter.h"
#include "ProjectInfo.h"
#include "TrackClassification.h"
#include "reaper_utils.h"
#include "reaper_plugin.h"

#include <opentimelineio/timeline.h>
#include <opentimelineio/clip.h>
#include <opentimelineio/item.h>
#include <opentimelineio/mediaReference.h>
#include <opentimelineio/marker.h>

void DiagnosticOTIO(const std::string& path) {
    otio::ErrorStatus error_status;
    auto timeline = dynamic_cast<otio::Timeline*>(
        otio::Timeline::from_json_file(path, &error_status));

    if (!timeline || otio::is_error(error_status)) {
        std::cerr << "Failed to load OTIO for diagnostic: " << path << std::endl;
        return;
    }

    std::cout << "--- OTIO Diagnostic ---" << std::endl;
    std::cout << "Timeline Name: " << timeline->name() << std::endl;
    
    auto processTrack = [](otio::Track* track, int index) {
        std::cout << "Track " << index << ": " << track->name() << " (" << track->kind() << ")" << std::endl;
        for (auto child : track->children()) {
            if (auto item = dynamic_cast<otio::Item*>(child.value)) {
                otio::ErrorStatus err;
                auto range = item->trimmed_range_in_parent(&err);
                std::cout << "  Item: " << item->name() << " [" << item->schema_name() << "]" << std::endl;
                if (range.has_value()) {
                    std::cout << "    Range in Parent: Start " << range->start_time().value() << "/" << range->start_time().rate() 
                              << " (" << range->start_time().to_seconds() << "s), Duration " 
                              << range->duration().value() << "/" << range->duration().rate() 
                              << " (" << range->duration().to_seconds() << "s)" << std::endl;
                }
                if (auto clip = dynamic_cast<otio::Clip*>(item)) {
                    // Show grouping metadata from source
                    auto const& metadata = clip->metadata();
                    if (metadata.count("Resolve_OTIO")) {
                        try {
                            auto const& resolve_metadata = std::any_cast<otio::AnyDictionary>(metadata.at("Resolve_OTIO"));
                            if (resolve_metadata.count("Link Group ID")) {
                                auto val = resolve_metadata.at("Link Group ID");
                                double groupVal = 0;
                                if (val.type() == typeid(double)) groupVal = std::any_cast<double>(val);
                                else if (val.type() == typeid(int)) groupVal = (double)std::any_cast<int>(val);
                                else if (val.type() == typeid(long)) groupVal = (double)std::any_cast<long>(val);
                                else if (val.type() == typeid(long long)) groupVal = (double)std::any_cast<long long>(val);
                                std::cout << "    Source Link Group ID: " << groupVal << std::endl;
                            }
                        } catch (...) {}
                    }

                    if (clip->source_range().has_value()) {
                        auto sr = clip->source_range().value();
                        std::cout << "    Source Range: Start " << sr.start_time().value() << "/" << sr.start_time().rate() 
                                  << " (" << sr.start_time().to_seconds() << "s), Duration " 
                                  << sr.duration().value() << "/" << sr.duration().rate() 
                                  << " (" << sr.duration().to_seconds() << "s)" << std::endl;
                    }
                    if (auto mr = clip->media_reference()) {
                        if (mr->available_range().has_value()) {
                            auto ar = mr->available_range().value();
                            std::cout << "    Media Available Range: Start " << ar.start_time().value() << "/" << ar.start_time().rate() 
                                      << " (" << ar.start_time().to_seconds() << "s), Duration " 
                                      << ar.duration().value() << "/" << ar.duration().rate() 
                                      << " (" << ar.duration().to_seconds() << "s)" << std::endl;
                        }
                    }
                    if (!clip->markers().empty()) {
                        std::cout << "    Markers: " << clip->markers().size() << std::endl;
                        for (auto const& m : clip->markers()) {
                            std::cout << "      - " << m->name() << " [" << m->color() << "]" << std::endl;
                        }
                    }
                }
            }
        }
    };

    int i = 0;
    for (auto track : timeline->video_tracks()) processTrack(track, i++);
    for (auto track : timeline->audio_tracks()) processTrack(track, i++);
    std::cout << "-----------------------" << std::endl;
}

void PrintHubState(const reaconv::ProjectInfo& project) {
    std::cout << "--- Hub ProjectInfo State ---" << std::endl;
    std::cout << "Project Markers: " << project.markers.size() << std::endl;
    for (const auto& m : project.markers) {
        std::cout << "  Marker: " << m.name << " [Pos: " << m.positionSamples << ", Dur: " << m.durationSamples 
                  << ", Color: " << (m.color.hasColor ? "" : "None ") << m.color.r << "," << m.color.g << "," << m.color.b << "]" << std::endl;
    }
    for (size_t i = 0; i < project.tracks.size(); ++i) {
        const auto& track = project.tracks[i];
        std::cout << "Track " << i << ": " << track.name << " [Type: " << reaconv::ClassifyTrackType(track) 
                  << ", Color: " << (track.color.hasColor ? "" : "None ") << track.color.r << "," << track.color.g << "," << track.color.b << "]" << std::endl;
        for (const auto& clip : track.clips) {
            std::cout << "  Clip: " << clip.name << " [Group: " << clip.group << ", Markers: " << clip.markers.size() 
                      << ", Color: " << (clip.color.hasColor ? "" : "None ") << clip.color.r << "," << clip.color.g << "," << clip.color.b << "]" << std::endl;
            for (const auto& m : clip.markers) {
                std::cout << "    Clip Marker: " << m.name << " [Pos: " << m.positionSamples 
                          << ", Color: " << (m.color.hasColor ? "" : "None ") << m.color.r << "," << m.color.g << "," << m.color.b << "]" << std::endl;
            }
        }
    }
    std::cout << "-----------------------------" << std::endl;
}

int main(int argc, char** argv) {
    // Initialize mocks
    ColorToNative = [](int r, int g, int b) {
        return (b << 16) | (g << 8) | r;
    };
    ColorFromNative = [](int col, int* rOut, int* gOut, int* bOut) {
        if (rOut) *rOut = col & 0xFF;
        if (gOut) *gOut = (col >> 8) & 0xFF;
        if (bOut) *bOut = (col >> 16) & 0xFF;
    };

    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <input_otio_file> [output_rpp_file]" << std::endl;
        return 1;
    }

    std::string inputPath(argv[1]);
    
    DiagnosticOTIO(inputPath);

    std::string outputPath;
    if (argc >= 3) {
        outputPath = argv[2];
    }

    reaconv::OtioParser parser;
    reaconv::ProjectInfo project;
    project.tempo = 120.0;
    project.timeSigNumerator = 4;
    project.timeSigDenominator = 4;

    if (!parser.Parse(inputPath, project)) {
        return 2;
    }

    PrintHubState(project);

    if (!outputPath.empty()) {
        FILE* fp = fopen(outputPath.c_str(), "w");
        if (!fp) return 3;
        FileProjectStateContext genstate(fp);
        reaconv::RppWriter writer;
        writer.Write(project, &genstate);
        fclose(fp);
        std::cout << "Converted to " << outputPath << std::endl;
    }

    return 0;
}
