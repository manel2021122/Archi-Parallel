#pragma once
#include <string>
#include <vector>
#include "Segment.h"

// ============================================================
// StateManager.h
// Responsable de la sauvegarde et du chargement de l'état
// du téléchargement dans un fichier texte simple.
//
// Format du fichier de sauvegarde (texte) :
//   filename=<nom>
//   totalSize=<taille>
//   segmentCount=<nb>
//   segment.<id>.begin=<val>
//   segment.<id>.end=<val>
//   segment.<id>.current=<val>
//   segment.<id>.state=<val>
// ============================================================

// Structure légère pour les métadonnées globales
struct DownloadMeta {
    std::string filename;
    long long   totalSize;
    std::vector<Segment> segments;
};

class StateManager {
public:
    // Chemin du fichier de sauvegarde
    explicit StateManager(const std::string& stateFilePath);

    // Sauvegarde l'état courant sur disque
    // Retourne true si succès
    bool save(const DownloadMeta& meta);

    // Charge l'état depuis le fichier
    // Retourne true si le fichier existe et est lisible
    bool load(DownloadMeta& meta);

    // Supprime le fichier d'état (téléchargement terminé)
    bool remove();

    // Indique si un fichier d'état existe déjà
    bool exists() const;

private:
    std::string path_; // Chemin complet du fichier d'état
};
