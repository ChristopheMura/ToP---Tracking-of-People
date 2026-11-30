#pragma once

#include <opencv2/opencv.hpp>
#include <vector>

#include "ByteTrack/BYTETracker.h"

// Une détection = une boîte (en pixels de l'image d'ORIGINE), un score, un identifiant de classe.
struct Detection
{
    cv::Rect box;
    float acc;
    int classId;
};

void drawTracks(
    cv::Mat& frame,
    const std::vector<byte_track::BYTETracker::STrackPtr>& tracks
);

void drawBox(cv::Mat& frame, const std::vector<Detection>& dets);