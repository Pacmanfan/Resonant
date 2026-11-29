// The video of a recorded demonstration (RES-DEMO-015, ADR-000246): from the frames the
// application captured and the narration clips, the frame list and the encoder's arguments.
// Frames are placed at the times they were captured and each clip at the time its step began,
// so picture and voice agree without assuming the capture kept its nominal rate. Planning only:
// the application runs the encoder (ffmpeg).
#pragma once

#include "foundation/Result.h"

#include <string>
#include <vector>

namespace resonant::demo {

struct FrameStamp {
    std::string file;      // relative to the frame list's folder
    double seconds = 0.0;  // when it was captured, from the start of the run
};

struct AudioClip {
    std::string step;
    std::string file;      // relative to the folder the encoder runs in
    double start = 0.0;    // when its step began
    double seconds = 0.0;  // its duration
};

struct VideoRequest {
    std::vector<FrameStamp> frames;
    std::vector<AudioClip> clips;
    double fps = 30.0;
    std::string frameList = "frames/video-frames.txt";  // written by the caller from VideoPlan::frameList
    std::string output = "video.mp4";
    bool silentTrack = false;  // an audio track of silence when there is no clip (so videos of a tour can be joined)
};

struct VideoPlan {
    std::string frameList;               // the content of the frame list (ffmpeg's concat format)
    std::vector<std::string> arguments;  // the encoder's arguments
    double seconds = 0.0;                // the video's duration
    int frames = 0;                      // its frame count at the fixed rate
    bool audio = false;
};
Result<VideoPlan> planVideo(const VideoRequest& request);

// The arguments that join videos of the same size and rate into one (a tour).
std::vector<std::string> joinArguments(const std::string& listFile, const std::string& output, bool audio);
std::string joinList(const std::vector<std::string>& files);

}  // namespace resonant::demo
