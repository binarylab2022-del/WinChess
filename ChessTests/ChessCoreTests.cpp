#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#include <chrono>

// The test executable includes the engine translation unit deliberately so it can
// exercise internal invariants such as the incremental position hash.
#include "../ChessDLL/engine.cpp"

namespace {
int failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

std::string currentFen() {
    return GetFEN();
}

bool playUci(const std::string& move) {
    if (move.size() < 4) return false;
    const int fromCol = move[0] - 'a';
    const int fromRank = move[1] - '1';
    const int toCol = move[2] - 'a';
    const int toRank = move[3] - '1';
    if (fromCol < 0 || fromCol > 7 || toCol < 0 || toCol > 7 ||
        fromRank < 0 || fromRank > 7 || toRank < 0 || toRank > 7) {
        return false;
    }

    return JouerCoup(7 - fromRank, fromCol, 7 - toRank, toCol);
}

bool containsTarget(int fromRow, int fromCol, int toRow, int toCol) {
    int destinations[64]{};
    const int count = GetCoupsLegaux(fromRow, fromCol, destinations, 64);
    const int expected = toRow * 8 + toCol;
    for (int i = 0; i < count; ++i) {
        if (destinations[i] == expected) return true;
    }
    return false;
}

void expectPerft(const char* fen, int depth, U64 expected, const char* label) {
    expect(SetFEN(fen), std::string(label) + ": FEN should load");
    if (failures) return;
    const U64 actual = perft(depth);
    expect(actual == expected,
        std::string(label) + ": expected " + std::to_string(expected) +
        ", obtained " + std::to_string(actual));
    expect(zobristActuel == calculerZobrist(), std::string(label) + ": perft must restore the Zobrist key");
}
}

int main() {
    InitialiserJeu();

    const std::string initialFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    expect(currentFen() == initialFen, "Initial FEN must be canonical");
    expect(zobristActuel == calculerZobrist(), "Initial Zobrist key must match the board");

    // Representation/UI boundary: one snapshot contains the entire board and
    // the rule metadata. It must match the legacy square API exactly.
    unsigned char snapshot[64]{};
    int sideToMove = -1, castlingRights = -1, epSquare = -2;
    int halfmoveClock = -1, fullmoveNumber = -1;
    expect(GetBoardSnapshot(snapshot, 64, &sideToMove, &castlingRights,
            &epSquare, &halfmoveClock, &fullmoveNumber) == 64,
           "Board snapshot must return all 64 display squares");
    expect(snapshot[0] == TOUR_NOIR && snapshot[7 * 8 + 4] == ROI_BLANC,
           "Board snapshot must use stable display piece codes");
    expect(sideToMove == BLANC && castlingRights == 15 && epSquare == -1 &&
           halfmoveClock == 0 && fullmoveNumber == 1,
           "Initial board snapshot metadata must be canonical");
    for (int row = 0; row < 8; ++row)
        for (int col = 0; col < 8; ++col)
            expect(snapshot[row * 8 + col] == GetPieceAt(row, col),
                   "Snapshot and legacy square API must agree");
    expect(VerifierRepresentationPlateau(),
           "Initial bitboard representation must satisfy occupancy invariants");

    // New-game reset must restore castling rights after a previous FEN disabled them.
    expect(SetFEN("4k3/8/8/8/8/8/8/4K3 w - - 0 17"), "King-only FEN should load");
    InitialiserJeu();
    expect(currentFen() == initialFen, "InitialiserJeu must reset castling rights and counters");

    // FEN must preserve selective rights, clocks, and fullmove number.
    const std::string selectiveRights = "r3k2r/8/8/8/8/8/8/R3K2R w K - 12 34";
    expect(SetFEN(selectiveRights.c_str()), "Selective castling-rights FEN should load");
    expect(currentFen() == selectiveRights, "FEN round trip must preserve K only, clocks, and fullmove number");
    expect(GetBoardSnapshot(snapshot, 64, &sideToMove, &castlingRights,
            &epSquare, &halfmoveClock, &fullmoveNumber) == 64 &&
           castlingRights == 1 && halfmoveClock == 12 && fullmoveNumber == 34,
           "Snapshot metadata must preserve selective FEN state");
    expect(VerifierRepresentationPlateau(),
           "Loaded FEN must preserve bitboard representation invariants");
    const std::string beforeInvalidFen = currentFen();
    expect(!SetFEN("not a fen"), "Malformed FEN must be rejected");
    expect(currentFen() == beforeInvalidFen, "Rejected FEN must not mutate the current position");

    // Capturing a home rook removes that castling right immediately.
    expect(SetFEN("4k3/8/8/8/8/8/6b1/R3K2R b KQ - 0 1"), "Castling-capture test FEN should load");
    expect(playUci("g2h1"), "Black bishop must capture the h1 rook");
    expect(currentFen() == "4k3/8/8/8/8/8/8/R3K2b w Q - 0 2",
           "Capturing h1 rook must remove White kingside castling only");
    expect(containsTarget(7, 4, 7, 2), "White queenside castling must remain legal");
    expect(!containsTarget(7, 4, 7, 6), "White kingside castling must not remain legal");

    // Move filtering must not change clocks, last-move data, or hashes.
    InitialiserJeu();
    expect(playUci("g1f3"), "Nf3 must be legal from the initial position");
    const std::string afterNf3 = currentFen();
    expect(afterNf3 == "rnbqkbnr/pppppppp/8/8/8/5N2/PPPPPPPP/RNBQKB1R b KQkq - 1 1",
           "A quiet White move must increase the halfmove clock without changing the fullmove number");
    expect(GetBoardSnapshot(snapshot, 64, &sideToMove, &castlingRights,
            &epSquare, &halfmoveClock, &fullmoveNumber) == 64 &&
           snapshot[5 * 8 + 5] == CAVALIER_BLANC && sideToMove == NOIR &&
           halfmoveClock == 1 && fullmoveNumber == 1,
           "Snapshot must remain coherent after a committed move");
    expect(VerifierRepresentationPlateau(),
           "Committed move must preserve bitboard representation invariants");
    int fromRow, fromCol, toRow, toCol;
    GetDernierCoup(&fromRow, &fromCol, &toRow, &toCol);
    expect(fromRow == 7 && fromCol == 6 && toRow == 5 && toCol == 5,
           "Last move must be Nf3 before move generation");
    int destinations[64]{};
    GetCoupsLegaux(1, 0, destinations, 64);
    expect(currentFen() == afterNf3, "Legal-move generation must not mutate the FEN state");
    GetDernierCoup(&fromRow, &fromCol, &toRow, &toCol);
    expect(fromRow == 7 && fromCol == 6 && toRow == 5 && toCol == 5,
           "Legal-move generation must not overwrite last-move data");
    expect(zobristActuel == calculerZobrist(), "Legal-move generation must restore the Zobrist key");
    expect(AnnulerDernierCoup(), "Undo must succeed after Nf3");
    expect(currentFen() == initialFen, "Undo must restore the complete initial FEN state");
    GetDernierCoup(&fromRow, &fromCol, &toRow, &toCol);
    expect(fromRow == -1 && fromCol == -1 && toRow == -1 && toCol == -1,
           "Undo must restore the previous last-move state");

    // Initial position counts as the first repetition occurrence.
    InitialiserJeu();
    const std::vector<std::string> repetitionCycle = {
        "g1f3", "g8f6", "f3g1", "f6g8"
    };
    for (const auto& move : repetitionCycle) expect(playUci(move), "First repetition cycle move should be legal: " + move);
    expect(!repetitionTriple(), "Two occurrences must not be declared a threefold repetition");
    for (const auto& move : repetitionCycle) expect(playUci(move), "Second repetition cycle move should be legal: " + move);
    expect(repetitionTriple(), "Initial position plus two returns must be a threefold repetition");

    // At the quiescence boundary, checkmate must not be evaluated as a legal stand-pat position.
    expect(SetFEN("7k/6Q1/7K/8/8/8/8/8 b - - 0 1"), "Checkmate FEN should load");
    expect(CoteAuTraitEnEchec(),
           "UI check-status API must report that the side to move is in check");
    tempsLimiteMs = 10000;
    demarrerChrono();
    expect(quiescence(-1000000, 1000000) == -900000,
           "Quiescence must return a mate score when the side to move has no evasion");

    // Search must leave the public position and the reversible hash history untouched.
    InitialiserJeu();
    SetTempsLimite(1000);
    const std::string fenAvantRecherche = currentFen();
    const U64 hashAvantRecherche = zobristActuel;
    const size_t tailleHistoriqueAvantRecherche = historiqueHashes.size();
    const int meilleurCoupInitial = chercherMeilleurCoup(4);
    expect(meilleurCoupInitial != 0, "Iterative deepening must return a legal root move");
    expect(derniereProfondeurTerminee >= 1,
           "At least one complete iterative-deepening iteration must be recorded");
    expect(!std::string(GetPV()).empty(),
           "A completed root search must expose a validated principal variation");
    expect(!std::string(GetPVUCI()).empty(),
           "A completed root search must expose a UCI-form principal variation");

    // The live-analysis API is intentionally separate from mutable board state.
    // It exposes only the last fully completed iterative-deepening result.
    int profondeurEnCours = -1, profondeurTerminee = -1, scoreProgression = 0;
    unsigned long long noeudsProgression = 0;
    long long tempsProgression = -1;
    int rechercheActive = -1;
    char meilleurCoupUci[16]{};
    char pvUci[1024]{};
    GetSearchProgress(&profondeurEnCours, &profondeurTerminee, &scoreProgression,
        &noeudsProgression, &tempsProgression, meilleurCoupUci,
        static_cast<int>(sizeof(meilleurCoupUci)), pvUci,
        static_cast<int>(sizeof(pvUci)), &rechercheActive);
    expect(rechercheActive == 0 && profondeurTerminee >= 1 &&
           profondeurEnCours == profondeurTerminee,
           "Completed search progress must expose a stable completed depth");
    expect(noeudsProgression > 0 && tempsProgression >= 0,
           "Search progress must expose node and elapsed-time telemetry");
    expect(std::string(meilleurCoupUci).size() >= 4 && !std::string(pvUci).empty(),
           "Search progress must expose a UCI best move and stable principal variation");
    expect(std::string(GetPVUCI()) == std::string(pvUci),
           "GetPVUCI must return the same stable PV as the live progress snapshot");

    expect(currentFen() == fenAvantRecherche,
           "Search must not mutate the FEN position");
    expect(zobristActuel == hashAvantRecherche,
           "Search must restore the public Zobrist key");
    expect(historiqueHashes.size() == tailleHistoriqueAvantRecherche,
           "Temporary search plies must be removed from repetition history");

    // Strength/performance phase: PVS, LMR, aspiration windows and the new
    // TT replacement policy must preserve legal results and public state.
    const std::string searchFen =
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
    expect(SetFEN(searchFen.c_str()), "Search benchmark FEN should load");
    SetTempsLimite(30000);
    SetUseTT(true);
    SetUseMoveOrdering(true);
    SetUsePVS(false);
    SetUseLMR(false);
    SetUseAspirationWindows(false);
    ViderTableTransposition();
    PreparerRecherche();
    const int moveSansSelectivite = chercherMeilleurCoup(5);
    const int scoreSansSelectivite = dernierScoreRecherche;
    expect(moveSansSelectivite != 0,
           "Baseline alpha-beta search must return a legal move");
    expect(currentFen() == searchFen,
           "Baseline alpha-beta search must leave the position unchanged");

    expect(SetFEN(searchFen.c_str()), "Enhanced-search FEN should reload");
    SetUsePVS(true);
    SetUseLMR(true);
    SetUseAspirationWindows(true);
    ViderTableTransposition();
    PreparerRecherche();
    const int moveAmeliore = chercherMeilleurCoup(5);
    const int scoreAmeliore = dernierScoreRecherche;
    expect(moveAmeliore != 0,
           "Enhanced search must return a legal move");
    genererTousLesCoups();
    filtrerCoupsLegaux();
    expect(coupLegalPresent(moveAmeliore, moveList, moveCount),
           "Enhanced search must return a move from the legal root list");
    expect(scoreAmeliore == scoreSansSelectivite,
           "Selective search must preserve the fixed-depth root score on the regression position");
    expect(pvsRecherches > 0,
           "Principal Variation Search must perform at least one verification re-search");
    expect(lmrReductions > 0,
           "Late Move Reductions must be exercised on a non-trivial search");
    expect(aspirationRelances > 0,
           "Aspiration windows must widen when the previous score is outside the initial window");
    expect(currentFen() == searchFen && zobristActuel == calculerZobrist(),
           "Enhanced search must restore FEN and Zobrist state");

    // TT replacement prefers a deeper current entry, then naturally makes room
    // for a later search generation.  Both keys deliberately share one slot.
    ViderTableTransposition();
    useTT = true;
    generationTT = 10;
    const U64 cleProfonde = 5ULL;
    const U64 cleCollision = cleProfonde + static_cast<U64>(masqueTTActif) + 1ULL;
    enregistrerTT(cleProfonde, 10, 123, TT_EXACT, 111, 0);
    enregistrerTT(cleCollision, 2, 45, TT_EXACT, 222, 0);
    TTEntry& caseCollision = transpositionTable[static_cast<int>(cleProfonde & masqueTTActif)];
    expect(caseCollision.cle == cleProfonde,
           "TT replacement must retain a deeper current-generation entry");
    for (int i = 0; i < 12; ++i) nouvelleGenerationTT();
    enregistrerTT(cleCollision, 2, 45, TT_EXACT, 222, 0);
    expect(caseCollision.cle == cleCollision,
           "TT replacement must permit a fresh later-generation entry");
    usePVS = useLMR = useAspirationWindows = true;

    // Quiet promotions are tactical and must be part of the quiescence move set.
    expect(SetFEN("7k/P7/8/8/8/8/8/7K w - - 0 1"),
           "Quiet-promotion test FEN should load");
    genererCaptures();
    int promotionsSilencieuses = 0;
    for (int i = 0; i < moveCount; ++i) {
        if (getFrom(moveList[i]) == 48 && getTo(moveList[i]) == 56 &&
            getCapture(moveList[i]) == VIDE_P && getPromo(moveList[i]) != VIDE_P) {
            ++promotionsSilencieuses;
        }
    }
    expect(promotionsSilencieuses == 4,
           "Quiescence move generation must include all four quiet promotions");

    // Mate takes precedence over a 50-move draw claim: the move that checkmates
    // ends the game immediately. The position is black checkmated at q-search.
    expect(SetFEN("7k/6Q1/7K/8/8/8/8/8 b - - 100 1"),
           "Fifty-move checkmate FEN should load");
    tempsLimiteMs = 10000;
    demarrerChrono();
    noeudsComptes = 0;
    expect(quiescence(-INFINI, INFINI) == -MAT,
           "Checkmate must not be replaced by a 50-move draw score");

    // A transposition-table result must not cross a different halfmove clock.
    // With 99 halfmoves, every quiet rook move reaches a 50-move draw at depth 1.
    expect(SetFEN("6k1/8/8/8/8/8/7R/K7 w - - 0 1"),
           "TT halfmove-clock baseline FEN should load");
    demarrerChrono();
    noeudsComptes = 0;
    const int scoreSansCompteur = negamax(1, -INFINI, INFINI, 0);
    expect(scoreSansCompteur > 0,
           "Rook-versus-king baseline should evaluate as a non-draw at depth 1");
    expect(SetFEN("6k1/8/8/8/8/8/7R/K7 w - - 99 1"),
           "TT halfmove-clock draw FEN should load");
    demarrerChrono();
    noeudsComptes = 0;
    const int scoreAvecCompteur = negamax(1, -INFINI, INFINI, 0);
    expect(scoreAvecCompteur == 0,
           "TT lookup must not reuse a score from a different 50-move clock");

    // Hash-size configuration uses a safe power-of-two active table and clearing
    // the cache does not alter the board state.
    InitialiserJeu();
    const std::string fenAvantHash = currentFen();
    SetTailleHashMB(1);
    expect(GetTailleHashMB() >= 1 && GetTailleHashMB() <= GetTailleHashMaximumMB(),
           "Hash size must remain inside the supported native range");
    ViderTableTransposition();
    expect(currentFen() == fenAvantHash,
           "Clearing the transposition table must not alter the board state");

    // A position-only reset is used by UCI position startpos and keeps the
    // position canonical without needing a full engine reinitialisation.
    expect(playUci("e2e4"), "e2e4 must be legal before position reset");
    ReinitialiserPosition();
    expect(currentFen() == initialFen,
           "ReinitialiserPosition must restore the canonical initial position");

    // Native cancellation is observed at the next search node instead of waiting
    // for the periodic wall-clock check.
    InitialiserJeu();
    PreparerRecherche();
    demarrerChrono();
    StopSearch();
    tempsEcoule = false;
    expect(negamax(2, -INFINI, INFINI, 0) == -INFINI && tempsEcoule,
           "StopSearch must interrupt Negamax immediately at a node boundary");
    stopRecherche.store(false);

    // Polling live progress from a controller thread is safe: the snapshot is
    // protected independently from the mutable board/search state.  This mirrors
    // the WPF DispatcherTimer while a native worker searches.
    InitialiserJeu();
    SetTempsLimite(180);
    PreparerRecherche();
    std::atomic_bool analyseTerminee{ false };
    std::thread travailAnalyse([&]() {
        chercherMeilleurCoup(10);
        analyseTerminee.store(true);
    });
    bool progressionObservee = false;
    while (!analyseTerminee.load()) {
        int courant = 0, termine = 0, score = 0, actif = 0;
        unsigned long long noeuds = 0;
        long long temps = 0;
        char meilleur[16]{};
        char pv[1024]{};
        GetSearchProgress(&courant, &termine, &score, &noeuds, &temps,
            meilleur, static_cast<int>(sizeof(meilleur)), pv,
            static_cast<int>(sizeof(pv)), &actif);
        progressionObservee = progressionObservee || actif == 1 || noeuds > 0;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    travailAnalyse.join();
    expect(progressionObservee,
           "Live progress polling must observe telemetry while a background search runs");
    expect(!std::string(GetPVUCI()).empty(),
           "Live progress search must finish with a stable UCI principal variation");

    // Strict opening variety: only moves inside the configured centipawn gap
    // may be selected, and even then the best move remains preferred.  These
    // direct root-score tests avoid relying on an accidental opening position.
    InitialiserJeu();
    SetOpeningRandomnessEnabled(true);
    SetOpeningRandomnessPlies(12);
    SetOpeningRandomnessMarginCp(8);
    SetOpeningRandomnessMaxAlternatives(3);

    const int bestSyntheticMove = encoderMove(12, 28, PION, VIDE_P);
    const int nearSyntheticMove = encoderMove(11, 27, PION, VIDE_P);
    const int farSyntheticMove = encoderMove(10, 26, PION, VIDE_P);
    const std::vector<ScoreCoupRacine> strictScores = {
        { bestSyntheticMove, 100 },
        { nearSyntheticMove, 93 },
        { farSyntheticMove, 91 }
    };

    int selectedScore = 0;
    SetOpeningRandomnessAlternativeChancePercent(100);
    SetRandomSeed(0x13579BDFULL);
    const int strictSelection = choisirAlternativeOuverture(
        bestSyntheticMove, 100, strictScores, selectedScore);
    expect(strictSelection == nearSyntheticMove && selectedScore == 93,
           "Strict variety may choose only an alternative inside the 8 cp margin");

    SetOpeningRandomnessAlternativeChancePercent(0);
    selectedScore = 0;
    expect(choisirAlternativeOuverture(bestSyntheticMove, 100, strictScores, selectedScore)
               == bestSyntheticMove && selectedScore == 100,
           "A zero alternative chance must always preserve the best root move");

    const std::vector<ScoreCoupRacine> mateScores = {
        { bestSyntheticMove, MAT - 4 },
        { nearSyntheticMove, MAT - 6 }
    };
    SetOpeningRandomnessAlternativeChancePercent(100);
    selectedScore = 0;
    expect(choisirAlternativeOuverture(bestSyntheticMove, MAT - 4, mateScores, selectedScore)
               == bestSyntheticMove,
           "Opening variety must never randomize mate scores");

    SetOpeningRandomnessMarginCp(8);
    SetOpeningRandomnessAlternativeChancePercent(20);
    SetRandomSeed(0x12345678ULL);
    InitialiserJeu();
    JouerCoupIA(1);
    const std::string seededOpeningA = currentFen();
    expect(TailleHistorique() == 1,
           "Strict opening variety must still commit exactly one legal move");

    SetRandomSeed(0x12345678ULL);
    InitialiserJeu();
    JouerCoupIA(1);
    expect(currentFen() == seededOpeningA,
           "The same opening-randomness seed must reproduce the same move");

    // Benchmark mode disables both sources of opening variation.
    SetUseOpeningBook(false);
    SetOpeningRandomnessEnabled(false);
    expect(!GetUseOpeningBook() && !GetOpeningRandomnessEnabled(),
           "Benchmark controls must be able to disable book and variety");
    SetUseOpeningBook(true);
    SetOpeningRandomnessEnabled(false);

    // Standard move-generator regressions.
    expectPerft(initialFen.c_str(), 4, 197281ULL, "Initial-position perft d4");
    expectPerft("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
                3, 97862ULL, "Position 2 perft d3");
    expectPerft("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
                3, 2812ULL, "Position 3 perft d3");
    expectPerft("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
                3, 9467ULL, "Position 4 perft d3");
    expectPerft("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
                3, 62379ULL, "Position 5 perft d3");

    if (failures == 0) {
        std::cout << "All chess-core correctness tests passed.\n";
        return EXIT_SUCCESS;
    }

    std::cerr << failures << " chess-core correctness test(s) failed.\n";
    return EXIT_FAILURE;
}
