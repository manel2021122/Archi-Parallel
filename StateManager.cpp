#include "StateManager.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <map>

// ============================================================
// StateManager.cpp
// Gestion de la persistance de l'état du téléchargement.
// Utilise un format clé=valeur simple, sans dépendances externes.
// ============================================================

StateManager::StateManager(const std::string& stateFilePath)
    : path_(stateFilePath)
{}

bool StateManager::exists() const {
    std::ifstream f(path_);
    return f.good();
}

// -------------------------------------------------------
// Sauvegarde l'état dans le fichier texte.
// Format clé=valeur, une entrée par ligne.
// -------------------------------------------------------
bool StateManager::save(const DownloadMeta& meta) {
    std::ofstream out(path_);
    if (!out.is_open()) {
        std::cerr << "[StateManager] Impossible d'ouvrir : " << path_ << "\n";
        return false;
    }

    out << "filename=" << meta.filename << "\n";
    out << "totalSize=" << meta.totalSize << "\n";
    out << "segmentCount=" << meta.segments.size() << "\n";

    for (const auto& seg : meta.segments) {
        std::string prefix = "segment." + std::to_string(seg.id) + ".";
        out << prefix << "begin="   << seg.begin                    << "\n";
        out << prefix << "end="     << seg.end                      << "\n";
        out << prefix << "current=" << seg.current                  << "\n";
        out << prefix << "state="   << stateToString(seg.state)     << "\n";
    }

    return true;
}

// -------------------------------------------------------
// Charge l'état depuis le fichier texte.
// Reconstruit les segments à partir des clés lues.
// -------------------------------------------------------
bool StateManager::load(DownloadMeta& meta) {
    std::ifstream in(path_);
    if (!in.is_open()) {
        return false;
    }

    // On stocke toutes les paires clé=valeur dans une map
    std::map<std::string, std::string> kv;
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;
        std::string key   = line.substr(0, pos);
        std::string value = line.substr(pos + 1);
        kv[key] = value;
    }

    // Lecture des champs globaux
    if (kv.count("filename"))  meta.filename  = kv["filename"];
    if (kv.count("totalSize")) meta.totalSize = std::stoll(kv["totalSize"]);

    int count = 0;
    if (kv.count("segmentCount")) count = std::stoi(kv["segmentCount"]);

    meta.segments.resize(count);

    // Lecture de chaque segment
    for (int i = 0; i < count; ++i) {
        std::string prefix = "segment." + std::to_string(i) + ".";
        Segment& seg = meta.segments[i];
        seg.id = i;

        if (kv.count(prefix + "begin"))   seg.begin   = std::stoll(kv[prefix + "begin"]);
        if (kv.count(prefix + "end"))     seg.end     = std::stoll(kv[prefix + "end"]);
        if (kv.count(prefix + "current")) seg.current = std::stoll(kv[prefix + "current"]);
        if (kv.count(prefix + "state"))   seg.state   = stringToState(kv[prefix + "state"]);

        // Un segment RUNNING lors de la sauvegarde est traité comme PAUSED
        // car le programme a été interrompu
        if (seg.state == SegmentState::RUNNING) {
            seg.state = SegmentState::PAUSED;
        }
    }

    return true;
}

// -------------------------------------------------------
// Suppression du fichier d'état après complétion.
// -------------------------------------------------------
bool StateManager::remove() {
    if (std::remove(path_.c_str()) != 0) {
        std::cerr << "[StateManager] Impossible de supprimer : " << path_ << "\n";
        return false;
    }
    return true;
}
