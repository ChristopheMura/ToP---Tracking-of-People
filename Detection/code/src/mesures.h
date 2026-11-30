#ifndef MESURES_H
#define MESURES_H

#include <time.h>
#include <vector>

// Lit une horloge et renvoie le temps en millisecondes
double temps_ms(clockid_t horloge);

// Affiche moyenne, min, max et 95e centile d'une série de mesures
void afficher_stats(const char* nom, std::vector<double> v);

// Affiche le nombre d'images, les IPS et la charge CPU
void afficher_bilan(size_t nb_images, double duree_mur_ms, double duree_cpu_ms);

#endif
