#include "../include/mesures.h"

#include <cstdio>
#include <algorithm>

// *************************************************************************************
// temps_ms : lit une horloge et renvoie le temps en millisecondes.
// - CLOCK_REALTIME          : temps réel écoulé (pour les IPS et les durées)
// - CLOCK_PROCESS_CPUTIME_ID : temps de calcul du processus
// - CLOCK_THREAD_CPUTIME_ID  : temps de calcul du thread
// *************************************************************************************
double temps_ms(clockid_t horloge)
{
    struct timespec ts;
    clock_gettime(horloge, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec * 0.000001;
}

// *************************************************************************************
// afficher_stats : moyenne, min, max et 95e centile d'une série de mesures.
// Le p95 = 95 % des images sont traitées plus vite que cette valeur (pire cas réaliste).
// *************************************************************************************
void afficher_stats(const char* nom, std::vector<double> v)
{
    if (v.empty()) return;

    double somme = 0;
    for (double x : v) somme += x;
    std::sort(v.begin(), v.end());
    double moyenne = somme / v.size();
    double p95 = v[(size_t)(0.95 * (v.size() - 1))];
    printf("%-15s moy %7.2f ms | min %7.2f | max %7.2f | p95 %7.2f\n",
           nom, moyenne, v.front(), v.back(), p95);
}

// *************************************************************************************
// afficher_bilan : IPS = nombre d'images / temps réel écoulé.
// Charge CPU = temps de calcul / temps réel. 100 % = un cœur plein,
// plus de 100 % = plusieurs cœurs utilisés en même temps.
// *************************************************************************************
void afficher_bilan(size_t nb_images, double duree_mur_ms, double duree_cpu_ms)
{
    printf("Images mesurées : %zu\n", nb_images);
    printf("IPS moyen       : %.2f images/s\n", nb_images / (duree_mur_ms / 1000.0));
    printf("Charge CPU      : %.0f %% (100 %% = 1 cœur plein)\n\n", 100.0 * duree_cpu_ms / duree_mur_ms);
}
