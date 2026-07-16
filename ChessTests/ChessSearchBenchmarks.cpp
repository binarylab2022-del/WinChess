#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

// This micro-benchmark intentionally includes the core translation unit.  It
// measures comparable fixed-depth searches without needing a DLL host.
#include "../ChessDLL/engine.cpp"

namespace {
constexpr const char* kReferenceFen =
    "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";

struct Result {
    std::string label;
    std::string bestMove;
    int depth = 0;
    int score = 0;
    U64 nodes = 0;
    long long timeMs = 0;
    U64 ttHits = 0;
    U64 ttProbes = 0;
    U64 pvsResearches = 0;
    U64 lmrReductions = 0;
    U64 aspirationRetries = 0;
};

Result run(const std::string& label, bool pvs, bool lmr, bool aspiration, int depth) {
    InitialiserJeu();
    if (!SetFEN(kReferenceFen)) {
        throw std::runtime_error("Reference FEN could not be loaded");
    }

    SetTempsLimite(30'000);
    SetUseTT(true);
    SetUseMoveOrdering(true);
    SetUsePVS(pvs);
    SetUseLMR(lmr);
    SetUseAspirationWindows(aspiration);
    ViderTableTransposition();
    PreparerRecherche();

    const int move = chercherMeilleurCoup(depth);
    return {
        label,
        coupVersUCI(move),
        derniereProfondeurTerminee,
        dernierScoreRecherche,
        noeudsComptes,
        dernierTempsRechercheMs,
        ttTouches,
        ttSondages,
        pvsRecherches,
        lmrReductions,
        aspirationRelances
    };
}

void print(const Result& result, U64 baselineNodes) {
    const double saved = baselineNodes == 0
        ? 0.0
        : 100.0 * (static_cast<double>(baselineNodes) - result.nodes) /
            static_cast<double>(baselineNodes);
    const U64 nps = result.timeMs > 0
        ? result.nodes * 1000ULL / static_cast<U64>(result.timeMs)
        : 0ULL;

    std::cout << std::left << std::setw(22) << result.label
              << " depth=" << result.depth
              << " move=" << result.bestMove
              << " score=" << result.score
              << " nodes=" << result.nodes
              << " time_ms=" << result.timeMs
              << " nps=" << nps
              << " saved_vs_baseline=" << std::fixed << std::setprecision(1) << saved << "%"
              << " tt=" << result.ttHits << '/' << result.ttProbes
              << " pvs_researches=" << result.pvsResearches
              << " lmr_reductions=" << result.lmrReductions
              << " aspiration_retries=" << result.aspirationRetries
              << '\n';
}
} // namespace

int main(int argc, char** argv) {
    const int depth = argc >= 2 ? std::clamp(std::atoi(argv[1]), 1, 12) : 6;

    const Result baseline = run("Alpha-beta baseline", false, false, false, depth);
    const Result pvsOnly = run("PVS + TT ordering", true, false, false, depth);
    const Result full = run("PVS + LMR + aspiration", true, true, true, depth);

    print(baseline, baseline.nodes);
    print(pvsOnly, baseline.nodes);
    print(full, baseline.nodes);
    return EXIT_SUCCESS;
}
