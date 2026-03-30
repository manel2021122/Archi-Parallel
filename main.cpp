// ============================================================
// main.cpp
// Point d'entrée du simulateur de téléchargement multi-thread.
//
// Fonctionnement général :
//   1. Vérifie si un fichier d'état existe (reprise possible)
//   2. Initialise ou restaure le DownloadManager
//   3. Lance le téléchargement dans un thread secondaire
//   4. Lit les commandes de l'utilisateur en boucle (pause/reprise/stop)
// ============================================================

#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <chrono>
#include "DownloadManager.h"
#include "StateManager.h"

// Fichier de sauvegarde de l'état
static const std::string STATE_FILE = "download_state.txt";

// Paramètres du téléchargement simulé
static const std::string FILENAME    = "ubuntu-24.04-desktop-amd64.iso";
static const long long   TOTAL_SIZE  = 256LL * 1024 * 1024; // 256 Mo simulés
static const int         NUM_SEGMENTS = 4;

// ------------------------------------------------------------------
// Affiche l'aide des commandes disponibles
// ------------------------------------------------------------------
void printHelp() {
    std::cout << "\nCommandes disponibles :\n"
              << "  p  - Pause\n"
              << "  r  - Reprendre\n"
              << "  s  - Arrêter et sauvegarder\n"
              << "  q  - Quitter (sans sauvegarder)\n"
              << "  h  - Aide\n\n";
}

// ------------------------------------------------------------------
// main
// ------------------------------------------------------------------
int main() {
    std::cout << "╔════════════════════════════════════════════════╗\n"
              << "║  Simulateur de téléchargement multi-thread     ║\n"
              << "║  Version 1.0 - C++17 std::thread               ║\n"
              << "╚════════════════════════════════════════════════╝\n\n";

    StateManager stateMgr(STATE_FILE);

    // ----------------------------------------------------------
    // Gestion de la reprise
    // Si un fichier d'état existe, on propose de reprendre.
    // ----------------------------------------------------------
    bool resume = false;
    DownloadMeta savedMeta;

    if (stateMgr.exists()) {
        std::cout << "⚠  Un téléchargement interrompu a été détecté.\n"
                  << "   Voulez-vous le reprendre ? (o/n) : ";
        char choice;
        std::cin >> choice;
        std::cin.ignore(); // Consomme le '\n' restant dans le buffer
        if (choice == 'o' || choice == 'O') {
            if (stateMgr.load(savedMeta)) {
                resume = true;
                std::cout << "\n✓ État chargé pour : " << savedMeta.filename << "\n";
            } else {
                std::cerr << "✗ Erreur lors du chargement de l'état.\n";
            }
        } else {
            // L'utilisateur ne veut pas reprendre : on supprime l'ancien état
            stateMgr.remove();
            std::cout << "  Ancien état supprimé. Démarrage d'un nouveau téléchargement.\n";
        }
    }

    // ----------------------------------------------------------
    // Création du DownloadManager
    // ----------------------------------------------------------
    DownloadManager manager(FILENAME, TOTAL_SIZE, NUM_SEGMENTS, stateMgr);

    if (resume) {
        // Restaure les segments depuis l'état sauvegardé
        manager.loadFromState(savedMeta);
    }

    // ----------------------------------------------------------
    // Lancement du téléchargement dans un thread dédié
    // (permet de lire les commandes de l'utilisateur en parallèle)
    // ----------------------------------------------------------
    std::atomic<bool> downloadDone{false};

    std::thread downloadThread([&]() {
        manager.start();
        downloadDone.store(true);
    });

    printHelp();

    // ----------------------------------------------------------
    // Boucle de commandes utilisateur
    // ----------------------------------------------------------
    std::string cmd;
    while (!downloadDone.load()) {
        // Lecture non bloquante simulée : on vérifie si la fin est atteinte
        std::cout << "> ";
        if (std::getline(std::cin, cmd)) {
            if (cmd == "p" || cmd == "P") {
                manager.pause();
            } else if (cmd == "r" || cmd == "R") {
                manager.resume();
            } else if (cmd == "s" || cmd == "S") {
                // Arrêt propre avec sauvegarde (déjà automatique)
                manager.stop();
                break;
            } else if (cmd == "q" || cmd == "Q") {
                // Quitter sans sauvegarder (supprime le fichier d'état)
                manager.stop();
                stateMgr.remove();
                std::cout << "[Main] Fichier d'état supprimé. Au revoir.\n";
                break;
            } else if (cmd == "h" || cmd == "H") {
                printHelp();
            } else if (!cmd.empty()) {
                std::cout << "Commande inconnue. Tapez 'h' pour l'aide.\n";
            }
        }

        // Petite pause pour éviter de surcharger le terminal
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    // Attend que le thread de téléchargement se termine
    if (downloadThread.joinable()) {
        downloadThread.join();
    }

    std::cout << "\n[Main] Programme terminé.\n";
    return 0;
}
