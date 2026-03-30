#include "DownloadManager.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <chrono>

// ============================================================
// DownloadManager.cpp
// Implémentation du gestionnaire de téléchargement.
// ============================================================

// ------------------------------------------------------------------
// Constructeur : on mémorise les paramètres et on découpe le fichier
// ------------------------------------------------------------------
DownloadManager::DownloadManager(const std::string& filename,
                                 long long totalSize,
                                 int numSegments,
                                 StateManager& stateMgr)
    : filename_(filename),
      totalSize_(totalSize),
      numSegments_(numSegments),
      stateMgr_(stateMgr)
{
    initSegments();
}

// ------------------------------------------------------------------
// Découpage du fichier en segments de taille égale.
// Le dernier segment prend les octets restants.
// ------------------------------------------------------------------
void DownloadManager::initSegments() {
    segments_.clear();
    long long segSize = totalSize_ / numSegments_;
    for (int i = 0; i < numSegments_; ++i) {
        long long beg = i * segSize;
        long long end = (i == numSegments_ - 1)
                        ? totalSize_ - 1
                        : beg + segSize - 1;
        segments_.emplace_back(i, beg, end);
    }
}

// ------------------------------------------------------------------
// Charge l'état depuis un DownloadMeta sauvegardé.
// Seuls les segments non terminés seront redémarrés.
// ------------------------------------------------------------------
void DownloadManager::loadFromState(const DownloadMeta& meta) {
    filename_    = meta.filename;
    totalSize_   = meta.totalSize;
    numSegments_ = static_cast<int>(meta.segments.size());
    segments_    = meta.segments;

    std::cout << "[DownloadManager] État chargé : "
              << segments_.size() << " segments.\n";

    for (const auto& seg : segments_) {
        std::cout << "  Segment " << seg.id
                  << " : " << std::fixed << std::setprecision(1)
                  << seg.progress() << "%"
                  << " [" << stateToString(seg.state) << "]\n";
    }
}

// ------------------------------------------------------------------
// Lance le téléchargement :
//   1. Crée un thread par segment non terminé
//   2. Lance la boucle de sauvegarde périodique
//   3. Attend la fin de tous les threads
// ------------------------------------------------------------------
void DownloadManager::start() {
    stopFlag_.store(false);
    paused_.store(false);

    std::cout << "\n[DownloadManager] Démarrage du téléchargement de \""
              << filename_ << "\" (" << totalSize_ / (1024*1024) << " Mo)\n\n";

    // Lance un thread par segment non déjà terminé
    threads_.clear();
    for (int i = 0; i < numSegments_; ++i) {
        if (segments_[i].state != SegmentState::DONE) {
            threads_.emplace_back(&DownloadManager::workerThread, this, i);
        } else {
            std::cout << "[Segment " << i << "] Déjà terminé, ignoré.\n";
        }
    }

    // Thread de sauvegarde périodique
    std::thread saver(&DownloadManager::saveLoop, this);

    // Attente de la fin de tous les workers
    for (auto& t : threads_) {
        if (t.joinable()) t.join();
    }

    // Arrête la boucle de sauvegarde
    stopFlag_.store(true);
    pauseCV_.notify_all(); // Débloquer saveLoop si elle attendait
    if (saver.joinable()) saver.join();

    // Sauvegarde finale et nettoyage
    if (isComplete()) {
        std::cout << "\n";
        std::cout << "╔══════════════════════════════════════════╗\n";
        std::cout << "║  ✓  TÉLÉCHARGEMENT TERMINÉ AVEC SUCCÈS  ║\n";
        std::cout << "╚══════════════════════════════════════════╝\n";
        std::cout << "  Fichier : " << filename_ << "\n";
        std::cout << "  Taille  : " << totalSize_ / (1024*1024) << " Mo\n\n";

        // Suppression du fichier d'état
        stateMgr_.remove();
    }
}

// ------------------------------------------------------------------
// Fonction exécutée par chaque thread worker.
// Simule le téléchargement octet par octet (par blocs de BYTES_PER_TICK).
// S'arrête si stopFlag_ ou si la pause est active.
// ------------------------------------------------------------------
void DownloadManager::workerThread(int segId) {
    // Marque le segment comme RUNNING (section critique courte)
    {
        std::lock_guard<std::mutex> lock(segMutex_);
        segments_[segId].state = SegmentState::RUNNING;
    }

    while (true) {
        // ---- Vérification de l'arrêt ----
        if (stopFlag_.load()) break;

        // ---- Vérification de la pause ----
        {
            std::unique_lock<std::mutex> lock(pauseMutex_);
            // Bloquant tant que paused_ est true
            pauseCV_.wait(lock, [this] {
                return !paused_.load() || stopFlag_.load();
            });
        }
        if (stopFlag_.load()) break;

        // ---- Lecture de la position courante (section critique) ----
        long long cur, end;
        {
            std::lock_guard<std::mutex> lock(segMutex_);
            cur = segments_[segId].current;
            end = segments_[segId].end;
        }

        // Segment déjà terminé ?
        if (cur > end) break;

        // ---- Avance dans le segment ----
        long long nextPos = std::min(cur + BYTES_PER_TICK, end + 1);

        {
            std::lock_guard<std::mutex> lock(segMutex_);
            segments_[segId].current = nextPos;
        }

        // ---- Tick de simulation (sleep) ----
        std::this_thread::sleep_for(std::chrono::milliseconds(TICK_MS));

        // ---- Vérifie si ce segment est terminé ----
        if (nextPos > end) {
            std::lock_guard<std::mutex> lock(segMutex_);
            segments_[segId].state = SegmentState::DONE;
            std::cout << "\n  [Segment " << segId << "] ✓ Terminé !\n";
            break;
        }
    }

    // Si on a été arrêté avant la fin, on marque PAUSED
    {
        std::lock_guard<std::mutex> lock(segMutex_);
        if (segments_[segId].state == SegmentState::RUNNING) {
            segments_[segId].state = SegmentState::PAUSED;
        }
    }
}

// ------------------------------------------------------------------
// Boucle de sauvegarde périodique.
// S'exécute dans un thread dédié.
// Toutes les SAVE_INTERVAL_MS ms, sauvegarde l'état.
// ------------------------------------------------------------------
void DownloadManager::saveLoop() {
    using namespace std::chrono_literals;
    while (!stopFlag_.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(SAVE_INTERVAL_MS));
        if (stopFlag_.load()) break;

        // Affiche la progression
        printProgress();

        // Sauvegarde l'état
        DownloadMeta meta = buildMeta();
        stateMgr_.save(meta);
    }
}

// ------------------------------------------------------------------
// Mise en pause : positionne le flag, les workers s'arrêtent dès
// qu'ils atteignent leur prochain point de vérification.
// ------------------------------------------------------------------
void DownloadManager::pause() {
    paused_.store(true);
    // Met les segments RUNNING en PAUSED
    std::lock_guard<std::mutex> lock(segMutex_);
    for (auto& seg : segments_) {
        if (seg.state == SegmentState::RUNNING) {
            seg.state = SegmentState::PAUSED;
        }
    }
    std::cout << "\n[DownloadManager] ⏸  Téléchargement mis en pause.\n";
}

// ------------------------------------------------------------------
// Reprise : réactive les segments en pause et réveille les workers.
// ------------------------------------------------------------------
void DownloadManager::resume() {
    {
        std::lock_guard<std::mutex> lock(segMutex_);
        for (auto& seg : segments_) {
            if (seg.state == SegmentState::PAUSED) {
                seg.state = SegmentState::RUNNING;
            }
        }
    }
    paused_.store(false);
    pauseCV_.notify_all(); // Réveille tous les workers bloqués
    std::cout << "[DownloadManager] ▶  Téléchargement repris.\n";
}

// ------------------------------------------------------------------
// Arrêt propre : signale aux threads de s'arrêter.
// ------------------------------------------------------------------
void DownloadManager::stop() {
    stopFlag_.store(true);
    paused_.store(false);
    pauseCV_.notify_all(); // Débloque les workers en pause
    std::cout << "\n[DownloadManager] ⏹  Arrêt demandé.\n";
}

// ------------------------------------------------------------------
// Vérifie si tous les segments sont DONE.
// ------------------------------------------------------------------
bool DownloadManager::isComplete() const {
    std::lock_guard<std::mutex> lock(segMutex_);
    for (const auto& seg : segments_) {
        if (seg.state != SegmentState::DONE) return false;
    }
    return true;
}

// ------------------------------------------------------------------
// Calcule la progression globale (moyenne pondérée des segments).
// ------------------------------------------------------------------
double DownloadManager::globalProgress() const {
    std::lock_guard<std::mutex> lock(segMutex_);
    long long totalDone = 0;
    for (const auto& seg : segments_) {
        totalDone += seg.downloaded();
    }
    if (totalSize_ <= 0) return 100.0;
    return (static_cast<double>(totalDone) / totalSize_) * 100.0;
}

// ------------------------------------------------------------------
// Affichage de la progression en console.
// Une barre par segment + progression globale.
// ------------------------------------------------------------------
void DownloadManager::printProgress() const {
    // Copie locale pour minimiser le temps de verrouillage
    std::vector<Segment> snap;
    {
        std::lock_guard<std::mutex> lock(segMutex_);
        snap = segments_;
    }

    // Calcule la progression globale
    long long totalDone = 0;
    for (const auto& seg : snap) totalDone += seg.downloaded();
    double global = (totalSize_ > 0)
                    ? (static_cast<double>(totalDone) / totalSize_) * 100.0
                    : 100.0;

    // ---- Affichage ----
    std::cout << "\n┌──────────────────────────────────────────────┐\n";
    std::cout << "│  " << filename_ << std::string(46 - filename_.size(), ' ') << "│\n";
    std::cout << "├──────────────────────────────────────────────┤\n";

    for (const auto& seg : snap) {
        double pct = seg.progress();
        int filled = static_cast<int>(pct / 5.0); // barre de 20 chars

        std::string bar = "[";
        for (int i = 0; i < 20; ++i) bar += (i < filled ? '#' : '-');
        bar += "]";

        std::ostringstream line;
        line << "│  Seg " << seg.id << " " << bar
             << " " << std::setw(5) << std::fixed << std::setprecision(1)
             << pct << "%"
             << " [" << stateToString(seg.state) << "]";
        // Padding pour aligner
        int padLen = 48 - static_cast<int>(line.str().size());
        if (padLen < 0) padLen = 0;
        std::cout << line.str() << std::string(padLen, ' ') << "│\n";
    }

    std::cout << "├──────────────────────────────────────────────┤\n";
    int gFilled = static_cast<int>(global / 5.0);
    std::string gBar = "[";
    for (int i = 0; i < 20; ++i) gBar += (i < gFilled ? '#' : '-');
    gBar += "]";
    std::ostringstream gline;
    gline << "│  Global  " << gBar
          << " " << std::setw(5) << std::fixed << std::setprecision(1)
          << global << "%";
    int gPad = 48 - static_cast<int>(gline.str().size());
    if (gPad < 0) gPad = 0;
    std::cout << gline.str() << std::string(gPad, ' ') << "│\n";
    std::cout << "└──────────────────────────────────────────────┘\n";
}

// ------------------------------------------------------------------
// Construit un DownloadMeta à partir de l'état courant (pour la sauvegarde).
// ------------------------------------------------------------------
DownloadMeta DownloadManager::buildMeta() const {
    DownloadMeta meta;
    meta.filename  = filename_;
    meta.totalSize = totalSize_;
    {
        std::lock_guard<std::mutex> lock(segMutex_);
        meta.segments = segments_;
    }
    return meta;
}
