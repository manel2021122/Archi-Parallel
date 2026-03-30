#pragma once
#include <string>
#include <atomic>

// ============================================================
// Segment.h
// Représente un morceau (segment) du fichier à télécharger.
// Chaque segment est téléchargé indépendamment par un thread.
// ============================================================

// États possibles d'un segment
enum class SegmentState {
    PENDING,    // En attente, pas encore démarré
    RUNNING,    // En cours de téléchargement
    PAUSED,     // Mis en pause
    DONE        // Terminé avec succès
};

// Convertit un SegmentState en string lisible
std::string stateToString(SegmentState s);

// Convertit une string en SegmentState (pour la reprise)
SegmentState stringToState(const std::string& s);

// ============================================================
// Classe Segment
// Contient toutes les métadonnées d'un segment de téléchargement.
// Les champs sont protégés par le DownloadManager via un mutex.
// ============================================================
class Segment {
public:
    int         id;           // Identifiant unique du segment (0, 1, 2, ...)
    long long   begin;        // Position de début dans le fichier (octet)
    long long   end;          // Position de fin dans le fichier (octet, inclus)
    long long   current;      // Position courante (octets déjà "téléchargés")
    SegmentState state;       // État courant du segment

    // Constructeur
    Segment(int id, long long begin, long long end);

    // Constructeur par défaut (pour la désérialisation)
    Segment() = default;

    // Retourne le pourcentage de progression de ce segment (0.0 à 100.0)
    double progress() const;

    // Retourne la taille totale du segment en octets
    long long size() const;

    // Retourne les octets déjà traités
    long long downloaded() const;
};
