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
#include <algorithm>
#include <cstdio>

#include "ByteTrack/BYTETracker.h"
#include "../include/display.h"

#include "../include/mylib.h"
#include "../include/mesures.h"

// Seuil de confiance minimal pour garder une détection.
#define ACC_THRESHOLD 0.05f     // seuil de 5%
// Si true, on ne garde que la classe 0 ("person" dans COCO).
#define PERSON_ONLY true

#define CHOIX 0

// ---------------- Paramètres des mesures ----------------
// 1 = avec YOLO, 0 = sans YOLO (webcam + affichage seuls)
#define AVEC_YOLO 1
// Nombre d'images mesurées (après la chauffe)
#define NB_IMAGES 500
// Premières images ignorées : YOLO est plus lent au démarrage
#define CHAUFFE 20

// Durées (en ms) des 3 étapes internes de detect()
struct Temps
{
    double pre;     // letterbox + blobFromImage
    double inf;     // net.forward()
    double post;    // lecture des détections
};


static cv::Mat letterbox(const cv::Mat& img, int size, float& scale);

static std::vector<Detection> detect(cv::dnn::Net& net, const cv::Mat& frame, int inputSize, Temps& t);

int main(int argc, char** argv)
{
	// --- Variables utilisées --- //
	std::vector<double> v_capture, v_pre, v_inf, v_post, v_track, v_dessin, v_aff, v_total, v_cpu;
    int i = 0, touche = 0;
    FILE* csv = NULL;
    Temps t = {0, 0, 0};
    double cpu0 = 0, cpu1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, debut_mur = 0, debut_cpu = 0, duree_mur = 0, duree_cpu = 0;
    // --- Fin déclaration des variables --- //
    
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

    std::cout << "OpenCV " << CV_VERSION << std::endl;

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
		// On test le modèle avec une image grise
		const cv::Mat dummy(inputSize, inputSize, CV_8UC3, cv::Scalar(114, 114, 114));
		Temps t_dummy;
		detect(network, dummy, inputSize, t_dummy);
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
        Temps t;
        auto dets = detect(network, img, inputSize, t);
        drawBox(img, dets);

        printf("Prétraitement : %.2f ms\n", t.pre);
        printf("Inférence     : %.2f ms\n", t.inf);
        printf("Post-trait.   : %.2f ms\n", t.post);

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
        18,     // FPS
        120,    // track buffer
        0.5f,   // track threshold
        0.6f,   // high threshold
        0.8f    // match threshold
    );

    /*--------------------
    Préparation des mesures
    -----------------------*/
    csv = fopen(AVEC_YOLO ? "mesures_yolo.csv" : "mesures_sans_yolo.csv", "w");
    fprintf(csv, "image;capture_ms;pretraitement_ms;inference_ms;posttraitement_ms;tracking_ms;dessin_ms;affichage_ms;total_ms;cpu_thread_ms\n");

    

    while (i < NB_IMAGES + CHAUFFE)
    {
        // Début de la vraie mesure une fois la chauffe terminée
        if (i == CHAUFFE)
        {
            debut_mur = temps_ms(CLOCK_MONOTONIC);
            debut_cpu = temps_ms(CLOCK_PROCESS_CPUTIME_ID);
        }

        cpu0 = temps_ms(CLOCK_THREAD_CPUTIME_ID); // temps cpu au départ des mesures //
        t0 = temps_ms(CLOCK_MONOTONIC); // temps clock realtime au départ //

        if (!cap.read(frame))
            break;
        t1 = temps_ms(CLOCK_MONOTONIC);

        std::vector<Detection> dets;
#if AVEC_YOLO
        dets = detect(network, frame, inputSize, t);
#endif
        t2 = temps_ms(CLOCK_MONOTONIC); // temps une fois l'image de la webcam récup //
        t3 = t2;
        t4 = t2;

        //Tableau de detection donné a bytetrack
        std::vector<byte_track::Object> objects;

#if 1 == CHOIX
        cv::Mat img_gray = detectionContour(frame);
        t4 = temps_ms(CLOCK_MONOTONIC);   // dans ce mode, "dessin" = temps du filtre

        cv::imshow("Tracking of People", img_gray);
#elif 2 == CHOIX
        cv::Mat img_seuil = seuillage_couleur(frame);
        t4 = temps_ms(CLOCK_MONOTONIC);   // dans ce mode, "dessin" = temps du filtre

        cv::imshow("Tracking of People", img_seuil);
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
        t3 = temps_ms(CLOCK_MONOTONIC); // temps une fois que le tracker a fait son taff //

        drawTracks(frame, tracks);
        t4 = temps_ms(CLOCK_MONOTONIC); // temps une fois le dessin des boites tracées //

        cv::imshow("Tracking of People", frame);
#endif
        touche = cv::waitKey(1);
        t5 = temps_ms(CLOCK_MONOTONIC); // temps une fois l'affichage effectué //
        cpu1 = temps_ms(CLOCK_THREAD_CPUTIME_ID); // temps une fois tout fini coquin //

        // On n'enregistre qu'après la chauffe
        if (i >= CHAUFFE)
        {
            v_capture.push_back(t1 - t0);
            v_pre.push_back(t.pre);
            v_inf.push_back(t.inf);
            v_post.push_back(t.post);
            v_track.push_back(t3 - t2);
            v_dessin.push_back(t4 - t3);
            v_aff.push_back(t5 - t4);
            v_total.push_back(t5 - t0);
            v_cpu.push_back(cpu1 - cpu0);

            fprintf(csv, "%d;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f\n", i - CHAUFFE,
                    t1 - t0, t.pre, t.inf, t.post, t3 - t2, t4 - t3, t5 - t4, t5 - t0, cpu1 - cpu0);
        }

        i++;
        if (touche == 27) break;
    }

    duree_mur = temps_ms(CLOCK_MONOTONIC) - debut_mur;
    duree_cpu = temps_ms(CLOCK_PROCESS_CPUTIME_ID) - debut_cpu;
    fclose(csv);

    /*--------------------
    Résultats
    -----------------------*/
    if (v_total.empty())
    {
        printf("Pas assez d'images pour mesurer (minimum %d de chauffe)\n", CHAUFFE);
        return 0;
    }

    printf("\n=== OpenCV %s | Mode : %s | CHOIX = %d | entrée %dx%d ===\n",
           CV_VERSION, AVEC_YOLO ? "AVEC YOLO" : "SANS YOLO", CHOIX, inputSize, inputSize);
    afficher_bilan(v_total.size(), duree_mur, duree_cpu);

    afficher_stats("Capture", v_capture);
    afficher_stats("Prétraitement", v_pre);
    afficher_stats("Inférence", v_inf);
    afficher_stats("Post-trait.", v_post);
    afficher_stats("Tracking", v_track);
    afficher_stats("Dessin/filtre", v_dessin);
    afficher_stats("Affichage", v_aff);
    afficher_stats("Total image", v_total);
    afficher_stats("CPU thread", v_cpu);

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
// t (sortie) : durée de chacune des 3 étapes, en ms.
// *************************************************************************************
static std::vector<Detection> detect(cv::dnn::Net& net, const cv::Mat& frame, int inputSize, Temps& t)
{
    double t0 = temps_ms(CLOCK_MONOTONIC);

    float scale = 1.0f;
	const cv::Mat input = letterbox(frame, inputSize, scale);

    // blobFromImage fait trois choses :
	//   - multiplie par 1/255 -> pixels dans [0,1] (normalisation attendue par YOLO)
	//   - swapRB = true      -> BGR (OpenCV) vers RGB (ce que le modèle a vu à l'entraînement)
	//   - réorganise en NCHW -> tenseur 1x3xHxW
    const cv::Mat blob = cv::dnn::blobFromImage(input, 1.0 / 255.0, cv::Size(inputSize, inputSize), cv::Scalar(), true, false);
    double t1 = temps_ms(CLOCK_MONOTONIC);

	net.setInput(blob);
	const cv::Mat out = net.forward();	// l'inférence du modèle
    double t2 = temps_ms(CLOCK_MONOTONIC);
    // out est un tenseur de dimension 3 et de taille 1x300x6
    // le modèle yolo retourne les 300 meilleurs détection
    // le 6 correspend aux données de chaque détection
    // x1, y1, x2, y2, accuracy, classeId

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
    double t3 = temps_ms(CLOCK_MONOTONIC);

    t.pre = t1 - t0;
    t.inf = t2 - t1;
    t.post = t3 - t2;

    return dets;
}
