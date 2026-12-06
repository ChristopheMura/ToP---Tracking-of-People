#include "../include/display.h"

#include <algorithm>
#include <string>

// Retourne une couleur en fonction de l'identifiant
static cv::Scalar getColor(size_t id)
{
    return cv::Scalar(
        50 + (id * 73) % 206,
        50 + (id * 151) % 206,
        50 + (id * 97) % 206
    );
}

// Affichage des personnes suivies
void drawTracks(
    cv::Mat& frame,
    const std::vector<byte_track::BYTETracker::STrackPtr>& tracks)
{
    for (const auto& track : tracks)
    {
        // Recuperation des informations ByteTrack
        const auto& rect = track->getRect();

        size_t id = track->getTrackId();
        float score = track->getScore();

        // Conversion du rectangle ByteTrack en rectangle OpenCV
        cv::Rect box(
            static_cast<int>(rect.x()),
            static_cast<int>(rect.y()),
            static_cast<int>(rect.width()),
            static_cast<int>(rect.height())
        );

        // Limitation de la boite aux dimensions de l'image
        box &= cv::Rect(0, 0, frame.cols, frame.rows);

        if (box.area() <= 0)
            continue;

        // Couleur associee a l'ID
        cv::Scalar color = getColor(id);

        // Dessin de la bounding box
        cv::rectangle(frame, box, color, 2);

        // Creation du texte
        std::string label =
            "ID " + std::to_string(id)
            + cv::format(" | %.0f%%", score * 100.0f);

        // Calcul des dimensions du texte
        int baseline = 0;

        cv::Size textSize = cv::getTextSize(
            label,
            cv::FONT_HERSHEY_SIMPLEX,
            0.6,
            2,
            &baseline
        );

        // Position verticale du label
        int labelY = std::max(
            box.y,
            textSize.height + baseline + 4
        );

        // Fond colore du label
        cv::rectangle(
            frame,
            cv::Point(box.x, labelY - textSize.height - baseline - 4),
            cv::Point(box.x + textSize.width + 8, labelY),
            color,
            cv::FILLED
        );

        // Affichage du texte
        cv::putText(
            frame,
            label,
            cv::Point(box.x + 4, labelY - baseline - 2),
            cv::FONT_HERSHEY_SIMPLEX,
            0.6,
            cv::Scalar(0, 0, 0),
            2
        );
    }

    // Affichage du nombre de personnes suivies
    std::string count =
        "Personnes suivies : " + std::to_string(tracks.size());

    cv::putText(
        frame,
        count,
        cv::Point(20, 35),
        cv::FONT_HERSHEY_SIMPLEX,
        0.8,
        cv::Scalar(0, 0, 0),
        4
    );

    cv::putText(
        frame,
        count,
        cv::Point(20, 35),
        cv::FONT_HERSHEY_SIMPLEX,
        0.8,
        cv::Scalar(255, 255, 255),
        2
    );
}

// *************************************************************************************
// draw : dessine les boîtes et leurs étiquettes.
// *************************************************************************************
void drawBox(cv::Mat& frame, const std::vector<Detection>& dets)
{
    std::map<int, char*> my_map = {
        {0, "person"},
        {1, "bicycle"},
        {2, "car"},
        {3, "motorcycle"},
        {4, "airplane"},
        {5, "bus"},
        {6, "train"},
        {7, "truck"},
        {8, "boat"},
        {9, "traffic light"},
        {10, "fire hydrant"},
        {11, "stop sign"},
        {12, "parking meter"},
        {13, "bench"},
        {14, "bird"},
        {15, "cat"},
        {16, "dog"},
        {17, "horse"},
        {18, "sheep"},
        {19, "cow"},
        {20, "elephant"},
        {21, "bear"},
        {22, "zebra"},
        {23, "giraffe"},
        {24, "backpack"},
        {25, "umbrella"},
        {26, "handbag"},
        {27, "tie"},
        {28, "suitcase"},
        {29, "frisbee"},
        {30, "skis"},
        {31, "snowboard"},
        {32, "sports ball"},
        {33, "kite"},
        {34, "baseball bat"},
        {35, "baseball glove"},
        {36, "skateboard"},
        {37, "surfboard"},
        {38, "tennis racket"},
        {39, "bottle"},
        {40, "wine glass"},
        {41, "cup"},
        {42, "fork"},
        {43, "knife"},
        {44, "spoon"},
        {45, "bowl"},
        {46, "banana"},
        {47, "apple"},
        {48, "sandwich"},
        {49, "orange"},
        {50, "broccoli"},
        {51, "carrot"},
        {52, "hot dog"},
        {53, "pizza"},
        {54, "donut"},
        {55, "cake"},
        {56, "chair"},
        {57, "couch"},
        {58, "potted plant"},
        {59, "bed"},
        {60, "dining table"},
        {61, "toilet"},
        {62, "tv"},
        {63, "laptop"},
        {64, "mouse"},
        {65, "remote"},
        {66, "keyboard"},
        {67, "cell phone"},
        {68, "microwave"},
        {69, "oven"},
        {70, "toaster"},
        {71, "sink"},
        {72, "refrigerator"},
        {73, "book"},
        {74, "clock"},
        {75, "vase"},
        {76, "scissors"},
        {77, "teddy bear"},
        {78, "hair drier"},
        {79, "toothbrush"}
    };

    for (const auto& detection : dets)
    {
        cv::rectangle(frame, detection.box, cv::Scalar(0, 255, 0), 3);
        // Libellé "personne" codé en dur
        const std::string label = cv::format("%s %.0f%%", my_map[detection.classId], detection.acc * 100.0f);
        int baseline = 0;
        const cv::Size ts = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.8, 2, &baseline);

        // Fond plein derrière le texte pour la lisibilité, puis le texte en noir
        cv::rectangle(frame,
					cv::Point(detection.box.x, detection.box.y - ts.height),
					cv::Point(detection.box.x + ts.width, detection.box.y),
					cv::Scalar(0, 255, 0), cv::FILLED);
        
        cv::putText(frame, label, cv::Point(detection.box.x, detection.box.y),
					cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 0, 0), 2);
    }
}