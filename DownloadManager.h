#pragma once
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <string>
#include <chrono>
#include "Segment.h"
#include "StateManager.h"

// ============================================================
// DownloadManager.h
// Orchestrateur principal du téléchargement.
//
// Responsabilités :
//   - Découper le fichier en segments
//   - Lancer un thread par segment
//   - Synchroniser pause / reprise / arrêt
//   - Afficher la progression globale
//   - Déclencher les sauvegardes périodiques
// ============================================================

class DownloadManager {
public:
    // ---------------------------------------------------------
    // Constructeur
    // filename     : nom du fichier simulé
    // totalSize    : taille totale en octets
    // numSegments  : nombre de segments (= nombre de threads)
    // stateMgr     : gestionnaire d'état pour la persistance
    // ---------------------------------------------------------
    DownloadManager(const std::string& filename,
                    long long totalSize,
                    int numSegments,
                    StateManager& stateMgr);

    // Initialise les segments depuis un état sauvegardé (reprise)
    void loadFromState(const DownloadMeta& meta);

    // Lance le téléchargement (bloquant jusqu'à pause, stop ou fin)
    void start();

    // Met le téléchargement en pause (thread-safe)
    void pause();

    // Reprend après une pause (thread-safe)
    void resume();

    // Arrête proprement tous les threads
    void stop();

    // Retourne true si tous les segments sont DONE
    bool isComplete() const;

    // Affiche l'état courant dans la console
    void printProgress() const;

    // Retourne le pourcentage global de progression (0.0 - 100.0)
    double globalProgress() const;

private:
    // ---------------------------------------------------------
    // Données membres
    // ---------------------------------------------------------
    std::string   filename_;
    long long     totalSize_;
    int           numSegments_;
    StateManager& stateMgr_;

    std::vector<Segment>  segments_;   // Liste des segments
    std::vector<std::thread> threads_; // Un thread par segment

    // Synchronisation pause / reprise
    mutable std::mutex              pauseMutex_;
    std::condition_variable         pauseCV_;
    std::atomic<bool>               paused_{false};

    // Signal d'arrêt pour tous les threads
    std::atomic<bool>               stopFlag_{false};

    // Mutex protégeant l'accès en écriture aux segments
    mutable std::mutex              segMutex_;

    // Intervalle de sauvegarde automatique (en ms)
    static constexpr int SAVE_INTERVAL_MS = 1000;

    // Vitesse simulée : octets "téléchargés" par tick par thread
    static constexpr long long BYTES_PER_TICK = 512 * 1024LL; // 512 Ko/tick
    static constexpr int TICK_MS = 200; // intervalle entre deux ticks

    // ---------------------------------------------------------
    // Méthodes privées
    // ---------------------------------------------------------

    // Découpe totalSize_ en numSegments_ segments équilibrés
    void initSegments();

    // Fonction exécutée par chaque thread worker
    // Simule le téléchargement progressif du segment seg
    void workerThread(int segId);

    // Boucle de sauvegarde périodique (thread dédié)
    void saveLoop();

    // Construit un DownloadMeta à partir de l'état actuel
    DownloadMeta buildMeta() const;
};
