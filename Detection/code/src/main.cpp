#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>
#include <opencv2/opencv.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>

#include <iostream>
#include <vector>
#include <cmath>

#include "ByteTrack/BYTETracker.h"
#include "../include/display.h"

#include "../include/mylib.h"

// Seuil de confiance minimal pour garder une détection.
#define ACC_THRESHOLD 0.05f     // seuil de 60%
// Si true, on ne garde que la classe 0 ("person" dans COCO).
#define PERSON_ONLY true

#define CHOIX 0


static cv::Mat letterbox(const cv::Mat& img, int size, float& scale);

static std::vector<Detection> detect(cv::dnn::Net& net, const cv::Mat& frame, int inputSize);

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "Usage : %s <modele.onnx> <image | video | index_camera> [taille_entree=640]\n", argv[0]);
        exit(0);
    }

    // Recupération du chemin du model ONNX
	const std::string modelPath = *++argv;
	// Recuperation de la source 0 pour la webcam ou bien entrer le chemin d'une image ou d'une video
	const std::string source = *++argv;

    // Taille d'entrée du RÉSEAU
    int inputSize;
    if (argc > 3)
        inputSize = std::stoi(*++argv);
    else
        inputSize = 640;
    
    cv::dnn::Net network;
    try
    {
        // Lecture du modele ONNX
        network = cv::dnn::readNetFromONNX(modelPath);
    }
    catch(const std::exception& e)
    {
        std::cerr << "Chargement du modele impossible" << e.what() << '\n';
        exit(0);
    }
    
    // Utilisation de l'implémentation interne d'OpenCV dnn plutot qu'une implémentation externe tel que CUDA
	network.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);

    // Préchauffage / validation
	try
	{
		// On test le modèle avec une image en niveau de gris
		const cv::Mat dummy(inputSize, inputSize, CV_8UC3, cv::Scalar(114, 114, 114));
		//detect(net, dummy, inputSize);
	}
	catch (const std::exception& e)
	{
		std::cerr << "Le modèle n'accepte pas une entrée de " << inputSize << "x" << inputSize
				<< ".\nUtilise la taille utilisée à l'export (voir l'entrée 'images' sur netron.app).\n"
				<< "Détail : " << e.what() << "\n";
		exit(0);
	}

    /* ------------- Cas 1 : image fixe ------------ */
    cv::Mat img = cv::imread(source);
    if (!img.empty())
    {
        auto dets = detect(network, img, inputSize);
        drawBox(img, dets);

        cv::imshow("YOLO", img);
        cv::waitKey(0);

        return 0;
    }
    /* ---------- Cas 2 : vidéo ou caméra ---------- */
    cv::VideoCapture cap;

    const bool isIndex = !source.empty() && std::all_of(source.begin(), source.end(), ::isdigit);
    if (isIndex)
        cap.open(std::stoi(source));
    else
        cap.open(source);
    if (!cap.isOpened())
	{
        std::cerr << "Impossible d'ouvrir la source : " << source << "\n";
        exit(0);
    }

    cv::Mat frame;

    /*--------------------
    Instanciation de ByteTrack 
    -----------------------*/
    byte_track::BYTETracker tracker(
        30,     // FPS
        120,     // track buffer
        0.5f,   // track threshold
        0.6f,   // high threshold
        0.8f    // match threshold
    );

    while (cap.read(frame))
    {
        auto dets = detect(network, frame, inputSize);
        //Tableau de detection donné a bytetrack
        std::vector<byte_track::Object> objects;

#if 1 == CHOIX
        cv::Mat img_gray = detectionContour(frame);

        cv::imshow("YOLO", img_gray);
#elif 2 == CHOIX
        cv::Mat img_seuil = seuillage_couleur(frame);

        cv::imshow("YOLO", img_seuil);
#else
        for(const auto &det : dets)
        {
            if(det.classId != 0)
                continue;

            else
            {
                objects.emplace_back(
                    byte_track::Rect<float>(
                    det.box.x,
                    det.box.y,
                    det.box.width,
                    det.box.height
                ),
                det.classId,
                det.acc
                );
            }
        }
        const auto tracks = tracker.update(objects);
        /*drawBox(frame, dets);
        cv::imshow("YOLO", frame);*/
#endif
        /*if (cv::waitKey(1) == 27) break;
    }*/
    drawTracks(frame, tracks);

cv::imshow("Tracking of People", frame);

if (cv::waitKey(1) == 27)
    break;
    }
    return 0;
}

// *************************************************************************************
// letterbox : redimensionne l'image en conservant son ratio, puis la colle dans un carré
// size x size rempli de gris (114 = valeur de padding utilisée par Ultralytics).
//
// - scale (sortie) : facteur appliqué à l'image. Il sert ensuite à ramener les boîtes
//   prédites dans le repère de l'image d'origine.
// *************************************************************************************
static cv::Mat letterbox(const cv::Mat& img, int size, float& scale)
{
	// Le plus petit des deux ratios garantit que l'image tient entièrement dans le carré.
	scale = std::min(size / static_cast<float>(img.cols), size / static_cast<float>(img.rows));
	const int w = static_cast<int>(std::round(img.cols * scale));
	const int h = static_cast<int>(std::round(img.rows * scale));

	cv::Mat resized;
	cv::resize(img, resized, cv::Size(w, h));

	// Canevas gris de taille size x size, même type que l'entrée (CV_8UC3 attendu).
	cv::Mat img_out(size, size, img.type(), cv::Scalar(114, 114, 114));
	resized.copyTo(img_out(cv::Rect(0, 0, w, h)));
	
	return img_out;
}

// *************************************************************************************
// detect : prétraitement + inférence + post-traitement pour UNE image.
// Retourne les détections filtrées, en coordonnées de l'image d'origine.
// *************************************************************************************
static std::vector<Detection> detect(cv::dnn::Net& net, const cv::Mat& frame, int inputSize)
{
    float scale = 1.0f;
	const cv::Mat input = letterbox(frame, inputSize, scale);

    // blobFromImage fait trois choses :
	//   - multiplie par 1/255 -> pixels dans [0,1] (normalisation attendue par YOLO)
	//   - swapRB = true      -> BGR (OpenCV) vers RGB (ce que le modèle a vu à l'entraînement)
	//   - réorganise en NCHW -> tenseur 1x3xHxW
    const cv::Mat blob = cv::dnn::blobFromImage(input, 1.0 / 255.0, cv::Size(inputSize, inputSize), cv::Scalar(), true, false);
	net.setInput(blob);
	const cv::Mat out = net.forward();	// l'inférence du modèle
    // out est un tenseur de dimension 3 et de taille 1x300x6
    // le modèle yolo retourne les 300 meilleurs détection
    // le 6 correspend aux données de chaque détection
    // x1, y1, x2, y2, accuracy, classeId

    // std::cout << "dims=" << out.dims << " shape=";
    // for (int d = 0; d < out.dims; ++d) std::cout << out.size[d] << (d + 1 < out.dims ? "x" : "\n");
    // std::cout << "type=" << out.type() << " (CV_32F=" << CV_32F << ")\n";

    // Garde-fou : on vérifie qu'on a bien un export end2end (1 x N x 6).
	if (out.dims != 3 || out.size[2] != 6)
        throw std::runtime_error("Sortie inattendue : ce code attend un export end2end (1x300x6)");
    
    const int n = out.size[1];  // nb de detection
    const float* data = out.ptr<float>();
    const cv::Rect frameRect(0, 0, frame.cols, frame.rows);

    std::vector<Detection> dets;
    for (int i = 0; i < n; i++)
    {
        // Chaque ligne = 6 floats. Coordonnées exprimées dans le repère de l'image letterboxée.
        const float* r = data + i * 6;              // x1, y1, x2, y2, conf, classe
        const float acc = r[4];                     // On recupère l'accuracy
        const int classId = static_cast<int>(r[5]); // On recupère la classId

        // Filtrage : score insuffisant ou mauvaise classe -> on jette.
        if (acc < ACC_THRESHOLD) continue;
        //if (PERSON_ONLY && (classId != 0)) continue;

        // On crée une box avec les coordonnées des detections
        cv::Rect box(cv::Point(static_cast<int>(r[0]/scale),    // x1
                            static_cast<int>(r[1]/scale)),      // y1
                     cv::Point(static_cast<int>(r[2]/scale),    // x2
                            static_cast<int>(r[3]/scale)));     // y2

        // Intersection avec le cadre de l'image : supprime les débordements, notamment
		// les boîtes qui tombent dans la zone de padding grise.
        box &= frameRect;
        if (box.area() > 0)
            dets.push_back({box, acc, classId});
    }

    return dets;
}

