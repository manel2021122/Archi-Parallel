#include "Segment.h"

// ============================================================
// Segment.cpp
// Implémentation de la classe Segment.
// ============================================================

std::string stateToString(SegmentState s) {
    switch (s) {
        case SegmentState::PENDING: return "PENDING";
        case SegmentState::RUNNING: return "RUNNING";
        case SegmentState::PAUSED:  return "PAUSED";
        case SegmentState::DONE:    return "DONE";
        default:                    return "UNKNOWN";
    }
}

SegmentState stringToState(const std::string& s) {
    if (s == "PENDING") return SegmentState::PENDING;
    if (s == "RUNNING") return SegmentState::RUNNING;
    if (s == "PAUSED")  return SegmentState::PAUSED;
    if (s == "DONE")    return SegmentState::DONE;
    return SegmentState::PENDING; // valeur par défaut
}

Segment::Segment(int id, long long begin, long long end)
    : id(id), begin(begin), end(end), current(begin), state(SegmentState::PENDING)
{}

double Segment::progress() const {
    long long total = size();
    if (total <= 0) return 100.0;
    long long done = downloaded();
    return (static_cast<double>(done) / total) * 100.0;
}

long long Segment::size() const {
    return end - begin + 1;
}

long long Segment::downloaded() const {
    return current - begin;
}
