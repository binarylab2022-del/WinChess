#include "pch.h"

#include <iostream>
#include <ctime>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <cstdlib>
#include <cmath>
#ifdef _MSC_VER
#include <intrin.h>
#endif
#include <algorithm>
#include <chrono>
#include <vector>
#include <string>
#include <sstream>
#include <limits>
#include <cstring>
#include <atomic>
#include <cstdint>
#include <random>
#include <unordered_set>
#include <mutex>
using namespace std;
typedef unsigned long long U64;

int bitScan(U64 bb);
int popcount(U64 bb);
U64 attaquesTour(int casee, U64 occupe);
U64 attaquesFou(int casee, U64 occupe);

// Forward declarations used by the thread-safe live-analysis snapshot.
string coupVersUCI(int coup);
string construirePVUCI(int profondeur);

// Allows the core and its regression tests to be compiled outside MSVC as well.
#ifndef _MSC_VER
#define __declspec(x)
#endif

U64 MASQUE_TOUR[64];
U64 MASQUE_FOU[64];
// Fixed leaper attacks are precomputed once.  They remove repeated shift-and-mask
// work from king-safety tests and make legal-move generation cheaper.
U64 ATTAQUES_CAVALIER[64];
U64 ATTAQUES_ROI[64];
const U64 MAGIC_TOUR[64] = {
    0x8a80104000800020ULL, 0x140002000100040ULL,
    0x2801880a0017001ULL,  0x100081001000420ULL,
    0x200020010080420ULL,  0x3001c0002010008ULL,
    0x8480008002000100ULL, 0x2080088004402900ULL,
    0x800098204000ULL,     0x2024401000200040ULL,
    0x100802000801000ULL,  0x120800800801000ULL,
    0x208808088000400ULL,  0x2802200800400ULL,
    0x2200800100020080ULL, 0x801000060821100ULL,
    0x80044006422000ULL,   0x100808020004000ULL,
    0x12108a0010204200ULL, 0x140848010000802ULL,
    0x481828014002800ULL,  0x8094004002004100ULL,
    0x4010040010010802ULL, 0x20008806104ULL,
    0x100400080208000ULL,  0x2040002120081000ULL,
    0x21200680100081ULL,   0x20100080080080ULL,
    0x2000a00200410ULL,    0x20080800400ULL,
    0x80088400100102ULL,   0x80004600042881ULL,
    0x4040008040800020ULL, 0x440003000200801ULL,
    0x4200011004500ULL,    0x188020010100100ULL,
    0x14800401802800ULL,   0x2080040080800200ULL,
    0x124080204001001ULL,  0x200046502000484ULL,
    0x480400080088020ULL,  0x1000422010034000ULL,
    0x30200100110040ULL,   0x100021010009ULL,
    0x2002080100110004ULL, 0x202008004008002ULL,
    0x20020004010100ULL,   0x2048440040820001ULL,
    0x101002200408200ULL,  0x40802000401080ULL,
    0x4008142004410100ULL, 0x2060820c0120200ULL,
    0x1001004080100ULL,    0x20c020080040080ULL,
    0x2935610830022400ULL, 0x44440041009200ULL,
    0x280001040802101ULL,  0x2100190040002085ULL,
    0x80c0084100102001ULL, 0x4024081001000421ULL,
    0x20030a0244872ULL,    0x12001008414402ULL,
    0x2006104900a0804ULL,  0x1004081002402ULL
};

const U64 MAGIC_FOU[64] = {
    0x40040844404084ULL,   0x2004208a004208ULL,
    0x10190041080202ULL,   0x108060845042010ULL,
    0x581104180800210ULL,  0x2112080446200010ULL,
    0x1080820820060210ULL, 0x3c0808410220200ULL,
    0x4050404440404ULL,    0x21001420088ULL,
    0x24d0080801082102ULL, 0x1020a0a020400ULL,
    0x40308200402ULL,      0x4011002100800ULL,
    0x401484104104005ULL,  0x801010402020200ULL,
    0x400210c3880100ULL,   0x404022024108200ULL,
    0x810018200204102ULL,  0x4002801a02003ULL,
    0x85040820080400ULL,   0x810102c808880400ULL,
    0xe900410884800ULL,    0x8002020480840102ULL,
    0x220200865090201ULL,  0x2010100a02021202ULL,
    0x152048408022401ULL,  0x20080002081110ULL,
    0x4001001021004000ULL, 0x800040400a011002ULL,
    0xe4004081011002ULL,   0x1c004001012080ULL,
    0x8004200962a00220ULL, 0x8422100208500202ULL,
    0x2000402200300c08ULL, 0x8646020080080080ULL,
    0x80020a0200100808ULL, 0x2010004880111000ULL,
    0x623000a080011400ULL, 0x42008c0340209202ULL,
    0x209188240001000ULL,  0x400408a884001800ULL,
    0x110400a6080400ULL,   0x1840060a44020800ULL,
    0x90080104000041ULL,   0x201011000808101ULL,
    0x1a2208080504f080ULL, 0x8012020600211212ULL,
    0x500861011240000ULL,  0x180806108200800ULL,
    0x4000020e01040044ULL, 0x300000261044000aULL,
    0x802241102020002ULL,  0x20906061210001ULL,
    0x5a84841004010310ULL, 0x4010801011c04ULL,
    0xa010109502200ULL,    0x4a02012000ULL,
    0x500201010098b028ULL, 0x8040002811040900ULL,
    0x28000010020204ULL,   0x6000020202d0240ULL,
    0x8918844842082200ULL, 0x4010011029020020ULL
};
int SHIFT_TOUR[64];
int SHIFT_FOU[64];
U64 TABLE_TOUR[64][4096];
U64 TABLE_FOU[64][512];

enum Pieces {
    VIDE_P = 0,
    PION, TOUR, CAVALIER, FOU, DAME, ROI
};

// The move generator keeps one bitboard per colour/piece pair because that is
// the fastest representation for attack generation. These types establish a
// single explicit representation boundary for API/UI consumers and avoid
// spreading the legacy 1..12 piece-code convention throughout the application.
enum Couleur : int {
    BLANC = 0,
    NOIR = 1,
    NB_COULEURS = 2
};

enum CodePiecePlateau : std::uint8_t {
    CASE_VIDE = 0,
    PION_BLANC = 1, TOUR_BLANC = 2, CAVALIER_BLANC = 3,
    FOU_BLANC = 4, DAME_BLANC = 5, ROI_BLANC = 6,
    PION_NOIR = 7, TOUR_NOIR = 8, CAVALIER_NOIR = 9,
    FOU_NOIR = 10, DAME_NOIR = 11, ROI_NOIR = 12
};

constexpr std::uint8_t codePiecePlateau(Couleur couleur, int piece) {
    return piece == VIDE_P
        ? static_cast<std::uint8_t>(CASE_VIDE)
        : static_cast<std::uint8_t>(piece + (couleur == NOIR ? 6 : 0));
}

struct RepresentationPlateau {
    U64 pieces[NB_COULEURS][ROI + 1]{};
    U64 parCouleur[NB_COULEURS]{};
    U64 occupe = 0;

    std::uint8_t codeCase(int casee) const {
        if (casee < 0 || casee >= 64) return CASE_VIDE;
        const U64 bit = 1ULL << casee;
        for (int couleur = BLANC; couleur < NB_COULEURS; ++couleur) {
            if ((parCouleur[couleur] & bit) == 0) continue;
            for (int piece = PION; piece <= ROI; ++piece) {
                if (pieces[couleur][piece] & bit)
                    return codePiecePlateau(static_cast<Couleur>(couleur), piece);
            }
        }
        return CASE_VIDE;
    }
};

int encoderMove(int from, int to, int piece, int capture, int promo = VIDE_P) {
    return from | (to << 6) | (piece << 12) | (capture << 16) | (promo << 20);
}
vector<string> historiquePGN;
vector<string> historiquePositions;
// Full hash history is maintained for both committed game moves and temporary
// search moves. It lets the search recognise threefold repetition without
// corrupting the user-visible PGN history.
vector<U64> historiqueHashes;
int compteurCinquante = 0;
int numeroCoupComplet = 1;
int getFrom(int move) { return move & 63; }
int getTo(int move) { return (move >> 6) & 63; }
int getPiece(int move) { return (move >> 12) & 15; }
int getCapture(int move) { return (move >> 16) & 15; }
int getPromo(int move) { return (move >> 20) & 15; }
bool whiteTurn = true;
bool useTT = true;
bool useMoveOrdering = true;
bool roiBlancBouge = false;
bool roiNoirBouge = false;
bool tourBlancGaucheBouge = false;
bool tourBlancDroiteBouge = false;
bool tourNoirGaucheBouge = false;
bool tourNoirDroiteBouge = false;
int caseEnPassant = -1;
int dernierFrom = -1;
int dernierTo = -1;
U64 noeudsComptes = 0;
const int MAX_MOVES = 512;
int moveList[MAX_MOVES];
int moveCount = 0;
int tempsLimiteMs = 2000;  
std::chrono::steady_clock::time_point tempsDebut;
bool tempsEcoule = false;
std::atomic_bool stopRecherche{ false };
int derniereProfondeurTerminee = 0;
int dernierScoreRecherche = 0;
long long dernierTempsRechercheMs = 0;

// Opening variety is deliberately isolated from the deterministic search API.
// Analysis / UCI requests keep returning the objectively best move, while
// JouerCoupIA() may choose a near-best move during the opening.  This makes
// casual games less repetitive without making benchmarks non-reproducible.
std::mt19937_64 generateurAleatoire;
U64 graineAleatoire = 0;
bool aleaInitialise = false;
bool utiliserLivreOuverture = true;

// Strength-preserving opening variety.  It is deliberately opt-in and the
// default tolerance is only eight centipawns: alternatives are allowed only
// when the completed root search considers them essentially equivalent.
bool aleaOuvertureActive = false;
int aleaOuvertureDemiCoups = 12;
int aleaOuvertureMargeCp = 8;
int aleaOuvertureMaxAlternatives = 3; // Best move + up to two alternatives.
int aleaOuvertureChanceAlternativePourcent = 20;

void initialiserGenerateurAleatoire(U64 graine = 0) {
    if (graine == 0) {
        const U64 horloge = static_cast<U64>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count());
        const U64 entropy = static_cast<U64>(std::random_device{}());
        graine = horloge ^ (entropy << 1) ^ 0x9E3779B97F4A7C15ULL;
    }
    graineAleatoire = graine;
    generateurAleatoire.seed(graineAleatoire);
    aleaInitialise = true;
}

bool dansFenetreAleaOuverture() {
    return aleaOuvertureActive &&
        static_cast<int>(historiquePGN.size()) < aleaOuvertureDemiCoups;
}
// Search cancellation must not be cleared after a controller has already sent
// StopSearch().  Controllers therefore call preparerRecherche() synchronously
// before launching a worker; demarrerChrono() only starts the clock.
void preparerRecherche() {
    stopRecherche.store(false, std::memory_order_release);
    tempsEcoule = false;
}

void demarrerChrono() {
    tempsDebut = std::chrono::steady_clock::now();
    tempsEcoule = false;
}

bool verifierTemps() {
    if (stopRecherche.load(std::memory_order_acquire)) {
        tempsEcoule = true;
        return true;
    }

    const auto maintenant = std::chrono::steady_clock::now();
    const long long ecoule = std::chrono::duration_cast<std::chrono::milliseconds>
        (maintenant - tempsDebut).count();
    if (ecoule >= tempsLimiteMs) {
        tempsEcoule = true;
        return true;
    }
    return false;
}

long long tempsRechercheEcouleMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - tempsDebut).count();
}

// -----------------------------------------------------------------------------
// Live search progress
// -----------------------------------------------------------------------------
// The board/search state remains deliberately single-threaded. The GUI may only
// read this independent snapshot while a worker is searching; it never reads
// mutable board or transposition-table state concurrently with the search.
struct RechercheProgression {
    int profondeurEnCours = 0;
    int profondeurTerminee = 0;
    int score = 0;
    U64 noeuds = 0;
    long long tempsMs = 0;
    bool active = false;
    int meilleurCoup = 0;
    string pvUci;
};

std::mutex mutexProgressionRecherche;
RechercheProgression progressionRecherche;

void reinitialiserProgressionRecherche() {
    std::lock_guard<std::mutex> verrou(mutexProgressionRecherche);
    progressionRecherche = RechercheProgression{};
    progressionRecherche.active = true;
}

void viderProgressionRecherche() {
    std::lock_guard<std::mutex> verrou(mutexProgressionRecherche);
    progressionRecherche = RechercheProgression{};
}

void publierProfondeurRecherche(int profondeur) {
    std::lock_guard<std::mutex> verrou(mutexProgressionRecherche);
    progressionRecherche.active = true;
    progressionRecherche.profondeurEnCours = profondeur;
    progressionRecherche.noeuds = noeudsComptes;
    progressionRecherche.tempsMs = tempsRechercheEcouleMs();
}

void publierNoeudsRecherche() {
    std::lock_guard<std::mutex> verrou(mutexProgressionRecherche);
    if (!progressionRecherche.active) return;
    progressionRecherche.noeuds = noeudsComptes;
    progressionRecherche.tempsMs = tempsRechercheEcouleMs();
}

void publierIterationRecherche(int profondeur, int score, int meilleurCoup, const string& pvUci) {
    std::lock_guard<std::mutex> verrou(mutexProgressionRecherche);
    progressionRecherche.active = true;
    progressionRecherche.profondeurEnCours = profondeur;
    progressionRecherche.profondeurTerminee = profondeur;
    progressionRecherche.score = score;
    progressionRecherche.meilleurCoup = meilleurCoup;
    progressionRecherche.pvUci = pvUci;
    progressionRecherche.noeuds = noeudsComptes;
    progressionRecherche.tempsMs = tempsRechercheEcouleMs();
}

void terminerProgressionRecherche() {
    std::lock_guard<std::mutex> verrou(mutexProgressionRecherche);
    progressionRecherche.active = false;
    progressionRecherche.profondeurEnCours = progressionRecherche.profondeurTerminee;
    progressionRecherche.noeuds = noeudsComptes;
    progressionRecherche.tempsMs = tempsRechercheEcouleMs();
}

void copierTexteProgression(const string& source, char* destination, int taille) {
    if (destination == nullptr || taille <= 0) return;
    const size_t capacite = static_cast<size_t>(taille - 1);
    const size_t longueur = (std::min)(capacite, source.size());
    if (longueur > 0)
        memcpy(destination, source.data(), longueur);
    destination[longueur] = '\0';
}
// ===== ZOBRIST HASHING =====
U64 ZOBRIST_PIECES[2][7][64];
U64 ZOBRIST_TOUR_BLANC;
U64 ZOBRIST_ENPASSANT[8];
U64 ZOBRIST_ROQUE[4];
U64 zobristActuel = 0;
U64 calculerZobrist();
#define TT_SIZE (1 << 22)  
#define TT_EXACT 0
#define TT_ALPHA 1
#define TT_BETA  2
struct TTEntry {
    U64 cle;
    int profondeur;
    int score;
    int type;
    int meilleurCoup;
    int demiCoups; // The fifty-move clock affects the game-theoretic value.
    std::uint16_t generation;
    std::uint16_t reserve;
};
TTEntry transpositionTable[TT_SIZE];
std::uint16_t generationTT = 1;

// Search controls are independently switchable for tests and UCI diagnostics.
// They default to enabled in normal play.
bool usePVS = true;
bool useLMR = true;
bool useAspirationWindows = true;

// Lightweight telemetry helps compare search changes without exposing mutable
// internals to the GUI.
U64 ttSondages = 0;
U64 ttTouches = 0;
U64 ttCoupures = 0;
U64 pvsRecherches = 0;
U64 lmrReductions = 0;
U64 aspirationRelances = 0;

// The table is allocated once at its maximum supported size.  The active mask
// makes the UCI Hash option meaningful without reallocating memory while a
// search may be in progress.  A smaller setting uses a power-of-two prefix of
// the backing array, preserving the fast key-and-mask index operation.
int masqueTTActif = TT_SIZE - 1;
int tailleHashActiveMB = 0;

void viderTableTransposition() {
    memset(transpositionTable, 0, sizeof(transpositionTable));
}

int tailleHashMaximumMB() {
    return (std::max)(1, static_cast<int>((sizeof(transpositionTable)) / (1024ULL * 1024ULL)));
}

void configurerTailleHashMB(int megabytes) {
    const int maximum = tailleHashMaximumMB();
    const int demande = std::clamp(megabytes, 1, maximum);
    const size_t cible = (std::min)(
        static_cast<size_t>(TT_SIZE),
        (std::max<size_t>)(1, (static_cast<size_t>(demande) * 1024ULL * 1024ULL) / sizeof(TTEntry)));

    size_t entrees = 1;
    while ((entrees << 1) <= cible && (entrees << 1) <= static_cast<size_t>(TT_SIZE)) {
        entrees <<= 1;
    }

    masqueTTActif = static_cast<int>(entrees - 1);
    tailleHashActiveMB = (std::max)(1, static_cast<int>((entrees * sizeof(TTEntry)) / (1024ULL * 1024ULL)));
    viderTableTransposition();
}

void nouvelleGenerationTT() {
    ++generationTT;
    // Generation zero is treated as "very old" after a full clear.  Skip it
    // so wrap-around remains harmless for the depth-and-age replacement rule.
    if (generationTT == 0) generationTT = 1;
}

int ageTT(const TTEntry& entree) {
    return static_cast<std::uint16_t>(generationTT - entree.generation);
}

bool remplacerEntreeTT(const TTEntry& actuelle, U64 cle, int profondeur, int demiCoups, int type) {
    if (actuelle.cle == 0) return true;
    if (actuelle.cle == cle && actuelle.demiCoups == demiCoups) {
        // Preserve a deeper exact bound unless the new result is at least as
        // informative.  A fresh exact result at nearby depth is still useful.
        return profondeur >= actuelle.profondeur ||
            (type == TT_EXACT && profondeur + 1 >= actuelle.profondeur);
    }

    // Keep expensive current-search analysis.  Older entries gradually lose
    // their protection, allowing the table to adapt across root searches.
    const int protection = (std::max)(0, actuelle.profondeur - (std::min)(ageTT(actuelle), 8));
    return profondeur >= protection;
}

void enregistrerTT(U64 cle, int profondeur, int score, int type, int meilleurCoup, int demiCoups) {
    if (!useTT) return;

    const int index = static_cast<int>(cle & masqueTTActif);
    TTEntry& entree = transpositionTable[index];
    if (!remplacerEntreeTT(entree, cle, profondeur, demiCoups, type)) return;

    entree = { cle, profondeur, score, type, meilleurCoup, demiCoups, generationTT, 0 };
}

void reinitialiserStatistiquesRecherche() {
    ttSondages = 0;
    ttTouches = 0;
    ttCoupures = 0;
    pvsRecherches = 0;
    lmrReductions = 0;
    aspirationRelances = 0;
}

void reinitialiserListeMoves() {
    moveCount = 0;
}
void ajouterMove(int move) {
    moveList[moveCount++] = move;
}
// Bitboards des pièces blanches
U64 PB, TB, CB, FB, DB, RB;
// Bitboards des pièces noires
U64 PN, TN, CN, FN, DN, RN;

const U64 COL_A = 0x0101010101010101ULL;
const U64 COL_H = 0x8080808080808080ULL;
const U64 LIGNE_2 = 0x000000000000FF00ULL;
const U64 LIGNE_7 = 0x00FF000000000000ULL;
const U64 COL_AB = 0x0303030303030303ULL;
const U64 COL_GH = 0xC0C0C0C0C0C0C0C0ULL;

U64 ajouterBit(U64 b, int casee) { return b | (1ULL << casee); }
U64 PIECES_BLANCHES() { return PB | TB | CB | FB | DB | RB; }
U64 PIECES_NOIRES() { return PN | TN | CN | FN | DN | RN; }

// Build a compact, read-only view of the active bitboards. Search code keeps
// using the direct bitboards, while API/UI code reads through this stable
// value object. Exported snapshots cannot mutate the engine position.
RepresentationPlateau representationPlateau() {
    RepresentationPlateau vue{};
    vue.pieces[BLANC][PION] = PB;     vue.pieces[BLANC][TOUR] = TB;
    vue.pieces[BLANC][CAVALIER] = CB; vue.pieces[BLANC][FOU] = FB;
    vue.pieces[BLANC][DAME] = DB;     vue.pieces[BLANC][ROI] = RB;
    vue.pieces[NOIR][PION] = PN;      vue.pieces[NOIR][TOUR] = TN;
    vue.pieces[NOIR][CAVALIER] = CN;  vue.pieces[NOIR][FOU] = FN;
    vue.pieces[NOIR][DAME] = DN;      vue.pieces[NOIR][ROI] = RN;
    vue.parCouleur[BLANC] = PIECES_BLANCHES();
    vue.parCouleur[NOIR] = PIECES_NOIRES();
    vue.occupe = vue.parCouleur[BLANC] | vue.parCouleur[NOIR];
    return vue;
}

bool representationPlateauValide() {
    const RepresentationPlateau vue = representationPlateau();
    if (vue.parCouleur[BLANC] & vue.parCouleur[NOIR]) return false;
    if (popcount(vue.pieces[BLANC][ROI]) != 1 || popcount(vue.pieces[NOIR][ROI]) != 1)
        return false;

    for (int couleur = BLANC; couleur < NB_COULEURS; ++couleur) {
        U64 reunion = 0;
        for (int piece = PION; piece <= ROI; ++piece) {
            const U64 bb = vue.pieces[couleur][piece];
            if (reunion & bb) return false;
            reunion |= bb;
        }
        if (reunion != vue.parCouleur[couleur]) return false;
    }
    return vue.occupe == (PIECES_BLANCHES() | PIECES_NOIRES());
}

// Castling is a right of the position. The corresponding king and rook must also
// still occupy their original squares before a castle can be generated or exported.
bool droitRoqueBlancPetit() {
    return !roiBlancBouge && !tourBlancDroiteBouge &&
        (RB & (1ULL << 4)) && (TB & (1ULL << 7));
}
bool droitRoqueBlancGrand() {
    return !roiBlancBouge && !tourBlancGaucheBouge &&
        (RB & (1ULL << 4)) && (TB & (1ULL << 0));
}
bool droitRoqueNoirPetit() {
    return !roiNoirBouge && !tourNoirDroiteBouge &&
        (RN & (1ULL << 60)) && (TN & (1ULL << 63));
}
bool droitRoqueNoirGrand() {
    return !roiNoirBouge && !tourNoirGaucheBouge &&
        (RN & (1ULL << 60)) && (TN & (1ULL << 56));
}

void retirerDroitsRoqueSurCapture(int square) {
    // Capturing a rook on its original square removes that side's right even
    // though the rook itself never made a move.
    if (square == 0)  tourBlancGaucheBouge = true;
    if (square == 7)  tourBlancDroiteBouge = true;
    if (square == 56) tourNoirGaucheBouge = true;
    if (square == 63) tourNoirDroiteBouge = true;
}
U64 OCCUPE() { return PIECES_BLANCHES() | PIECES_NOIRES(); }
U64 VIDE() { return ~OCCUPE(); }
bool caseVide(int casee) {
    return (OCCUPE() & (1ULL << casee)) == 0;
}
bool caseAttaquee(int casee, bool parBlanc) {
    if (casee < 0 || casee >= 64) return false;

    const U64 caseBB = (1ULL << casee);
    if (parBlanc) {
        const U64 attaquesPions = ((caseBB >> 7) & ~COL_A) | ((caseBB >> 9) & ~COL_H);
        if (attaquesPions & PB) return true;
    }
    else {
        const U64 attaquesPions = ((caseBB << 7) & ~COL_H) | ((caseBB << 9) & ~COL_A);
        if (attaquesPions & PN) return true;
    }

    if (ATTAQUES_CAVALIER[casee] & (parBlanc ? CB : CN)) return true;
    if (ATTAQUES_ROI[casee] & (parBlanc ? RB : RN)) return true;

    // Reverse sliding attacks from the target square are identical to attacks
    // from a potential bishop/rook/queen toward the target.  Reusing the magic
    // tables avoids four ray scans at every king-safety and legality test.
    const U64 occupe = OCCUPE();
    if (attaquesFou(casee, occupe) & (parBlanc ? (FB | DB) : (FN | DN))) return true;
    if (attaquesTour(casee, occupe) & (parBlanc ? (TB | DB) : (TN | DN))) return true;

    return false;
}

U64 calculerMasqueTour(int casee) {
    U64 masque = 0;
    int rang = casee / 8;
    int col = casee % 8;
    for (int r = rang + 1; r <= 6; r++)
        masque |= (1ULL << (r * 8 + col));
    for (int r = rang - 1; r >= 1; r--)
        masque |= (1ULL << (r * 8 + col));
    for (int c = col + 1; c <= 6; c++)
        masque |= (1ULL << (rang * 8 + c));
    for (int c = col - 1; c >= 1; c--)
        masque |= (1ULL << (rang * 8 + c));

    return masque;
}
U64 calculerMasqueFou(int casee) {
    U64 masque = 0;
    int rang = casee / 8;
    int col = casee % 8;
    for (int r = rang + 1, c = col + 1; r <= 6 && c <= 6; r++, c++)
        masque |= (1ULL << (r * 8 + c));
    for (int r = rang + 1, c = col - 1; r <= 6 && c >= 1; r++, c--)
        masque |= (1ULL << (r * 8 + c));
    for (int r = rang - 1, c = col + 1; r >= 1 && c <= 6; r--, c++)
        masque |= (1ULL << (r * 8 + c));
    for (int r = rang - 1, c = col - 1; r >= 1 && c >= 1; r--, c--)
        masque |= (1ULL << (r * 8 + c));

    return masque;
}
U64 attaquesTourLentes(int casee, U64 blockers) {
    U64 attaques = 0;
    int rang = casee / 8;
    int col = casee % 8;

    for (int r = rang + 1; r <= 7; r++) {
        attaques |= (1ULL << (r * 8 + col));
        if (blockers & (1ULL << (r * 8 + col))) break;
    }
    for (int r = rang - 1; r >= 0; r--) {
        attaques |= (1ULL << (r * 8 + col));
        if (blockers & (1ULL << (r * 8 + col))) break;
    }
    for (int c = col + 1; c <= 7; c++) {
        attaques |= (1ULL << (rang * 8 + c));
        if (blockers & (1ULL << (rang * 8 + c))) break;
    }
    for (int c = col - 1; c >= 0; c--) {
        attaques |= (1ULL << (rang * 8 + c));
        if (blockers & (1ULL << (rang * 8 + c))) break;
    }
    return attaques;
}
U64 calculerAttaquesCavalier(int casee) {
    const U64 caseBB = 1ULL << casee;
    U64 attaques = 0;
    attaques |= (caseBB << 17) & ~COL_A;
    attaques |= (caseBB << 15) & ~COL_H;
    attaques |= (caseBB << 10) & ~COL_AB;
    attaques |= (caseBB << 6) & ~COL_GH;
    attaques |= (caseBB >> 17) & ~COL_H;
    attaques |= (caseBB >> 15) & ~COL_A;
    attaques |= (caseBB >> 10) & ~COL_GH;
    attaques |= (caseBB >> 6) & ~COL_AB;
    return attaques;
}

U64 calculerAttaquesRoi(int casee) {
    const U64 caseBB = 1ULL << casee;
    U64 attaques = 0;
    attaques |= (caseBB << 8);
    attaques |= (caseBB >> 8);
    attaques |= (caseBB << 1) & ~COL_A;
    attaques |= (caseBB >> 1) & ~COL_H;
    attaques |= (caseBB << 9) & ~COL_A;
    attaques |= (caseBB << 7) & ~COL_H;
    attaques |= (caseBB >> 7) & ~COL_A;
    attaques |= (caseBB >> 9) & ~COL_H;
    return attaques;
}

U64 attaquesFouLentes(int casee, U64 blockers) {
    U64 attaques = 0;
    int rang = casee / 8;
    int col = casee % 8;

    for (int r = rang + 1, c = col + 1; r <= 7 && c <= 7; r++, c++) {
        attaques |= (1ULL << (r * 8 + c));
        if (blockers & (1ULL << (r * 8 + c))) break;
    }
    for (int r = rang + 1, c = col - 1; r <= 7 && c >= 0; r++, c--) {
        attaques |= (1ULL << (r * 8 + c));
        if (blockers & (1ULL << (r * 8 + c))) break;
    }
    for (int r = rang - 1, c = col + 1; r >= 0 && c <= 7; r--, c++) {
        attaques |= (1ULL << (r * 8 + c));
        if (blockers & (1ULL << (r * 8 + c))) break;
    }
    for (int r = rang - 1, c = col - 1; r >= 0 && c >= 0; r--, c--) {
        attaques |= (1ULL << (r * 8 + c));
        if (blockers & (1ULL << (r * 8 + c))) break;
    }
    return attaques;
}

void initialiserMagicBitboards() {
    for (int casee = 0; casee < 64; casee++) {
        ATTAQUES_CAVALIER[casee] = calculerAttaquesCavalier(casee);
        ATTAQUES_ROI[casee] = calculerAttaquesRoi(casee);
        MASQUE_TOUR[casee] = calculerMasqueTour(casee);
        SHIFT_TOUR[casee] = 64 - (int)popcount(MASQUE_TOUR[casee]);
        U64 subset = 0;
        do {
            int index = (int)((subset * MAGIC_TOUR[casee])
                >> SHIFT_TOUR[casee]);
            TABLE_TOUR[casee][index] = attaquesTourLentes(casee, subset);
            subset = (subset - MASQUE_TOUR[casee]) & MASQUE_TOUR[casee];
        } while (subset != 0);
        MASQUE_FOU[casee] = calculerMasqueFou(casee);
        SHIFT_FOU[casee] = 64 - (int)popcount(MASQUE_FOU[casee]);

        subset = 0;
        do {
            int index = (int)((unsigned long long)(subset * MAGIC_FOU[casee])
                >> SHIFT_FOU[casee]);
            TABLE_FOU[casee][index] = attaquesFouLentes(casee, subset);
            subset = (subset - MASQUE_FOU[casee]) & MASQUE_FOU[casee];
        } while (subset != 0);
    }
}

U64 attaquesTour(int casee, U64 occupe) {
    U64 blockers = occupe & MASQUE_TOUR[casee];
    int index = (int)((unsigned long long)(blockers * MAGIC_TOUR[casee])
        >> SHIFT_TOUR[casee]);
    return TABLE_TOUR[casee][index];
}

U64 attaquesFou(int casee, U64 occupe) {
    U64 blockers = occupe & MASQUE_FOU[casee];
    int index = (int)((unsigned long long)(blockers * MAGIC_FOU[casee])
        >> SHIFT_FOU[casee]);
    return TABLE_FOU[casee][index];
}

U64 attaquesDame(int casee, U64 occupe) {
    return attaquesTour(casee, occupe) | attaquesFou(casee, occupe);
}

void initialiserPlateau() {
    PB = TB = CB = FB = DB = RB = 0;
    PN = TN = CN = FN = DN = RN = 0;
    whiteTurn = true;
    for (int i = 8; i < 16; i++) PB = ajouterBit(PB, i);
    TB = ajouterBit(TB, 0); TB = ajouterBit(TB, 7);
    CB = ajouterBit(CB, 1); CB = ajouterBit(CB, 6);
    FB = ajouterBit(FB, 2); FB = ajouterBit(FB, 5);
    DB = ajouterBit(DB, 3);
    RB = ajouterBit(RB, 4);
    for (int i = 48; i < 56; i++) PN = ajouterBit(PN, i);
    TN = ajouterBit(TN, 56); TN = ajouterBit(TN, 63);
    CN = ajouterBit(CN, 57); CN = ajouterBit(CN, 62);
    FN = ajouterBit(FN, 58); FN = ajouterBit(FN, 61);
    DN = ajouterBit(DN, 59);
    RN = ajouterBit(RN, 60);

    // A new game must reset every rule-related state, not only the pieces.
    roiBlancBouge = roiNoirBouge = false;
    tourBlancGaucheBouge = tourBlancDroiteBouge = false;
    tourNoirGaucheBouge = tourNoirDroiteBouge = false;
    caseEnPassant = -1;
    compteurCinquante = 0;
    numeroCoupComplet = 1;
    dernierFrom = -1;
    dernierTo = -1;
    historiquePGN.clear();
    historiquePositions.clear();
    historiqueHashes.clear();
}


int pieceSurCaseType(int casee) {
    if (PB & (1ULL << casee)) return PION;
    if (TB & (1ULL << casee)) return TOUR;
    if (CB & (1ULL << casee)) return CAVALIER;
    if (FB & (1ULL << casee)) return FOU;
    if (DB & (1ULL << casee)) return DAME;
    if (RB & (1ULL << casee)) return ROI;
    if (PN & (1ULL << casee)) return PION;
    if (TN & (1ULL << casee)) return TOUR;
    if (CN & (1ULL << casee)) return CAVALIER;
    if (FN & (1ULL << casee)) return FOU;
    if (DN & (1ULL << casee)) return DAME;
    if (RN & (1ULL << casee)) return ROI;

    return VIDE_P;
}


int bitScan(U64 bb) {
    if (bb == 0) return -1;
#ifdef _MSC_VER
    unsigned long index;
    _BitScanForward64(&index, bb);
    return static_cast<int>(index);
#else
    return __builtin_ctzll(bb);
#endif
}

int popcount(U64 bb) {
#ifdef _MSC_VER
    return static_cast<int>(__popcnt64(bb));
#else
    return __builtin_popcountll(bb);
#endif
}


// avancer d'une case (pion blanc)
void pionBlancAvance1() {
    U64 pions = PB;
    while (pions) {
        int from = bitScan(pions);
        U64 fromBB = (1ULL << from);
        U64 toBB = (fromBB << 8) & VIDE();
        if (toBB) {
            int to = bitScan(toBB);
            if (to >= 56) {
                ajouterMove(encoderMove(from, to, PION, VIDE_P, DAME));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, TOUR));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, FOU));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, CAVALIER));
            }
            else {
                ajouterMove(encoderMove(from, to, PION, VIDE_P, VIDE_P));
            }
        }
        pions &= pions - 1;
    }
}
// avancer deux cases (pion blanc)
void pionBlancAvance2() {
    U64 pions = PB & LIGNE_2;
    while (pions) {
        int from = bitScan(pions);
        U64 fromBB = (1ULL << from);
        U64 case1 = (fromBB << 8) & VIDE();
        U64 case2 = (case1 << 8) & VIDE();
        if (case2) {
            int to = bitScan(case2);
            int move = encoderMove(from, to, PION, VIDE_P);
            ajouterMove(move);
        }
        pions &= pions - 1;
    }
}
void pionBlancCapture() {
    U64 pions = PB;
    while (pions) {
        int from = bitScan(pions);
        U64 fromBB = (1ULL << from);
        U64 leftCap = (fromBB << 7) & PIECES_NOIRES() & ~COL_H;
        U64 rightCap = (fromBB << 9) & PIECES_NOIRES() & ~COL_A;
        if (leftCap) {
            int to = bitScan(leftCap);
            int capture = pieceSurCaseType(to);
            if (to >= 56) {
                ajouterMove(encoderMove(from, to, PION, capture, DAME));
                ajouterMove(encoderMove(from, to, PION, capture, TOUR));
                ajouterMove(encoderMove(from, to, PION, capture, FOU));
                ajouterMove(encoderMove(from, to, PION, capture, CAVALIER));
            }
            else {
                ajouterMove(encoderMove(from, to, PION, capture, VIDE_P));
            }
        }
        if (rightCap) {
            int to = bitScan(rightCap);
            int capture = pieceSurCaseType(to);
            if (to >= 56) {
                ajouterMove(encoderMove(from, to, PION, capture, DAME));
                ajouterMove(encoderMove(from, to, PION, capture, TOUR));
                ajouterMove(encoderMove(from, to, PION, capture, FOU));
                ajouterMove(encoderMove(from, to, PION, capture, CAVALIER));
            }
            else {
                ajouterMove(encoderMove(from, to, PION, capture, VIDE_P));
            }
        }
        if (caseEnPassant != -1)
        {
            int epCol = caseEnPassant % 8;
            int fromCol = from % 8;

            if ((from + 9 == caseEnPassant) && (epCol - fromCol == 1))
            {
                ajouterMove(encoderMove(from, caseEnPassant, PION, PION));
            }
            if ((from + 7 == caseEnPassant) && (fromCol - epCol == 1))
            {
                ajouterMove(encoderMove(from, caseEnPassant, PION, PION));
            }
        }

        pions &= pions - 1;
    }
}
// avancer d'une case (pion noir)
void pionNoirAvance1() {
    U64 pions = PN;
    while (pions) {
        int from = bitScan(pions);
        U64 fromBB = (1ULL << from);
        U64 toBB = (fromBB >> 8) & VIDE();
        if (toBB) {
            int to = bitScan(toBB);
            if (to <= 7) {
                ajouterMove(encoderMove(from, to, PION, VIDE_P, DAME));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, TOUR));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, FOU));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, CAVALIER));
            }
            else {
                ajouterMove(encoderMove(from, to, PION, VIDE_P, VIDE_P));
            }
        }
        pions &= pions - 1;
    }
}

void pionNoirAvance2() {
    U64 pions = PN & LIGNE_7;
    while (pions) {
        int from = bitScan(pions);
        U64 fromBB = (1ULL << from);
        U64 case1 = (fromBB >> 8) & VIDE();
        U64 case2 = (case1 >> 8) & VIDE();
        if (case2) {
            int to = bitScan(case2);
            int move = encoderMove(from, to, PION, VIDE_P);
            ajouterMove(move);
        }
        pions &= pions - 1;
    }
}
void pionNoirCapture() {
    U64 pions = PN;
    while (pions) {
        int from = bitScan(pions);
        U64 fromBB = (1ULL << from);
        U64 leftCap = (fromBB >> 9) & PIECES_BLANCHES() & ~COL_H;
        U64 rightCap = (fromBB >> 7) & PIECES_BLANCHES() & ~COL_A;
        if (leftCap) {
            int to = bitScan(leftCap);
            int capture = pieceSurCaseType(to);
            if (to <= 7) {
                ajouterMove(encoderMove(from, to, PION, capture, DAME));
                ajouterMove(encoderMove(from, to, PION, capture, TOUR));
                ajouterMove(encoderMove(from, to, PION, capture, FOU));
                ajouterMove(encoderMove(from, to, PION, capture, CAVALIER));
            }
            else {
                ajouterMove(encoderMove(from, to, PION, capture, VIDE_P));
            }
        }
        if (rightCap) {
            int to = bitScan(rightCap);
            int capture = pieceSurCaseType(to);
            if (to <= 7) {
                ajouterMove(encoderMove(from, to, PION, capture, DAME));
                ajouterMove(encoderMove(from, to, PION, capture, TOUR));
                ajouterMove(encoderMove(from, to, PION, capture, FOU));
                ajouterMove(encoderMove(from, to, PION, capture, CAVALIER));
            }
            else {
                ajouterMove(encoderMove(from, to, PION, capture, VIDE_P));
            }
        }
        if (caseEnPassant != -1)
        {
            int epCol = caseEnPassant % 8;
            int fromCol = from % 8;

            if ((from - 9 == caseEnPassant) && (fromCol - epCol == 1))
            {
                ajouterMove(encoderMove(from, caseEnPassant, PION, PION));
            }
            if ((from - 7 == caseEnPassant) && (epCol - fromCol == 1))
            {
                ajouterMove(encoderMove(from, caseEnPassant, PION, PION));
            }
        }
        pions &= pions - 1;
    }
}

void genererCavaliers(U64 cavaliers, bool blancs) {
    while (cavaliers) {
        int from = bitScan(cavaliers);
        U64 fromBB = (1ULL << from);
        U64 coups = 0;
        coups |= (fromBB << 17) & ~COL_A;
        coups |= (fromBB << 15) & ~COL_H;
        coups |= (fromBB << 10) & ~COL_AB;
        coups |= (fromBB << 6) & ~COL_GH;
        coups |= (fromBB >> 17) & ~COL_H;
        coups |= (fromBB >> 15) & ~COL_A;
        coups |= (fromBB >> 10) & ~COL_GH;
        coups |= (fromBB >> 6) & ~COL_AB;
        if (blancs)
            coups &= ~PIECES_BLANCHES();
        else
            coups &= ~PIECES_NOIRES();
        while (coups) {
            int to = bitScan(coups);
            int capture = VIDE_P;
            if (blancs && ((1ULL << to) & PIECES_NOIRES())) capture = pieceSurCaseType(to);
            if (!blancs && ((1ULL << to) & PIECES_BLANCHES())) capture = pieceSurCaseType(to);
            int move = encoderMove(from, to, CAVALIER, capture);
            ajouterMove(move);
            coups &= coups - 1;
        }
        cavaliers &= cavaliers - 1;
    }
}

void genererTours() {
    U64 tours = whiteTurn ? TB : TN;
    U64 amis = whiteTurn ? PIECES_BLANCHES() : PIECES_NOIRES();

    while (tours) {
        int from = bitScan(tours);
        U64 coups = attaquesTour(from, OCCUPE()) & ~amis;
        while (coups) {
            int to = bitScan(coups);
            int capture = pieceSurCaseType(to);
            ajouterMove(encoderMove(from, to, TOUR, capture, VIDE_P));
            coups &= coups - 1;
        }
        tours &= tours - 1;
    }
}

void genererFous() {
    U64 fous = whiteTurn ? FB : FN;
    U64 amis = whiteTurn ? PIECES_BLANCHES() : PIECES_NOIRES();

    while (fous) {
        int from = bitScan(fous);
        U64 coups = attaquesFou(from, OCCUPE()) & ~amis;

        while (coups) {
            int to = bitScan(coups);
            int capture = pieceSurCaseType(to);
            ajouterMove(encoderMove(from, to, FOU, capture, VIDE_P));
            coups &= coups - 1;
        }
        fous &= fous - 1;
    }
}

void genererDames() {
    U64 dames = whiteTurn ? DB : DN;
    U64 amis = whiteTurn ? PIECES_BLANCHES() : PIECES_NOIRES();

    while (dames) {
        int from = bitScan(dames);
        U64 coups = attaquesDame(from, OCCUPE()) & ~amis;

        while (coups) {
            int to = bitScan(coups);
            int capture = pieceSurCaseType(to);
            ajouterMove(encoderMove(from, to, DAME, capture, VIDE_P));
            coups &= coups - 1;
        }
        dames &= dames - 1;
    }
}

void genererRois(U64 rois, bool blancs) {
    while (rois) {
        int from = bitScan(rois);
        U64 fromBB = (1ULL << from);
        U64 coups = 0;
        coups |= (fromBB << 8);
        coups |= (fromBB >> 8);
        coups |= (fromBB << 1) & ~COL_A;
        coups |= (fromBB >> 1) & ~COL_H;
        coups |= (fromBB << 9) & ~COL_A;
        coups |= (fromBB << 7) & ~COL_H;
        coups |= (fromBB >> 7) & ~COL_A;
        coups |= (fromBB >> 9) & ~COL_H;
        if (blancs && from == 4) {
            if (droitRoqueBlancPetit()) {
                if (caseVide(5) && caseVide(6)) {
                    if (!caseAttaquee(4, false) && !caseAttaquee(5, false) && !caseAttaquee(6, false)) {
                        ajouterMove(encoderMove(4, 6, ROI, VIDE_P));
                    }
                }
            }
            if (droitRoqueBlancGrand()) {
                if (caseVide(1) && caseVide(2) && caseVide(3)) {
                    if (!caseAttaquee(4, false) && !caseAttaquee(3, false) && !caseAttaquee(2, false)) {
                        ajouterMove(encoderMove(4, 2, ROI, VIDE_P));
                    }
                }
            }
        }
        if (!blancs && from == 60) {
            if (droitRoqueNoirPetit()) {
                if (caseVide(61) && caseVide(62)) {
                    if (!caseAttaquee(60, true) && !caseAttaquee(61, true) && !caseAttaquee(62, true)) {
                        ajouterMove(encoderMove(60, 62, ROI, VIDE_P));
                    }
                }
            }
            if (droitRoqueNoirGrand()) {
                if (caseVide(57) && caseVide(58) && caseVide(59)) {
                    if (!caseAttaquee(60, true) && !caseAttaquee(59, true) && !caseAttaquee(58, true)) {
                        ajouterMove(encoderMove(60, 58, ROI, VIDE_P));
                    }
                }
            }
        }
        if (blancs) coups &= ~PIECES_BLANCHES();
        else       coups &= ~PIECES_NOIRES();
        while (coups) {
            int to = bitScan(coups);
            int capture = VIDE_P;
            if (blancs && ((1ULL << to) & PIECES_NOIRES()))
                capture = pieceSurCaseType(to);
            if (!blancs && ((1ULL << to) & PIECES_BLANCHES()))
                capture = pieceSurCaseType(to);
            int move = encoderMove(from, to, ROI, capture);
            ajouterMove(move);
            coups &= (coups - 1);
        }
        rois &= (rois - 1);
    }
}

void removePieceAt(U64 bb) {
    PB &= ~bb;
    TB &= ~bb;
    CB &= ~bb;
    FB &= ~bb;
    DB &= ~bb;
    RB &= ~bb;
    PN &= ~bb;
    TN &= ~bb;
    CN &= ~bb;
    FN &= ~bb;
    DN &= ~bb;
    RN &= ~bb;
}

int trouveRoi(bool white) {
    U64 bb = white ? RB : RN;
    if (bb == 0) return -1;
    return bitScan(bb);
}

bool roiEnEchec(bool blanc) {
    int caseRoi = blanc ? bitScan(RB) : bitScan(RN);
    return caseAttaquee(caseRoi, !blanc);
}
struct PositionSauvegardee {
    U64 PB, TB, CB, FB, DB, RB;
    U64 PN, TN, CN, FN, DN, RN;
    bool whiteTurn;
    int caseEnPassant;
    bool roiBlancBouge;
    bool roiNoirBouge;
    bool tourBlancGaucheBouge;
    bool tourBlancDroiteBouge;
    bool tourNoirGaucheBouge;
    bool tourNoirDroiteBouge;
    int compteurCinquante;
    int numeroCoupComplet;
    int dernierFrom;
    int dernierTo;
    U64 zobristActuel;
    size_t historiqueHashesTaille;
};
PositionSauvegardee sauvegarderPosition() {
    PositionSauvegardee p;
    p.PB = PB; p.TB = TB; p.CB = CB; p.FB = FB; p.DB = DB; p.RB = RB;
    p.PN = PN; p.TN = TN; p.CN = CN; p.FN = FN; p.DN = DN; p.RN = RN;
    p.whiteTurn = whiteTurn;
    p.caseEnPassant = caseEnPassant;
    p.roiBlancBouge = roiBlancBouge;
    p.roiNoirBouge = roiNoirBouge;
    p.tourBlancGaucheBouge = tourBlancGaucheBouge;
    p.tourBlancDroiteBouge = tourBlancDroiteBouge;
    p.tourNoirGaucheBouge = tourNoirGaucheBouge;
    p.tourNoirDroiteBouge = tourNoirDroiteBouge;
    p.compteurCinquante = compteurCinquante;
    p.numeroCoupComplet = numeroCoupComplet;
    p.dernierFrom = dernierFrom;
    p.dernierTo = dernierTo;
    p.zobristActuel = zobristActuel;
    p.historiqueHashesTaille = historiqueHashes.size();
    return p;
}
vector<PositionSauvegardee> historiqueAnnuler;
void restaurerPosition(PositionSauvegardee p) {
    PB = p.PB; TB = p.TB; CB = p.CB; FB = p.FB; DB = p.DB; RB = p.RB;
    PN = p.PN; TN = p.TN; CN = p.CN; FN = p.FN; DN = p.DN; RN = p.RN;
    whiteTurn = p.whiteTurn;
    caseEnPassant = p.caseEnPassant;
    roiBlancBouge = p.roiBlancBouge;
    roiNoirBouge = p.roiNoirBouge;
    tourBlancGaucheBouge = p.tourBlancGaucheBouge;
    tourBlancDroiteBouge = p.tourBlancDroiteBouge;
    tourNoirGaucheBouge = p.tourNoirGaucheBouge;
    tourNoirDroiteBouge = p.tourNoirDroiteBouge;
    compteurCinquante = p.compteurCinquante;
    numeroCoupComplet = p.numeroCoupComplet;
    dernierFrom = p.dernierFrom;
    dernierTo = p.dernierTo;
    zobristActuel = p.zobristActuel;
    if (historiqueHashes.size() > p.historiqueHashesTaille)
        historiqueHashes.resize(p.historiqueHashesTaille);
}

string positionEnString() {
    string s = "";
    s += to_string((unsigned long long)PB) + "," + to_string((unsigned long long)TB) + ",";
    s += to_string((unsigned long long)CB) + "," + to_string((unsigned long long)FB) + ",";
    s += to_string((unsigned long long)DB) + "," + to_string((unsigned long long)RB) + ",";
    s += to_string((unsigned long long)PN) + "," + to_string((unsigned long long)TN) + ",";
    s += to_string((unsigned long long)CN) + "," + to_string((unsigned long long)FN) + ",";
    s += to_string((unsigned long long)DN) + "," + to_string((unsigned long long)RN) + ",";
    s += to_string((int)whiteTurn) + "," + to_string(caseEnPassant) + ",";
    s += to_string((int)roiBlancBouge) + "," + to_string((int)roiNoirBouge) + ",";
    s += to_string((int)tourBlancGaucheBouge) + "," + to_string((int)tourBlancDroiteBouge) + ",";
    s += to_string((int)tourNoirGaucheBouge) + "," + to_string((int)tourNoirDroiteBouge);
    return s;
}

string moveEnAlgebrique(int move)
{
    int from = getFrom(move);
    int to = getTo(move);
    int piece = getPiece(move);
    int capture = getCapture(move);
    int promo = getPromo(move);
    string s = "";
    if (piece == ROI)
    {
        if (from == 4 && to == 6)  return "O-O";
        if (from == 4 && to == 2)  return "O-O-O";
        if (from == 60 && to == 62) return "O-O";
        if (from == 60 && to == 58) return "O-O-O";
    }
    if (piece == TOUR)     s += 'R';
    else if (piece == CAVALIER) s += 'N';
    else if (piece == FOU)      s += 'B';
    else if (piece == DAME)     s += 'Q';
    else if (piece == ROI)      s += 'K';
    if (capture != VIDE_P)
    {
        if (piece == PION)
            s += (char)('a' + (from % 8));
        s += 'x';
    }
    s += (char)('a' + (to % 8));
    s += (char)('1' + (to / 8));
    if (promo == DAME)     s += "=Q";
    else if (promo == TOUR)     s += "=R";
    else if (promo == FOU)      s += "=B";
    else if (promo == CAVALIER) s += "=N";

    return s;
}

// ===== Opening Book =====

struct LigneOuverture {
    const char* nom;    
    const char* coups[20]; 
    int nbCoups;        
};


const LigneOuverture OPENING_BOOK[] = {
  
    {
        "Ruy Lopez",
        {"e4","e5","Nf3","Nc6","Bb5","a6","Ba4","Nf6","O-O","Be7"},
        10
    },
    {
        "Italian Game",
        {"e4","e5","Nf3","Nc6","Bc4","Bc5","c3","Nf6","d4","exd4"},
        10
    },
    {
        "Sicilian Defense",
        {"e4","c5","Nf3","d6","d4","cxd4","Nxd4","Nf6","Nc3","a6"},
        10
    },
    {
        "Sicilian Najdorf",
        {"e4","c5","Nf3","d6","d4","cxd4","Nxd4","Nf6","Nc3","a6","Bg5"},
        11
    },
    {
        "French Defense",
        {"e4","e6","d4","d5","Nc3","Bb4","e5","c5","a3","Bxc3+"},
        10
    },
    {
        "Caro-Kann",
        {"e4","c6","d4","d5","Nc3","dxe4","Nxe4","Bf5","Ng3","Bg6"},
        10
    },
 
    {
        "Queen's Gambit",
        {"d4","d5","c4","e6","Nc3","Nf6","Bg5","Be7","e3","O-O"},
        10
    },
    {
        "Queen's Gambit Accepted",
        {"d4","d5","c4","dxc4","Nf3","Nf6","e3","e6","Bxc4","c5"},
        10
    },
    {
        "King's Indian Defense",
        {"d4","Nf6","c4","g6","Nc3","Bg7","e4","d6","Nf3","O-O"},
        10
    },
    {
        "Nimzo-Indian",
        {"d4","Nf6","c4","e6","Nc3","Bb4","e3","O-O","Bd3","d5"},
        10
    },
 
    {
        "English Opening",
        {"c4","e5","Nc3","Nf6","Nf3","Nc6","g3","d5","cxd5","Nxd5"},
        10
    },
    {
        "King's Indian Attack",
        {"Nf3","d5","g3","Nf6","Bg2","e6","O-O","Be7","d3","O-O"},
        10
    },
};

const int NB_OUVERTURES = sizeof(OPENING_BOOK) / sizeof(LigneOuverture);

int positionDansLivre = 0;
int ouvertureChoisie = -1;
bool horsLivre = false;

string normaliserNotationOuverture(string notation) {
    notation.erase(remove(notation.begin(), notation.end(), '+'), notation.end());
    notation.erase(remove(notation.begin(), notation.end(), '#'), notation.end());
    notation.erase(remove(notation.begin(), notation.end(), '!'), notation.end());
    notation.erase(remove(notation.begin(), notation.end(), '?'), notation.end());
    // Some PGN sources use zeroes for castling while the internal SAN uses O.
    replace(notation.begin(), notation.end(), '0', 'O');
    return notation;
}

vector<int> lignesOuvertureCompatibles() {
    vector<int> compatibles;
    const size_t coupsJoues = historiquePGN.size();
    for (int index = 0; index < NB_OUVERTURES; ++index) {
        const LigneOuverture& ligne = OPENING_BOOK[index];
        if (coupsJoues >= static_cast<size_t>(ligne.nbCoups))
            continue;

        bool correspond = true;
        for (size_t ply = 0; ply < coupsJoues; ++ply) {
            if (normaliserNotationOuverture(historiquePGN[ply]) !=
                normaliserNotationOuverture(ligne.coups[ply])) {
                correspond = false;
                break;
            }
        }
        if (correspond) compatibles.push_back(index);
    }
    return compatibles;
}

void actualiserEtatLivreOuverture() {
    if (!utiliserLivreOuverture) {
        ouvertureChoisie = -1;
        horsLivre = true;
        return;
    }

    const vector<int> compatibles = lignesOuvertureCompatibles();
    if (compatibles.empty()) {
        ouvertureChoisie = -1;
        horsLivre = true;
        return;
    }

    horsLivre = false;
    // Keep a stable name until the actual next book move is selected.
    if (ouvertureChoisie < 0 ||
        find(compatibles.begin(), compatibles.end(), ouvertureChoisie) == compatibles.end()) {
        ouvertureChoisie = compatibles.front();
    }
}

void choisirOuverture() {
    positionDansLivre = 0;
    actualiserEtatLivreOuverture();
}

void mettreAJourLivre(const string&) {
    // The complete PGN/SAN history is the source of truth.  Recomputing the
    // matching book prefixes makes transpositions and alternative book lines
    // work correctly instead of following one preselected fixed line.
    actualiserEtatLivreOuverture();
}

// Return the number of distinct book continuations available from the current
// PGN history.  When there is more than one, actual engine play can choose to
// run a normal root search first and apply variety only to near-equal scores.
size_t nombreCoupsLivreDistincts() {
    if (!utiliserLivreOuverture) return 0;

    const vector<int> compatibles = lignesOuvertureCompatibles();
    const size_t ply = historiquePGN.size();
    unordered_set<string> coupsDistincts;
    for (int index : compatibles) {
        coupsDistincts.insert(
            normaliserNotationOuverture(OPENING_BOOK[index].coups[ply]));
    }
    return coupsDistincts.size();
}

string prochainCoupLivre() {
    if (!utiliserLivreOuverture) return "";

    const vector<int> compatibles = lignesOuvertureCompatibles();
    if (compatibles.empty()) {
        ouvertureChoisie = -1;
        horsLivre = true;
        return "";
    }

    const size_t ply = historiquePGN.size();
    vector<string> candidats;
    vector<int> lignesCandidates;
    unordered_set<string> dejaVu;
    for (int index : compatibles) {
        const string coup = normaliserNotationOuverture(OPENING_BOOK[index].coups[ply]);
        if (dejaVu.insert(coup).second) {
            candidats.push_back(coup);
            lignesCandidates.push_back(index);
        }
    }

    if (candidats.empty()) {
        ouvertureChoisie = -1;
        horsLivre = true;
        return "";
    }

    // Never choose a book branch at random without a score comparison.  If
    // the caller wants variation among multiple book moves, JouerCoupIA()
    // skips this shortcut, searches the position, and applies the strict
    // near-equal-score policy below.  A direct book move is therefore always
    // deterministic and cannot silently weaken the engine.
    const size_t choix = 0;

    ouvertureChoisie = lignesCandidates[choix];
    positionDansLivre = static_cast<int>(ply);
    horsLivre = false;
    return candidats[choix];
}

void makeMove(int move, bool enregistrer = true) {
    if (enregistrer)
        historiqueAnnuler.push_back(sauvegarderPosition());

    // The algebraic form depends only on the encoded move. Save it before
    // changing the side to move so history is recorded after the full state is valid.
    const string alg = enregistrer ? moveEnAlgebrique(move) : string();

    const int prevEnPassant = caseEnPassant;
    caseEnPassant = -1;

    const int from = getFrom(move);
    const int to = getTo(move);
    const int piece = getPiece(move);
    const int capture = getCapture(move);
    const U64 fromBB = (1ULL << from);
    const U64 toBB = (1ULL << to);

    if (capture != VIDE_P) {
        if (to == prevEnPassant && piece == PION) {
            if (whiteTurn) {
                removePieceAt(1ULL << (to - 8));
            }
            else {
                removePieceAt(1ULL << (to + 8));
            }
        }
        else {
            // A rook may be captured on its home square. Castling rights must
            // disappear immediately, even when that rook never moved.
            retirerDroitsRoqueSurCapture(to);
            removePieceAt(toBB);
        }
    }

    removePieceAt(fromBB);

    switch (piece) {
    case PION: {
        const int promo = getPromo(move);
        if (whiteTurn) {
            if (from + 16 == to) caseEnPassant = from + 8;
            if (to >= 56 && promo != VIDE_P) {
                if (promo == DAME) DB |= toBB;
                else if (promo == TOUR) TB |= toBB;
                else if (promo == FOU) FB |= toBB;
                else if (promo == CAVALIER) CB |= toBB;
            }
            else {
                PB |= toBB;
            }
        }
        else {
            if (from - 16 == to) caseEnPassant = from - 8;
            if (to <= 7 && promo != VIDE_P) {
                if (promo == DAME) DN |= toBB;
                else if (promo == TOUR) TN |= toBB;
                else if (promo == FOU) FN |= toBB;
                else if (promo == CAVALIER) CN |= toBB;
            }
            else {
                PN |= toBB;
            }
        }
        break;
    }
    case CAVALIER:
        if (whiteTurn) CB |= toBB;
        else CN |= toBB;
        break;
    case FOU:
        if (whiteTurn) FB |= toBB;
        else FN |= toBB;
        break;
    case TOUR:
        if (whiteTurn) {
            if (from == 0) tourBlancGaucheBouge = true;
            if (from == 7) tourBlancDroiteBouge = true;
            TB |= toBB;
        }
        else {
            if (from == 56) tourNoirGaucheBouge = true;
            if (from == 63) tourNoirDroiteBouge = true;
            TN |= toBB;
        }
        break;
    case DAME:
        if (whiteTurn) DB |= toBB;
        else DN |= toBB;
        break;
    case ROI:
        if (whiteTurn) {
            RB |= toBB;
            roiBlancBouge = true;
            if (from == 4 && to == 6) {
                TB &= ~(1ULL << 7);
                TB |= (1ULL << 5);
            }
            else if (from == 4 && to == 2) {
                TB &= ~(1ULL << 0);
                TB |= (1ULL << 3);
            }
        }
        else {
            RN |= toBB;
            roiNoirBouge = true;
            if (from == 60 && to == 62) {
                TN &= ~(1ULL << 63);
                TN |= (1ULL << 61);
            }
            else if (from == 60 && to == 58) {
                TN &= ~(1ULL << 56);
                TN |= (1ULL << 59);
            }
        }
        break;
    }

    if (capture != VIDE_P || piece == PION)
        compteurCinquante = 0;
    else
        ++compteurCinquante;

    dernierFrom = from;
    dernierTo = to;

    // FEN fullmove numbers advance only after Black's move.
    if (!whiteTurn)
        ++numeroCoupComplet;
    whiteTurn = !whiteTurn;

    // Keep the public position hash correct for ordinary moves, FEN import,
    // legal-move filtering, perft, and TT/PV operations alike.
    zobristActuel = calculerZobrist();
    historiqueHashes.push_back(zobristActuel);

    if (enregistrer) {
        historiquePGN.push_back(alg);
        historiquePositions.push_back(positionEnString());
    }
}

void genererTousLesCoups() {
    reinitialiserListeMoves();
    if (whiteTurn) {
        pionBlancAvance1();
        pionBlancAvance2();
        pionBlancCapture();
        genererCavaliers(CB, true);
        genererFous();
        genererTours();
        genererDames();
        genererRois(RB, true);
    }
    else {
        pionNoirAvance1();
        pionNoirAvance2();
        pionNoirCapture();
        genererCavaliers(CN, false);
        genererFous();
        genererTours();
        genererDames();
        genererRois(RN, false);
    }
}

void filtrerCoupsLegaux() {
    int nouveauxCoups[MAX_MOVES];
    int nouveauCount = 0;
    bool couleurQuiJoue = whiteTurn;
    for (int i = 0; i < moveCount; i++) {
        int move = moveList[i];
        PositionSauvegardee backup = sauvegarderPosition();
        makeMove(move, false);
        bool illegal = roiEnEchec(couleurQuiJoue);
        restaurerPosition(backup);
        if (!illegal) {
            nouveauxCoups[nouveauCount++] = move;
        }
    }
    moveCount = nouveauCount;
    for (int i = 0; i < moveCount; i++)
        moveList[i] = nouveauxCoups[i];
}

bool aDesCoupsLegaux() {
    genererTousLesCoups();
    filtrerCoupsLegaux();
    return moveCount > 0;
}

bool estCheckmate() {
    if (!roiEnEchec(whiteTurn)) return false;
    if (aDesCoupsLegaux()) return false;
    return true;
}

bool estStalemate() {
    if (roiEnEchec(whiteTurn)) return false;
    if (aDesCoupsLegaux()) return false;
    return true;
}

bool materielInsuffisant() {
    if (PB || PN || TB || TN || DB || DN)
        return false;
    int mineursBlancs = popcount(CB | FB);
    int mineursNoirs = popcount(CN | FN);
    if (mineursBlancs == 0 && mineursNoirs == 0)
        return true;
    if (mineursBlancs <= 1 && mineursNoirs == 0)
        return true;
    if (mineursNoirs <= 1 && mineursBlancs == 0)
        return true;
    return false;
}

bool repetitionTriple() {
    if (historiqueHashes.empty())
        return false;

    const U64 actuel = zobristActuel;
    const int dernierIndex = static_cast<int>(historiqueHashes.size()) - 1;
    const int premierIndex = (std::max)(0, dernierIndex - compteurCinquante);
    int occurrences = 0;

    // Positions can repeat only after an even number of plies because the side
    // to move is part of the Zobrist key. Earlier positions before the last
    // irreversible move are irrelevant to a threefold claim.
    for (int i = dernierIndex; i >= premierIndex; i -= 2) {
        if (historiqueHashes[i] == actuel && ++occurrences >= 3)
            return true;
    }
    return false;
}

void initialiserZobrist() {
    srand(1070372);
    for (int couleur = 0; couleur < 2; couleur++)
        for (int piece = 0; piece < 7; piece++)
            for (int casee = 0; casee < 64; casee++)
                ZOBRIST_PIECES[couleur][piece][casee] =
                ((U64)rand() << 32) ^ ((U64)rand() << 16) ^ (U64)rand();

    ZOBRIST_TOUR_BLANC =
        ((U64)rand() << 32) ^ ((U64)rand() << 16) ^ (U64)rand();

    for (int i = 0; i < 8; i++)
        ZOBRIST_ENPASSANT[i] =
        ((U64)rand() << 32) ^ ((U64)rand() << 16) ^ (U64)rand();

    for (int i = 0; i < 4; i++)
        ZOBRIST_ROQUE[i] =
        ((U64)rand() << 32) ^ ((U64)rand() << 16) ^ (U64)rand();
}


U64 calculerZobrist() {
    U64 hash = 0;

    
    U64 bb = PB;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[0][PION][c]; bb &= bb - 1; }

    
    bb = TB;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[0][TOUR][c]; bb &= bb - 1; }

    
    bb = CB;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[0][CAVALIER][c]; bb &= bb - 1; }

    
    bb = FB;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[0][FOU][c]; bb &= bb - 1; }

    
    bb = DB;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[0][DAME][c]; bb &= bb - 1; }

 
    bb = RB;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[0][ROI][c]; bb &= bb - 1; }

    bb = PN;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[1][PION][c]; bb &= bb - 1; }

    
    bb = TN;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[1][TOUR][c]; bb &= bb - 1; }

    bb = CN;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[1][CAVALIER][c]; bb &= bb - 1; }


    
    bb = FN;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[1][FOU][c]; bb &= bb - 1; }

    bb = DN;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[1][DAME][c]; bb &= bb - 1; }

   
    bb = RN;
    while (bb) { int c = bitScan(bb); hash ^= ZOBRIST_PIECES[1][ROI][c]; bb &= bb - 1; }

    
    if (whiteTurn) hash ^= ZOBRIST_TOUR_BLANC;

    // En Passant
    if (caseEnPassant != -1)
        hash ^= ZOBRIST_ENPASSANT[caseEnPassant % 8];

  
    if (droitRoqueBlancPetit()) hash ^= ZOBRIST_ROQUE[0];
    if (droitRoqueBlancGrand()) hash ^= ZOBRIST_ROQUE[1];
    if (droitRoqueNoirPetit())  hash ^= ZOBRIST_ROQUE[2];
    if (droitRoqueNoirGrand())  hash ^= ZOBRIST_ROQUE[3];

    return hash;
}
const int PST_PION[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
     5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,
     5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,
     0,  0,  0,  0,  0,  0,  0,  0
};
const int PST_CAVALIER[64] = {
   -50,-40,-30,-30,-30,-30,-40,-50,
   -40,-20,  0,  0,  0,  0,-20,-40,
   -30,  0, 10, 15, 15, 10,  0,-30,
   -30,  5, 15, 20, 20, 15,  5,-30,
   -30,  0, 15, 20, 20, 15,  0,-30,
   -30,  5, 10, 15, 15, 10,  5,-30,
   -40,-20,  0,  5,  5,  0,-20,-40,
   -50,-40,-30,-30,-30,-30,-40,-50
};
const int PST_FOU[64] = {
   -20,-10,-10,-10,-10,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5, 10, 10,  5,  0,-10,
   -10,  5,  5, 10, 10,  5,  5,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,
   -10, 10, 10, 10, 10, 10, 10,-10,
   -10,  5,  0,  0,  0,  0,  5,-10,
   -20,-10,-10,-10,-10,-10,-10,-20
};
const int PST_TOUR[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
     5, 10, 10, 10, 10, 10, 10,  5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
     0,  0,  0,  5,  5,  0,  0,  0
};
const int PST_DAME[64] = {
   -20,-10,-10, -5, -5,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5,  5,  5,  5,  0,-10,
    -5,  0,  5,  5,  5,  5,  0, -5,
     0,  0,  5,  5,  5,  5,  0, -5,
   -10,  5,  5,  5,  5,  5,  0,-10,
   -10,  0,  5,  0,  0,  0,  0,-10,
   -20,-10,-10, -5, -5,-10,-10,-20
};
const int PST_ROI_MILIEU[64] = {
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -20,-30,-30,-40,-40,-30,-30,-20,
   -10,-20,-20,-20,-20,-20,-20,-10,
    20, 20,  0,  0,  0,  0, 20, 20,
    20, 30, 10,  0,  0, 10, 30, 20
};
const int PST_ROI_FINALE[64] = {
   -50,-40,-30,-20,-20,-30,-40,-50,
   -30,-20,-10,  0,  0,-10,-20,-30,
   -30,-10, 20, 30, 30, 20,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 20, 30, 30, 20,-10,-30,
   -30,-30,  0,  0,  0,  0,-30,-30,
   -50,-30,-30,-30,-30,-30,-30,-50
};


float calculerPhase() {
    int materiel = 0;
    materiel += popcount(DB | DN) * 4;  
    materiel += popcount(TB | TN) * 2;  
    materiel += popcount(FB | FN) * 1;  
    materiel += popcount(CB | CN) * 1;  
   
    if (materiel > 24) materiel = 24;
    return materiel / 24.0f;
}
int getPST(const int* table, int casee, bool blanc) {
    if (blanc)
        return table[casee];
    else
        return table[(7 - casee / 8) * 8 + casee % 8];
}
// ===== MOBILITY =====
int calculerMobilite(bool blanc) {
    int score = 0;
    U64 amis = blanc ? PIECES_BLANCHES() : PIECES_NOIRES();
    U64 occ = OCCUPE();

    
    U64 cavaliers = blanc ? CB : CN;
    while (cavaliers) {
        int from = bitScan(cavaliers);
        U64 fromBB = (1ULL << from);
        U64 coups = 0;
        coups |= (fromBB << 17) & ~COL_A;
        coups |= (fromBB << 15) & ~COL_H;
        coups |= (fromBB << 10) & ~COL_AB;
        coups |= (fromBB << 6) & ~COL_GH;
        coups |= (fromBB >> 17) & ~COL_H;
        coups |= (fromBB >> 15) & ~COL_A;
        coups |= (fromBB >> 10) & ~COL_GH;
        coups |= (fromBB >> 6) & ~COL_AB;
        coups &= ~amis;
        score += popcount(coups) * 4;
        cavaliers &= cavaliers - 1;
    }
    
    U64 fous = blanc ? FB : FN;
    while (fous) {
        int from = bitScan(fous);
        U64 coups = attaquesFou(from, occ) & ~amis;
        score += popcount(coups) * 3;
        fous &= fous - 1;
    }
    
    U64 tours = blanc ? TB : TN;
    while (tours) {
        int from = bitScan(tours);
        U64 coups = attaquesTour(from, occ) & ~amis;
        score += popcount(coups) * 2;
        tours &= tours - 1;
    }
    // وزير
    U64 dames = blanc ? DB : DN;
    while (dames) {
        int from = bitScan(dames);
        U64 coups = attaquesDame(from, occ) & ~amis;
        score += popcount(coups) * 1;
        dames &= dames - 1;
    }
    return score;
}

// ===== KING SAFETY =====
int calculerSecuriteRoi(bool blanc) {
    int penalite = 0;
    U64 roi = blanc ? RB : RN;
    U64 pions = blanc ? PB : PN;
    U64 dameAdv = blanc ? DN : DB;
    if (roi == 0) return 0;

    int caseRoi = bitScan(roi);
    int col = caseRoi % 8;
    int rang = caseRoi / 8;

    
    int rangDevant = blanc ? rang + 1 : rang - 1;
    if (rangDevant >= 0 && rangDevant <= 7) {
        int bouclier = 0;
        for (int c = max(0, col - 1); c <= min(7, col + 1); c++) {
            if (pions & (1ULL << (rangDevant * 8 + c)))
                bouclier++;
        }
   
        int manquants = 3 - bouclier;
        penalite -= manquants * manquants * 10;
    }

    
    if (dameAdv) penalite -= 20;

    
    // FEN positions do not have a PGN history.  Use remaining material, not
    // the number of recorded moves, to decide whether central kings are still
    // a liability.  This makes evaluation consistent for imported positions.
    const float phase = calculerPhase();
    if (phase > 0.35f && col >= 2 && col <= 5)
        penalite -= static_cast<int>(30.0f * phase);
    return penalite;
}
// ===== PAWN STRUCTURE =====
int calculerStructurePions(bool blanc) {
    int score = 0;
    U64 pions = blanc ? PB : PN;
    U64 pionsAdv = blanc ? PN : PB;

    for (int col = 0; col < 8; col++) {
        U64 masqueCol = COL_A << col;  
        U64 pionsCol = pions & masqueCol;
        if (!pionsCol) continue;

        // --- Doubled pawns ---
        int nb = popcount(pionsCol);
        if (nb > 1)
            score -= 20 * (nb - 1);

        // --- Isolated pawn ---
        U64 masqueVoisins = 0;
        if (col > 0) masqueVoisins |= (COL_A << (col - 1));
        if (col < 7) masqueVoisins |= (COL_A << (col + 1));
        if (!(pions & masqueVoisins))
            score -= 30 * nb;

     
        U64 temp = pionsCol;
        while (temp) {
            int casee = bitScan(temp);
            int rang = casee / 8;

           
            U64 masqueDevant = 0;
            for (int c2 = max(0, col - 1); c2 <= min(7, col + 1); c2++) {
                if (blanc) {
                    
                    for (int r = rang + 1; r <= 7; r++)
                        masqueDevant |= (1ULL << (r * 8 + c2));
                }
                else {
                    
                    for (int r = rang - 1; r >= 0; r--)
                        masqueDevant |= (1ULL << (r * 8 + c2));
                }
            }
            if (!(pionsAdv & masqueDevant)) {
               
                int distancePromo = blanc ? (7 - rang) : rang;
                score += 50 + (6 - distancePromo) * 10;
            }
            temp &= temp - 1;
        }
    }
    return score;
}
int evaluerPaireDeFous(bool blanc) {
    return popcount(blanc ? FB : FN) >= 2 ? 30 : 0;
}

int evaluerActiviteTours(bool blanc) {
    const U64 tours = blanc ? TB : TN;
    const U64 pionsAmis = blanc ? PB : PN;
    const U64 pionsEnnemis = blanc ? PN : PB;
    int score = 0;

    U64 restant = tours;
    while (restant) {
        const int casee = bitScan(restant);
        const int colonne = casee % 8;
        const int rang = casee / 8;
        const U64 masqueColonne = COL_A << colonne;

        // Rooks become stronger on files where friendly pawns no longer
        // restrict them, and strongest when neither side has a pawn there.
        if (!(pionsAmis & masqueColonne)) score += 12;
        if (!(pionsAmis & masqueColonne) && !(pionsEnnemis & masqueColonne)) score += 12;

        // A rook on the opponent's seventh rank is a persistent tactical and
        // endgame asset.  The rank is mirrored for Black.
        if ((blanc && rang == 6) || (!blanc && rang == 1)) score += 18;
        restant &= restant - 1;
    }
    return score;
}

int evaluer() {
    int score = 0;
    U64 pb = PB, pn = PN;
    while (pb) {
        int casee = bitScan(pb);
        score += 100 + getPST(PST_PION, casee, true);
        pb &= pb - 1;
    }
    while (pn) {
        int casee = bitScan(pn);
        score -= 100 + getPST(PST_PION, casee, false);
        pn &= pn - 1;
    }
    U64 cb = CB, cn = CN;
    while (cb) {
        int casee = bitScan(cb);
        score += 320 + getPST(PST_CAVALIER, casee, true);
        cb &= cb - 1;
    }
    while (cn) {
        int casee = bitScan(cn);
        score -= 320 + getPST(PST_CAVALIER, casee, false);
        cn &= cn - 1;
    }
    U64 fb = FB, fn = FN;
    while (fb) {
        int casee = bitScan(fb);
        score += 330 + getPST(PST_FOU, casee, true);
        fb &= fb - 1;
    }
    while (fn) {
        int casee = bitScan(fn);
        score -= 330 + getPST(PST_FOU, casee, false);
        fn &= fn - 1;
    }
    U64 tb = TB, tn = TN;
    while (tb) {
        int casee = bitScan(tb);
        score += 500 + getPST(PST_TOUR, casee, true);
        tb &= tb - 1;
    }
    while (tn) {
        int casee = bitScan(tn);
        score -= 500 + getPST(PST_TOUR, casee, false);
        tn &= tn - 1;
    }
    U64 db = DB, dn = DN;
    while (db) {
        int casee = bitScan(db);
        score += 900 + getPST(PST_DAME, casee, true);
        db &= db - 1;
    }
    while (dn) {
        int casee = bitScan(dn);
        score -= 900 + getPST(PST_DAME, casee, false);
        dn &= dn - 1;
    }
    // ===== TAPERED KING EVALUATION =====
    float phase = calculerPhase();
    U64 rb = RB, rn = RN;
    while (rb) {
        int casee = bitScan(rb);
        int pstMilieu = getPST(PST_ROI_MILIEU, casee, true);
        int pstFinale = getPST(PST_ROI_FINALE, casee, true);
        score += (int)(pstMilieu * phase + pstFinale * (1.0f - phase));
        rb &= rb - 1;
    }
    while (rn) {
        int casee = bitScan(rn);
        int pstMilieu = getPST(PST_ROI_MILIEU, casee, false);
        int pstFinale = getPST(PST_ROI_FINALE, casee, false);
        score -= (int)(pstMilieu * phase + pstFinale * (1.0f - phase));
        rn &= rn - 1;
    }
    // ===== MOBILITY =====
    score += calculerMobilite(true);
    score -= calculerMobilite(false);

    // ===== KING SAFETY =====
    score += calculerSecuriteRoi(true);
    score -= calculerSecuriteRoi(false);

    // ===== PAWN STRUCTURE =====
    score += calculerStructurePions(true);
    score -= calculerStructurePions(false);

    // ===== LIGHTWEIGHT POSITIONAL FEATURES =====
    score += evaluerPaireDeFous(true);
    score -= evaluerPaireDeFous(false);
    score += evaluerActiviteTours(true);
    score -= evaluerActiviteTours(false);

    // The evaluator is expressed from the side-to-move perspective for
    // Negamax.  A small tempo bonus avoids treating otherwise identical
    // positions as exactly equal when one side has the initiative.
    return whiteTurn ? score + 10 : -score + 10;
}
void ajouterPromotionsSilencieuses() {
    // Quiet promotions are tactical moves: omitting them from quiescence can
    // make a leaf evaluation unstable by an entire queen.
    if (whiteTurn) {
        U64 pions = PB & LIGNE_7;
        while (pions) {
            const int from = bitScan(pions);
            const int to = from + 8;
            if (to < 64 && caseVide(to)) {
                ajouterMove(encoderMove(from, to, PION, VIDE_P, DAME));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, TOUR));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, FOU));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, CAVALIER));
            }
            pions &= pions - 1;
        }
    }
    else {
        U64 pions = PN & LIGNE_2;
        while (pions) {
            const int from = bitScan(pions);
            const int to = from - 8;
            if (to >= 0 && caseVide(to)) {
                ajouterMove(encoderMove(from, to, PION, VIDE_P, DAME));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, TOUR));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, FOU));
                ajouterMove(encoderMove(from, to, PION, VIDE_P, CAVALIER));
            }
            pions &= pions - 1;
        }
    }
}

void genererCaptures() {
    reinitialiserListeMoves();
    if (whiteTurn) {
        pionBlancCapture();
        ajouterPromotionsSilencieuses();
        U64 cavaliers = CB;
        while (cavaliers) {
            int from = bitScan(cavaliers);
            U64 fromBB = (1ULL << from);
            U64 coups = 0;
            coups |= (fromBB << 17) & ~COL_A;
            coups |= (fromBB << 15) & ~COL_H;
            coups |= (fromBB << 10) & ~COL_AB;
            coups |= (fromBB << 6) & ~COL_GH;
            coups |= (fromBB >> 17) & ~COL_H;
            coups |= (fromBB >> 15) & ~COL_A;
            coups |= (fromBB >> 10) & ~COL_GH;
            coups |= (fromBB >> 6) & ~COL_AB;
            coups &= PIECES_NOIRES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, CAVALIER, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            cavaliers &= cavaliers - 1;
        }
        U64 fous = FB;
        while (fous) {
            int from = bitScan(fous);
            U64 coups = attaquesFou(from, OCCUPE()) & PIECES_NOIRES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, FOU, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            fous &= fous - 1;
        }
        U64 tours = TB;
        while (tours) {
            int from = bitScan(tours);
            U64 coups = attaquesTour(from, OCCUPE()) & PIECES_NOIRES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, TOUR, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            tours &= tours - 1;
        }
        U64 dames = DB;
        while (dames) {
            int from = bitScan(dames);
            U64 coups = attaquesDame(from, OCCUPE()) & PIECES_NOIRES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, DAME, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            dames &= dames - 1;
        }
        U64 roi = RB;
        while (roi) {
            int from = bitScan(roi);
            U64 fromBB = (1ULL << from);
            U64 coups = 0;
            coups |= (fromBB << 8);
            coups |= (fromBB >> 8);
            coups |= (fromBB << 1) & ~COL_A;
            coups |= (fromBB >> 1) & ~COL_H;
            coups |= (fromBB << 9) & ~COL_A;
            coups |= (fromBB << 7) & ~COL_H;
            coups |= (fromBB >> 7) & ~COL_A;
            coups |= (fromBB >> 9) & ~COL_H;
            coups &= PIECES_NOIRES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, ROI, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            roi &= roi - 1;
        }
    }
    else {
        pionNoirCapture();
        ajouterPromotionsSilencieuses();
        U64 cavaliers = CN;
        while (cavaliers) {
            int from = bitScan(cavaliers);
            U64 fromBB = (1ULL << from);
            U64 coups = 0;
            coups |= (fromBB << 17) & ~COL_A;
            coups |= (fromBB << 15) & ~COL_H;
            coups |= (fromBB << 10) & ~COL_AB;
            coups |= (fromBB << 6) & ~COL_GH;
            coups |= (fromBB >> 17) & ~COL_H;
            coups |= (fromBB >> 15) & ~COL_A;
            coups |= (fromBB >> 10) & ~COL_GH;
            coups |= (fromBB >> 6) & ~COL_AB;
            coups &= PIECES_BLANCHES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, CAVALIER, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            cavaliers &= cavaliers - 1;
        }
        U64 fous = FN;
        while (fous) {
            int from = bitScan(fous);
            U64 coups = attaquesFou(from, OCCUPE()) & PIECES_BLANCHES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, FOU, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            fous &= fous - 1;
        }
        U64 tours = TN;
        while (tours) {
            int from = bitScan(tours);
            U64 coups = attaquesTour(from, OCCUPE()) & PIECES_BLANCHES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, TOUR, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            tours &= tours - 1;
        }
        U64 dames = DN;
        while (dames) {
            int from = bitScan(dames);
            U64 coups = attaquesDame(from, OCCUPE()) & PIECES_BLANCHES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, DAME, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            dames &= dames - 1;
        }
        U64 roi = RN;
        while (roi) {
            int from = bitScan(roi);
            U64 fromBB = (1ULL << from);
            U64 coups = 0;
            coups |= (fromBB << 8);
            coups |= (fromBB >> 8);
            coups |= (fromBB << 1) & ~COL_A;
            coups |= (fromBB >> 1) & ~COL_H;
            coups |= (fromBB << 9) & ~COL_A;
            coups |= (fromBB << 7) & ~COL_H;
            coups |= (fromBB >> 7) & ~COL_A;
            coups |= (fromBB >> 9) & ~COL_H;
            coups &= PIECES_BLANCHES();
            while (coups) {
                int to = bitScan(coups);
                ajouterMove(encoderMove(from, to, ROI, pieceSurCaseType(to), VIDE_P));
                coups &= coups - 1;
            }
            roi &= roi - 1;
        }
    }
    filtrerCoupsLegaux();
}

// ===== Stable Negamax / Quiescence Search =====
const int INFINI = 1000000;
const int MAT = 900000;
const int MAX_SEARCH_DEPTH = 64;
const int MAX_QSEARCH_PLY = 64;
const int MATE_THRESHOLD = MAT - MAX_SEARCH_DEPTH - MAX_QSEARCH_PLY;

int killerMoves[2][MAX_SEARCH_DEPTH + 1];
int historyTable[2][64][64];

int valeurPiece(int piece) {
    static const int valeurs[7] = { 0, 100, 500, 320, 330, 900, 20000 };
    return (piece >= VIDE_P && piece <= ROI) ? valeurs[piece] : 0;
}

int scorePourTT(int score, int ply) {
    if (score >= MATE_THRESHOLD) return score + ply;
    if (score <= -MATE_THRESHOLD) return score - ply;
    return score;
}

int scoreDepuisTT(int score, int ply) {
    if (score >= MATE_THRESHOLD) return score - ply;
    if (score <= -MATE_THRESHOLD) return score + ply;
    return score;
}

bool estNulleMaterielleOuRepetition() {
    return materielInsuffisant() || repetitionTriple();
}

bool regleCinquanteAtteinte() {
    return compteurCinquante >= 100;
}

bool compterNoeudEtVerifierInterruption() {
    // External cancellation is checked at every node; wall-clock reads and
    // live-progress publication are sampled periodically on the hot path.
    if (stopRecherche.load(std::memory_order_acquire)) {
        tempsEcoule = true;
        return true;
    }
    ++noeudsComptes;
    if ((noeudsComptes & 2047) == 0) {
        publierNoeudsRecherche();
        return verifierTemps();
    }
    return false;
}

void reinitialiserHeuristiques() {
    memset(killerMoves, 0, sizeof(killerMoves));
    memset(historyTable, 0, sizeof(historyTable));
}

int scorerCaptureOuPromotion(int move) {
    const int capture = getCapture(move);
    const int piece = getPiece(move);
    const int promo = getPromo(move);
    int score = 0;
    if (capture != VIDE_P)
        score += 1000000 + valeurPiece(capture) - valeurPiece(piece) / 10;
    if (promo != VIDE_P)
        score += 900000 + valeurPiece(promo);
    return score;
}

int scorerMove(int move, int profondeur, int ttMove) {
    if (move == ttMove) return 3000000;

    const int tactical = scorerCaptureOuPromotion(move);
    if (tactical != 0) return tactical;

    const int index = std::clamp(profondeur, 0, MAX_SEARCH_DEPTH);
    if (move == killerMoves[0][index]) return 800000;
    if (move == killerMoves[1][index]) return 700000;

    const int couleur = whiteTurn ? 0 : 1;
    return historyTable[couleur][getFrom(move)][getTo(move)];
}

void ordonnerMoves(int* moves, int nb, int profondeur, int ttMove) {
    if (!useMoveOrdering || nb <= 1) return;
    std::sort(moves, moves + nb, [&](int a, int b) {
        return scorerMove(a, profondeur, ttMove) > scorerMove(b, profondeur, ttMove);
    });
}

int quiescence(int alpha, int beta, int ply = 0) {
    if (tempsEcoule || compterNoeudEtVerifierInterruption())
        return alpha;

    if (estNulleMaterielleOuRepetition())
        return 0;

    // A guard prevents quiet check-evasion cycles from keeping q-search alive
    // indefinitely. It is a fallback only; normal nodes still resolve checks.
    if (ply >= MAX_QSEARCH_PLY)
        return evaluer();

    const bool enEchec = roiEnEchec(whiteTurn);
    if (!enEchec) {
        // A 50-move draw is claimable only when the last move did not already
        // end the game by checkmate. In a non-check position it is safe to
        // return before a stand-pat evaluation.
        if (regleCinquanteAtteinte())
            return 0;

        const int standPat = evaluer();
        if (standPat >= beta)
            return beta;
        if (standPat > alpha)
            alpha = standPat;

        genererCaptures();
    }
    else {
        genererTousLesCoups();
        filtrerCoupsLegaux();
    }

    const int nb = moveCount;
    if (enEchec && nb == 0)
        return -MAT + ply;
    if (regleCinquanteAtteinte())
        return 0;

    int moves[MAX_MOVES];
    memcpy(moves, moveList, nb * sizeof(int));
    std::sort(moves, moves + nb, [](int a, int b) {
        return scorerCaptureOuPromotion(a) > scorerCaptureOuPromotion(b);
    });

    for (int i = 0; i < nb; ++i) {
        // Outside check, q-search visits captures and both quiet/capturing
        // promotions. In check, every legal evasion is compulsory.
        if (!enEchec && getCapture(moves[i]) == VIDE_P && getPromo(moves[i]) == VIDE_P)
            continue;

        PositionSauvegardee sauvegarde = sauvegarderPosition();
        makeMove(moves[i], false);
        const int score = -quiescence(-beta, -alpha, ply + 1);
        restaurerPosition(sauvegarde);

        if (tempsEcoule)
            return alpha;
        if (score >= beta)
            return beta;
        if (score > alpha)
            alpha = score;
    }
    return alpha;
}

int reductionLMR(int profondeur, int indexCoup) {
    // Conservative reductions: only late quiet moves at non-trivial depth are
    // reduced, and every alpha-raising result is verified at full depth.
    if (profondeur < 3 || indexCoup < 4) return 0;

    int reduction = 1;
    if (profondeur >= 6 && indexCoup >= 8) ++reduction;
    if (profondeur >= 10 && indexCoup >= 16) ++reduction;
    return (std::min)(reduction, (std::max)(0, profondeur - 2));
}

bool estCoupCalme(int move) {
    return getCapture(move) == VIDE_P && getPromo(move) == VIDE_P;
}

void mettreAJourHistorique(int couleur, int move, int profondeur) {
    int& historique = historyTable[couleur][getFrom(move)][getTo(move)];
    const int bonus = (std::min)(4096, profondeur * profondeur * 16);
    // Saturating history update: established moves remain preferred without
    // letting old evidence permanently dominate the current search.
    historique += bonus - (historique * std::abs(bonus)) / 200000;
    historique = std::clamp(historique, -200000, 200000);
}

int negamax(int profondeur, int alpha, int beta, int ply) {
    if (tempsEcoule || compterNoeudEtVerifierInterruption())
        return alpha;

    if (estNulleMaterielleOuRepetition())
        return 0;

    if (profondeur <= 0)
        return quiescence(alpha, beta, ply);

    const U64 cle = zobristActuel;
    const int index = static_cast<int>(cle & masqueTTActif);
    TTEntry& entree = transpositionTable[index];
    int ttMove = 0;

    // The halfmove clock changes the 50-move-rule value of an otherwise
    // identical board, so entries are reused only when it also matches.
    if (useTT) {
        ++ttSondages;
        if (entree.cle == cle && entree.demiCoups == compteurCinquante) {
            ++ttTouches;
            ttMove = entree.meilleurCoup;
            if (entree.profondeur >= profondeur) {
                const int scoreTT = scoreDepuisTT(entree.score, ply);
                if (entree.type == TT_EXACT) {
                    ++ttCoupures;
                    return scoreTT;
                }
                if (entree.type == TT_ALPHA && scoreTT <= alpha) {
                    ++ttCoupures;
                    return alpha;
                }
                if (entree.type == TT_BETA && scoreTT >= beta) {
                    ++ttCoupures;
                    return beta;
                }
            }
        }
    }

    genererTousLesCoups();
    filtrerCoupsLegaux();
    if (moveCount == 0)
        return roiEnEchec(whiteTurn) ? -MAT + ply : 0;
    if (regleCinquanteAtteinte())
        return 0;

    const bool enEchec = roiEnEchec(whiteTurn);
    const int alphaOriginal = alpha;
    const int nb = moveCount;
    int moves[MAX_MOVES];
    memcpy(moves, moveList, nb * sizeof(int));
    ordonnerMoves(moves, nb, profondeur, ttMove);

    int meilleurScore = -INFINI;
    int meilleurCoup = 0;

    for (int i = 0; i < nb; ++i) {
        const int move = moves[i];
        const bool coupCalme = estCoupCalme(move);

        PositionSauvegardee sauvegarde = sauvegarderPosition();
        makeMove(move, false);

        int score = -INFINI;
        const bool donneEchec = coupCalme && roiEnEchec(whiteTurn);
        const int reduction = (useLMR && coupCalme && !enEchec && !donneEchec)
            ? reductionLMR(profondeur, i)
            : 0;

        if (reduction > 0) {
            ++lmrReductions;
            // Reduced null-window probe. A promising result is always checked
            // again at full depth, preserving the correctness of a candidate
            // that can improve alpha.
            score = -negamax(profondeur - 1 - reduction, -alpha - 1, -alpha, ply + 1);
            if (!tempsEcoule && score > alpha) {
                ++pvsRecherches;
                score = -negamax(profondeur - 1, -beta, -alpha, ply + 1);
            }
        }
        else if (usePVS && i > 0) {
            // Principal Variation Search: later moves first receive a cheap
            // null-window proof attempt and are fully re-searched only when
            // they may lie inside the alpha-beta window.
            score = -negamax(profondeur - 1, -alpha - 1, -alpha, ply + 1);
            if (!tempsEcoule && score > alpha && score < beta) {
                ++pvsRecherches;
                score = -negamax(profondeur - 1, -beta, -alpha, ply + 1);
            }
        }
        else {
            score = -negamax(profondeur - 1, -beta, -alpha, ply + 1);
        }

        restaurerPosition(sauvegarde);

        if (tempsEcoule)
            return alpha;

        if (score > meilleurScore) {
            meilleurScore = score;
            meilleurCoup = move;
        }
        if (score > alpha) {
            alpha = score;
            if (coupCalme) {
                const int couleur = whiteTurn ? 0 : 1;
                mettreAJourHistorique(couleur, move, profondeur);
            }
        }
        if (alpha >= beta) {
            if (coupCalme) {
                const int profondeurIndex = std::clamp(profondeur, 0, MAX_SEARCH_DEPTH);
                killerMoves[1][profondeurIndex] = killerMoves[0][profondeurIndex];
                killerMoves[0][profondeurIndex] = move;
            }
            enregistrerTT(cle, profondeur, scorePourTT(beta, ply), TT_BETA,
                meilleurCoup, compteurCinquante);
            return beta;
        }
    }

    const int type = (meilleurScore <= alphaOriginal) ? TT_ALPHA : TT_EXACT;
    enregistrerTT(cle, profondeur, scorePourTT(meilleurScore, ply), type,
        meilleurCoup, compteurCinquante);
    return meilleurScore;
}

struct ScoreCoupRacine {
    int coup = 0;
    int score = -INFINI;
};

int choisirAlternativeOuverture(
    int meilleurCoup,
    int meilleurScore,
    const vector<ScoreCoupRacine>& scores,
    int& scoreSelectionne)
{
    scoreSelectionne = meilleurScore;

    // A zero margin, a non-opening position, or a mating score all make the
    // deterministic best move mandatory.  We never randomise a forced win,
    // forced loss, or a move whose value has not been fully compared.
    if (!dansFenetreAleaOuverture() ||
        aleaOuvertureMargeCp <= 0 ||
        aleaOuvertureChanceAlternativePourcent <= 0 ||
        scores.size() <= 1 ||
        std::abs(meilleurScore) >= MATE_THRESHOLD)
    {
        return meilleurCoup;
    }

    vector<ScoreCoupRacine> alternatives;
    alternatives.reserve(scores.size());
    for (const ScoreCoupRacine& candidat : scores) {
        if (candidat.coup == 0 || candidat.coup == meilleurCoup)
            continue;

        // A candidate must be no more than the configured tolerance behind
        // the best completed root score.  Mating values are excluded: even a
        // numerically close mate score must never be traded for variety.
        if (std::abs(candidat.score) >= MATE_THRESHOLD ||
            candidat.score < meilleurScore - aleaOuvertureMargeCp)
        {
            continue;
        }
        alternatives.push_back(candidat);
    }

    if (alternatives.empty() || aleaOuvertureMaxAlternatives <= 1)
        return meilleurCoup;

    sort(alternatives.begin(), alternatives.end(),
        [](const ScoreCoupRacine& a, const ScoreCoupRacine& b) {
            return a.score > b.score;
        });

    // The configured candidate cap includes the best move itself.
    const size_t maximumAlternatives = static_cast<size_t>(
        (std::max)(0, aleaOuvertureMaxAlternatives - 1));
    if (alternatives.size() > maximumAlternatives)
        alternatives.resize(maximumAlternatives);
    if (alternatives.empty())
        return meilleurCoup;

    if (!aleaInitialise) initialiserGenerateurAleatoire();

    // Preserve playing strength: the deterministic best move remains the
    // overwhelmingly likely choice.  Only the remaining percentage may select
    // a strictly near-equal alternative.
    uniform_int_distribution<int> chance(1, 100);
    if (chance(generateurAleatoire) > aleaOuvertureChanceAlternativePourcent)
        return meilleurCoup;

    // Among safe alternatives, favour the smallest evaluation loss.  The
    // weights are deliberately simple and deterministic under a fixed seed.
    vector<double> poids;
    poids.reserve(alternatives.size());
    for (const ScoreCoupRacine& candidat : alternatives) {
        const int ecart = meilleurScore - candidat.score;
        poids.push_back(static_cast<double>(
            (std::max)(1, aleaOuvertureMargeCp - ecart + 1)));
    }
    discrete_distribution<size_t> distribution(poids.begin(), poids.end());
    const ScoreCoupRacine& selection = alternatives[distribution(generateurAleatoire)];
    scoreSelectionne = selection.score;
    return selection.coup;
}

// Root scores gathered by alpha-beta can be bounds for moves that fail low.
// Before a randomized choice is allowed, re-search only the preliminarily
// eligible alternatives with the full window.  This is used solely for the
// optional opening-variation path and guarantees that the tolerance compares
// actual completed scores, not a null-window bound.
void verifierScoresRacineOuverture(
    int profondeur,
    int meilleurCoup,
    int meilleurScore,
    vector<ScoreCoupRacine>& scores)
{
    if (!dansFenetreAleaOuverture() ||
        aleaOuvertureMargeCp <= 0 ||
        aleaOuvertureChanceAlternativePourcent <= 0 ||
        profondeur <= 0 ||
        std::abs(meilleurScore) >= MATE_THRESHOLD)
    {
        return;
    }

    for (ScoreCoupRacine& candidat : scores) {
        if (verifierTemps()) return;
        if (candidat.coup == 0 || candidat.coup == meilleurCoup ||
            std::abs(candidat.score) >= MATE_THRESHOLD ||
            candidat.score < meilleurScore - aleaOuvertureMargeCp)
        {
            continue;
        }

        PositionSauvegardee sauvegarde = sauvegarderPosition();
        makeMove(candidat.coup, false);
        candidat.score = -negamax(profondeur - 1, -INFINI, INFINI, 1);
        restaurerPosition(sauvegarde);

        if (tempsEcoule) return;
    }
}

int chercherRacine(int profondeur, int alpha, int beta, int coupPVPrecedent,
    int& meilleurCoupSortie, vector<ScoreCoupRacine>* scoresRacine = nullptr) {
    if (scoresRacine) scoresRacine->clear();
    genererTousLesCoups();
    filtrerCoupsLegaux();
    if (moveCount == 0) {
        meilleurCoupSortie = 0;
        return roiEnEchec(whiteTurn) ? -MAT : 0;
    }

    const U64 cleRacine = zobristActuel;
    const int indexRacine = static_cast<int>(cleRacine & masqueTTActif);
    int ttMove = 0;
    if (useTT && transpositionTable[indexRacine].cle == cleRacine &&
        transpositionTable[indexRacine].demiCoups == compteurCinquante) {
        ttMove = transpositionTable[indexRacine].meilleurCoup;
    }

    const int alphaOriginal = alpha;
    const int nb = moveCount;
    int moves[MAX_MOVES];
    memcpy(moves, moveList, nb * sizeof(int));
    ordonnerMoves(moves, nb, profondeur, ttMove);

    // Iterative deepening's previous PV is stronger evidence than generic
    // history, so give it absolute first priority at the root.
    for (int i = 0; i < nb; ++i) {
        if (moves[i] == coupPVPrecedent) {
            std::swap(moves[0], moves[i]);
            break;
        }
    }

    int meilleurScore = -INFINI;
    int meilleurCoup = moves[0];

    for (int i = 0; i < nb; ++i) {
        if (verifierTemps()) break;

        PositionSauvegardee sauvegarde = sauvegarderPosition();
        makeMove(moves[i], false);

        int score;
        if (usePVS && i > 0) {
            score = -negamax(profondeur - 1, -alpha - 1, -alpha, 1);
            if (!tempsEcoule && score > alpha && score < beta) {
                ++pvsRecherches;
                score = -negamax(profondeur - 1, -beta, -alpha, 1);
            }
        }
        else {
            score = -negamax(profondeur - 1, -beta, -alpha, 1);
        }

        restaurerPosition(sauvegarde);
        if (tempsEcoule) break;

        if (scoresRacine)
            scoresRacine->push_back({ moves[i], score });

        if (score > meilleurScore) {
            meilleurScore = score;
            meilleurCoup = moves[i];
        }
        if (score > alpha) alpha = score;

        if (alpha >= beta) {
            meilleurCoupSortie = meilleurCoup;
            enregistrerTT(cleRacine, profondeur, scorePourTT(beta, 0), TT_BETA,
                meilleurCoup, compteurCinquante);
            return beta;
        }
    }

    if (tempsEcoule) return alpha;

    meilleurCoupSortie = meilleurCoup;
    const int type = (meilleurScore <= alphaOriginal) ? TT_ALPHA : TT_EXACT;
    enregistrerTT(cleRacine, profondeur, scorePourTT(meilleurScore, 0), type,
        meilleurCoup, compteurCinquante);
    return meilleurScore;
}

int chercherMeilleurCoup(int profondeurMax, bool appliquerAleaOuverture = false) {
    demarrerChrono();
    reinitialiserHeuristiques();
    reinitialiserStatistiquesRecherche();
    nouvelleGenerationTT();
    noeudsComptes = 0;
    derniereProfondeurTerminee = 0;
    dernierScoreRecherche = 0;
    dernierTempsRechercheMs = 0;
    reinitialiserProgressionRecherche();

    profondeurMax = std::clamp(profondeurMax, 1, MAX_SEARCH_DEPTH);
    if (estNulleMaterielleOuRepetition() || regleCinquanteAtteinte()) {
        dernierTempsRechercheMs = tempsRechercheEcouleMs();
        terminerProgressionRecherche();
        return 0;
    }

    genererTousLesCoups();
    filtrerCoupsLegaux();
    if (moveCount == 0) {
        dernierTempsRechercheMs = tempsRechercheEcouleMs();
        terminerProgressionRecherche();
        return 0;
    }

    int meilleurCoup = moveList[0];
    int scorePrecedent = 0;
    bool aScorePrecedent = false;
    vector<ScoreCoupRacine> derniersScoresRacine;

    // A legal root move exists immediately, while the score and PV are only
    // published after a completed iterative-deepening iteration.
    publierIterationRecherche(0, 0, meilleurCoup, "");

    for (int profondeur = 1; profondeur <= profondeurMax; ++profondeur) {
        if (verifierTemps()) break;
        publierProfondeurRecherche(profondeur);

        int meilleurCoupCetteIteration = meilleurCoup;
        int meilleurScoreCetteIteration = -INFINI;
        vector<ScoreCoupRacine> scoresCetteIteration;

        if (useAspirationWindows && aScorePrecedent && profondeur >= 4) {
            int fenetre = 24;
            int alpha = (std::max)(-INFINI, scorePrecedent - fenetre);
            int beta = (std::min)(INFINI, scorePrecedent + fenetre);

            while (true) {
                const int score = chercherRacine(profondeur, alpha, beta,
                    meilleurCoup, meilleurCoupCetteIteration, &scoresCetteIteration);
                if (tempsEcoule) break;

                meilleurScoreCetteIteration = score;
                if (score <= alpha && alpha > -INFINI) {
                    ++aspirationRelances;
                    alpha = (std::max)(-INFINI, alpha - fenetre);
                    fenetre = (std::min)(INFINI / 2, fenetre * 2);
                    continue;
                }
                if (score >= beta && beta < INFINI) {
                    ++aspirationRelances;
                    beta = (std::min)(INFINI, beta + fenetre);
                    fenetre = (std::min)(INFINI / 2, fenetre * 2);
                    continue;
                }
                break;
            }
        }
        else {
            meilleurScoreCetteIteration = chercherRacine(profondeur, -INFINI, INFINI,
                meilleurCoup, meilleurCoupCetteIteration, &scoresCetteIteration);
        }

        if (!tempsEcoule) {
            meilleurCoup = meilleurCoupCetteIteration;
            scorePrecedent = meilleurScoreCetteIteration;
            aScorePrecedent = true;
            derniersScoresRacine = scoresCetteIteration;
            derniereProfondeurTerminee = profondeur;
            dernierScoreRecherche = meilleurScoreCetteIteration;

            // The root position has been restored after chercherRacine.  A PV
            // reconstructed here is therefore stable and can be read safely by
            // the GUI through the snapshot API while the next depth is searched.
            const string pvUci = construirePVUCI(profondeur);
            publierIterationRecherche(profondeur, meilleurScoreCetteIteration,
                meilleurCoupCetteIteration, pvUci);
        }
    }

    // Only actual engine play opts into opening variety.  Analysis, UCI and
    // benchmarks call the same search deterministically.  Near-best root
    // candidates are first verified with a full alpha-beta window, so an
    // upper-bound score from PVS can never be mistaken for an equal evaluation.
    if (!tempsEcoule && appliquerAleaOuverture && !derniersScoresRacine.empty()) {
        verifierScoresRacineOuverture(derniereProfondeurTerminee, meilleurCoup,
            scorePrecedent, derniersScoresRacine);

        if (!tempsEcoule) {
            int scoreSelectionne = scorePrecedent;
            const int coupSelectionne = choisirAlternativeOuverture(
                meilleurCoup, scorePrecedent, derniersScoresRacine, scoreSelectionne);
            if (coupSelectionne != meilleurCoup) {
                meilleurCoup = coupSelectionne;
                dernierScoreRecherche = scoreSelectionne;
                const string pvUci = coupVersUCI(coupSelectionne);
                publierIterationRecherche(derniereProfondeurTerminee, scoreSelectionne,
                    coupSelectionne, pvUci);
            }
        }
    }

    dernierTempsRechercheMs = tempsRechercheEcouleMs();
    terminerProgressionRecherche();
    return meilleurCoup;
}

string pvLine = "";

bool coupLegalPresent(int coup, const int* moves, int nb) {
    for (int i = 0; i < nb; ++i)
        if (moves[i] == coup)
            return true;
    return false;
}

string construirePV(int profondeur) {
    if (profondeur <= 0) return "";

    genererTousLesCoups();
    filtrerCoupsLegaux();
    const int nb = moveCount;
    if (nb == 0) return "";

    int moves[MAX_MOVES];
    memcpy(moves, moveList, nb * sizeof(int));

    const U64 cle = zobristActuel;
    const int index = static_cast<int>(cle & masqueTTActif);
    const TTEntry& entree = transpositionTable[index];
    if (entree.cle != cle || entree.demiCoups != compteurCinquante ||
        entree.meilleurCoup == 0 || !coupLegalPresent(entree.meilleurCoup, moves, nb)) {
        return "";
    }

    const int coup = entree.meilleurCoup;
    const string alg = moveEnAlgebrique(coup);
    PositionSauvegardee sauvegarde = sauvegarderPosition();
    makeMove(coup, false);
    const string suite = construirePV(profondeur - 1);
    restaurerPosition(sauvegarde);
    return suite.empty() ? alg : alg + " " + suite;
}

extern "C" __declspec(dllexport) const char* GetPV()
{
    static string pv = "";
    pv = construirePV(derniereProfondeurTerminee);
    return pv.c_str();
}

extern "C" __declspec(dllexport) void SetTempsLimite(int ms)
{
    tempsLimiteMs = std::clamp(ms, 1, 24 * 60 * 60 * 1000);
}

extern "C" __declspec(dllexport) void PreparerRecherche()
{
    preparerRecherche();
}

extern "C" __declspec(dllexport) void StopSearch()
{
    stopRecherche.store(true, std::memory_order_release);
}

extern "C" __declspec(dllexport) int GetDerniereProfondeurRecherche()
{
    return derniereProfondeurTerminee;
}

extern "C" __declspec(dllexport) int GetDernierScoreRecherche()
{
    return dernierScoreRecherche;
}

extern "C" __declspec(dllexport) long long GetDernierTempsRechercheMs()
{
    return dernierTempsRechercheMs;
}

string caseVersUCI(int casee) {
    // A chess square is encoded from 0 (a1) to 63 (h8).  Validate the
    // value before converting the numeric file/rank offsets to characters.
    // The explicit casts also avoid MSVC warning C4244 (int -> char).
    if (casee < 0 || casee >= 64)
        return "";

    const char col = static_cast<char>('a' + (casee % 8));
    const char rng = static_cast<char>('1' + (casee / 8));
    return string{ col, rng };
}

string coupVersUCI(int coup) {
    if (coup == 0) return "0000";

    string resultat = caseVersUCI(getFrom(coup)) + caseVersUCI(getTo(coup));
    switch (getPromo(coup)) {
    case DAME:     resultat += 'q'; break;
    case TOUR:     resultat += 'r'; break;
    case FOU:      resultat += 'b'; break;
    case CAVALIER: resultat += 'n'; break;
    default: break;
    }
    return resultat;
}

string construirePVUCI(int profondeur) {
    if (profondeur <= 0) return "";

    genererTousLesCoups();
    filtrerCoupsLegaux();
    const int nb = moveCount;
    if (nb == 0) return "";

    int moves[MAX_MOVES];
    memcpy(moves, moveList, nb * sizeof(int));

    const U64 cle = zobristActuel;
    const int index = static_cast<int>(cle & masqueTTActif);
    const TTEntry& entree = transpositionTable[index];
    if (entree.cle != cle || entree.demiCoups != compteurCinquante ||
        entree.meilleurCoup == 0 || !coupLegalPresent(entree.meilleurCoup, moves, nb)) {
        return "";
    }

    const int coup = entree.meilleurCoup;
    const string uci = coupVersUCI(coup);
    PositionSauvegardee sauvegarde = sauvegarderPosition();
    makeMove(coup, false);
    const string suite = construirePVUCI(profondeur - 1);
    restaurerPosition(sauvegarde);
    return suite.empty() ? uci : uci + " " + suite;
}

extern "C" __declspec(dllexport) const char* GetPVUCI()
{
    // This accessor is safe during search: it returns the last fully completed
    // iterative-deepening PV rather than reconstructing a line from the mutable
    // board on the caller's thread.
    static string pv = "";
    std::lock_guard<std::mutex> verrou(mutexProgressionRecherche);
    pv = progressionRecherche.pvUci;
    return pv.c_str();
}

extern "C" __declspec(dllexport) void GetSearchProgress(
    int* profondeurEnCours,
    int* profondeurTerminee,
    int* score,
    unsigned long long* noeuds,
    long long* tempsMs,
    char* meilleurCoupUci,
    int tailleMeilleurCoup,
    char* pvUci,
    int taillePv,
    int* rechercheActive)
{
    std::lock_guard<std::mutex> verrou(mutexProgressionRecherche);

    if (profondeurEnCours) *profondeurEnCours = progressionRecherche.profondeurEnCours;
    if (profondeurTerminee) *profondeurTerminee = progressionRecherche.profondeurTerminee;
    if (score) *score = progressionRecherche.score;
    if (noeuds) *noeuds = static_cast<unsigned long long>(progressionRecherche.noeuds);
    if (tempsMs) *tempsMs = progressionRecherche.tempsMs;
    if (rechercheActive) *rechercheActive = progressionRecherche.active ? 1 : 0;

    copierTexteProgression(coupVersUCI(progressionRecherche.meilleurCoup),
        meilleurCoupUci, tailleMeilleurCoup);
    copierTexteProgression(progressionRecherche.pvUci, pvUci, taillePv);
}

extern "C" __declspec(dllexport) const char* GetMeilleurCoupUCI(int profondeur)
{
    static string resultat = "";
    resultat = coupVersUCI(chercherMeilleurCoup(profondeur, false));
    return resultat.c_str();
}

void reinitialiserEtatPosition(bool activerLivreOuverture)
{
    initialiserPlateau();
    zobristActuel = calculerZobrist();
    historiqueAnnuler.clear();
    historiquePositions.push_back(positionEnString());
    historiqueHashes.push_back(zobristActuel);
    noeudsComptes = 0;
    derniereProfondeurTerminee = 0;
    dernierScoreRecherche = 0;
    dernierTempsRechercheMs = 0;
    stopRecherche.store(false, std::memory_order_release);
    viderProgressionRecherche();

    if (activerLivreOuverture) {
        choisirOuverture();
    }
    else {
        ouvertureChoisie = -1;
        positionDansLivre = 0;
        horsLivre = true;
    }
}

extern "C" __declspec(dllexport) void InitialiserJeu()
{
    static bool noyauInitialise = false;
    if (!noyauInitialise) {
        initialiserZobrist();
        initialiserMagicBitboards();
        noyauInitialise = true;
    }

    if (!aleaInitialise) initialiserGenerateurAleatoire();
    configurerTailleHashMB(64);
    reinitialiserHeuristiques();
    reinitialiserEtatPosition(true);
}

// UCI repeatedly loads start positions.  This reset deliberately preserves the
// transposition table and search heuristics; only ucinewgame or Clear Hash
// should discard accumulated cache information.
extern "C" __declspec(dllexport) void ReinitialiserPosition()
{
    reinitialiserEtatPosition(false);
}

extern "C" __declspec(dllexport) void ViderTableTransposition()
{
    viderTableTransposition();
}

extern "C" __declspec(dllexport) void SetTailleHashMB(int megabytes)
{
    configurerTailleHashMB(megabytes);
}

extern "C" __declspec(dllexport) int GetTailleHashMB()
{
    return tailleHashActiveMB;
}

extern "C" __declspec(dllexport) int GetTailleHashMaximumMB()
{
    return tailleHashMaximumMB();
}
// UI board data is exposed as one consistent snapshot.  A refresh therefore
// needs one native call instead of 64 independent GetPieceAt calls, and every
// square is guaranteed to come from the same position state.
extern "C" __declspec(dllexport) int GetBoardSnapshot(
    unsigned char* cases,
    int maxCases,
    int* sideToMove,
    int* castlingRights,
    int* enPassantDisplaySquare,
    int* halfmoveClock,
    int* fullmoveNumber)
{
    const RepresentationPlateau vue = representationPlateau();
    int written = 0;
    if (cases != nullptr && maxCases > 0) {
        const int limite = (std::min)(maxCases, 64);
        for (int index = 0; index < limite; ++index) {
            const int row = index / 8;       // display row: rank 8 to rank 1
            const int col = index % 8;
            const int casee = (7 - row) * 8 + col;
            cases[index] = vue.codeCase(casee);
            ++written;
        }
    }

    if (sideToMove != nullptr) *sideToMove = whiteTurn ? BLANC : NOIR;
    if (castlingRights != nullptr) {
        int rights = 0;
        if (droitRoqueBlancPetit()) rights |= 1;
        if (droitRoqueBlancGrand()) rights |= 2;
        if (droitRoqueNoirPetit()) rights |= 4;
        if (droitRoqueNoirGrand()) rights |= 8;
        *castlingRights = rights;
    }
    if (enPassantDisplaySquare != nullptr) {
        *enPassantDisplaySquare = caseEnPassant < 0
            ? -1
            : (7 - (caseEnPassant / 8)) * 8 + (caseEnPassant % 8);
    }
    if (halfmoveClock != nullptr) *halfmoveClock = compteurCinquante;
    if (fullmoveNumber != nullptr) *fullmoveNumber = numeroCoupComplet;
    return written;
}

extern "C" __declspec(dllexport) int GetPieceAt(int row, int col)
{
    if (row < 0 || row >= 8 || col < 0 || col >= 8) return CASE_VIDE;
    const int casee = (7 - row) * 8 + col;
    return representationPlateau().codeCase(casee);
}

extern "C" __declspec(dllexport) bool VerifierRepresentationPlateau()
{
    return representationPlateauValide();
}

extern "C" __declspec(dllexport) bool CoteAuTraitEnEchec()
{
    return roiEnEchec(whiteTurn);
}
extern "C" __declspec(dllexport) bool JouerCoup(int fromRow, int fromCol, int toRow, int toCol)
{
    int from = (7 - fromRow) * 8 + fromCol;
    int to = (7 - toRow) * 8 + toCol;
    genererTousLesCoups();
    filtrerCoupsLegaux();
    for (int i = 0; i < moveCount; i++)
    {
        int m = moveList[i];
        if (getFrom(m) == from && getTo(m) == to)
        {
            string alg = moveEnAlgebrique(m);
            makeMove(m);
            mettreAJourLivre(alg);
            return true;
        }
    }
    return false;
}
extern "C" __declspec(dllexport) bool JouerCoupAvecPromotion(
    int fromRow, int fromCol, int toRow, int toCol, int promotion)
{
    int from = (7 - fromRow) * 8 + fromCol;
    int to = (7 - toRow) * 8 + toCol;
    genererTousLesCoups();
    filtrerCoupsLegaux();
    for (int i = 0; i < moveCount; i++)
    {
        int m = moveList[i];
        if (getFrom(m) == from && getTo(m) == to)
        {
            if (getPromo(m) != VIDE_P)
            {
                if (getPromo(m) == promotion)
                {
                    const string alg = moveEnAlgebrique(m);
                    makeMove(m);
                    mettreAJourLivre(alg);
                    return true;
                }
            }
            else
            {
                const string alg = moveEnAlgebrique(m);
                makeMove(m);
                mettreAJourLivre(alg);
                return true;
            }
        }
    }
    return false;
}
extern "C" __declspec(dllexport) bool EstPromotion(
    int fromRow, int fromCol, int toRow, int toCol)
{
    int from = (7 - fromRow) * 8 + fromCol;
    int to = (7 - toRow) * 8 + toCol;
    genererTousLesCoups();
    filtrerCoupsLegaux();
    for (int i = 0; i < moveCount; i++)
    {
        int m = moveList[i];
        if (getFrom(m) == from && getTo(m) == to && getPromo(m) != VIDE_P)
            return true;
    }
    return false;
}
extern "C" __declspec(dllexport)
bool WhiteTurn()
{
    return whiteTurn;
}
extern "C" __declspec(dllexport) void JouerCoupIA(int profondeur)
{
    // A single book continuation is safe to play directly.  When multiple
    // book continuations exist and strict variety is enabled, do not draw a
    // random book move: perform a regular root search and permit variation
    // only among moves that satisfy the centipawn tolerance.
    const bool comparerBranchesLivre =
        dansFenetreAleaOuverture() && nombreCoupsLivreDistincts() > 1;

    if (!comparerBranchesLivre) {
        const string coupLivre = prochainCoupLivre();
        if (!coupLivre.empty())
        {
            genererTousLesCoups();
            filtrerCoupsLegaux();
            for (int i = 0; i < moveCount; i++)
            {
                string alg = moveEnAlgebrique(moveList[i]);
                string alg2 = alg, c2 = coupLivre;
                alg2.erase(remove(alg2.begin(), alg2.end(), '+'), alg2.end());
                alg2.erase(remove(alg2.begin(), alg2.end(), '#'), alg2.end());
                c2.erase(remove(c2.begin(), c2.end(), '+'), c2.end());
                c2.erase(remove(c2.begin(), c2.end(), '#'), c2.end());
                if (alg2 == c2)
                {
                    makeMove(moveList[i]);
                    mettreAJourLivre(alg);
                    return;
                }
            }
            horsLivre = true;
        }
    }

    const int coup = chercherMeilleurCoup(profondeur, dansFenetreAleaOuverture());
    if (coup != 0 && !stopRecherche.load(std::memory_order_acquire)) {
        makeMove(coup);
        actualiserEtatLivreOuverture();
    }
}
extern "C" __declspec(dllexport) int GetCoupsLegaux(
    int fromRow, int fromCol, int* toSquares, int maxSize)
{
    int from = (7 - fromRow) * 8 + fromCol;

    genererTousLesCoups();
    filtrerCoupsLegaux();

    int count = 0;
    for (int i = 0; i < moveCount && count < maxSize; i++)
    {
        int m = moveList[i];
        if (getFrom(m) == from)
        {
            int toSquare = getTo(m);
            int toRow = 7 - (toSquare / 8);
            int toCol = toSquare % 8;

            bool dejaPris = false;
            for (int j = 0; j < count; j++)
                if (toSquares[j] == toRow * 8 + toCol)
                {
                    dejaPris = true; break;
                }

            if (!dejaPris)
                toSquares[count++] = toRow * 8 + toCol;
        }
    }
    return count;
}

extern "C" __declspec(dllexport) void GetDernierCoup(
    int* fromRow, int* fromCol, int* toRow, int* toCol)
{
    if (dernierFrom == -1) {
        *fromRow = *fromCol = *toRow = *toCol = -1;
        return;
    }
    *fromRow = 7 - (dernierFrom / 8);
    *fromCol = dernierFrom % 8;
    *toRow = 7 - (dernierTo / 8);
    *toCol = dernierTo % 8;
}

extern "C" __declspec(dllexport) const char* GetFEN()
{
    static string fen = "";
    fen = "";
    for (int rang = 7; rang >= 0; rang--)
    {
        int vides = 0;
        for (int col = 0; col < 8; col++)
        {
            int casee = rang * 8 + col;
            U64 bit = (1ULL << casee);
            char c = 0;
            if (PB & bit) c = 'P';
            else if (TB & bit) c = 'R';
            else if (CB & bit) c = 'N';
            else if (FB & bit) c = 'B';
            else if (DB & bit) c = 'Q';
            else if (RB & bit) c = 'K';
            else if (PN & bit) c = 'p';
            else if (TN & bit) c = 'r';
            else if (CN & bit) c = 'n';
            else if (FN & bit) c = 'b';
            else if (DN & bit) c = 'q';
            else if (RN & bit) c = 'k';

            if (c == 0)
            {
                vides++;
            }
            else
            {
                if (vides > 0)
                {
                    fen += to_string(vides);
                    vides = 0;
                }
                fen += c;
            }
        }
        if (vides > 0)
            fen += to_string(vides);
        if (rang > 0)
            fen += '/';
    }
    fen += whiteTurn ? " w " : " b ";
    string roque = "";
    if (droitRoqueBlancPetit()) roque += 'K';
    if (droitRoqueBlancGrand()) roque += 'Q';
    if (droitRoqueNoirPetit())  roque += 'k';
    if (droitRoqueNoirGrand())  roque += 'q';
    if (roque.empty()) roque = "-";
    fen += roque;
    if (caseEnPassant < 0 || caseEnPassant >= 64)
    {
        // The normal sentinel is -1.  Treat any invalid value as no
        // en-passant target instead of producing malformed FEN text.
        fen += " -";
    }
    else
    {
        fen += " ";
        fen += caseVersUCI(caseEnPassant);
    }
    fen += " " + to_string(compteurCinquante);
    fen += " " + to_string(numeroCoupComplet);
    return fen.c_str();
}

bool chargerFEN(const char* fen) {
    if (fen == nullptr)
        return false;

    std::istringstream input(fen);
    string boardField, sideField, castlingField, epField, halfmoveField, fullmoveField, extraField;
    if (!(input >> boardField >> sideField >> castlingField >> epField >> halfmoveField >> fullmoveField))
        return false;
    if (input >> extraField)
        return false;

    auto parseNonNegativeInt = [](const string& text, int minimum, int& value) -> bool {
        if (text.empty()) return false;
        long long parsed = 0;
        for (char c : text) {
            if (c < '0' || c > '9') return false;
            parsed = parsed * 10 + (c - '0');
            if (parsed > std::numeric_limits<int>::max()) return false;
        }
        if (parsed < minimum) return false;
        value = static_cast<int>(parsed);
        return true;
    };

    int nouveauCompteurCinquante = 0;
    int nouveauNumeroCoupComplet = 1;
    if (!parseNonNegativeInt(halfmoveField, 0, nouveauCompteurCinquante) ||
        !parseNonNegativeInt(fullmoveField, 1, nouveauNumeroCoupComplet)) {
        return false;
    }

    U64 nouveauPB = 0, nouveauTB = 0, nouveauCB = 0, nouveauFB = 0, nouveauDB = 0, nouveauRB = 0;
    U64 nouveauPN = 0, nouveauTN = 0, nouveauCN = 0, nouveauFN = 0, nouveauDN = 0, nouveauRN = 0;

    int rang = 7;
    int col = 0;
    int slashCount = 0;
    for (char c : boardField) {
        if (c == '/') {
            if (col != 8 || rang == 0) return false;
            --rang;
            col = 0;
            ++slashCount;
            continue;
        }
        if (c >= '1' && c <= '8') {
            col += c - '0';
            if (col > 8) return false;
            continue;
        }
        if (col >= 8) return false;

        U64 bit = 1ULL << (rang * 8 + col);
        switch (c) {
        case 'P': nouveauPB |= bit; break;
        case 'R': nouveauTB |= bit; break;
        case 'N': nouveauCB |= bit; break;
        case 'B': nouveauFB |= bit; break;
        case 'Q': nouveauDB |= bit; break;
        case 'K': nouveauRB |= bit; break;
        case 'p': nouveauPN |= bit; break;
        case 'r': nouveauTN |= bit; break;
        case 'n': nouveauCN |= bit; break;
        case 'b': nouveauFN |= bit; break;
        case 'q': nouveauDN |= bit; break;
        case 'k': nouveauRN |= bit; break;
        default: return false;
        }
        ++col;
    }
    if (rang != 0 || col != 8 || slashCount != 7)
        return false;
    if (popcount(nouveauRB) != 1 || popcount(nouveauRN) != 1)
        return false;

    bool nouveauWhiteTurn;
    if (sideField == "w") nouveauWhiteTurn = true;
    else if (sideField == "b") nouveauWhiteTurn = false;
    else return false;

    // Default to no rights. Individual FEN letters enable only the right they name.
    bool nouveauRoiBlancBouge = true;
    bool nouveauRoiNoirBouge = true;
    bool nouvelleTourBlancGaucheBouge = true;
    bool nouvelleTourBlancDroiteBouge = true;
    bool nouvelleTourNoirGaucheBouge = true;
    bool nouvelleTourNoirDroiteBouge = true;

    if (castlingField != "-") {
        bool seenK = false, seenQ = false, seenk = false, seenq = false;
        for (char c : castlingField) {
            switch (c) {
            case 'K':
                if (seenK || !(nouveauRB & (1ULL << 4)) || !(nouveauTB & (1ULL << 7))) return false;
                seenK = true; nouveauRoiBlancBouge = false; nouvelleTourBlancDroiteBouge = false; break;
            case 'Q':
                if (seenQ || !(nouveauRB & (1ULL << 4)) || !(nouveauTB & (1ULL << 0))) return false;
                seenQ = true; nouveauRoiBlancBouge = false; nouvelleTourBlancGaucheBouge = false; break;
            case 'k':
                if (seenk || !(nouveauRN & (1ULL << 60)) || !(nouveauTN & (1ULL << 63))) return false;
                seenk = true; nouveauRoiNoirBouge = false; nouvelleTourNoirDroiteBouge = false; break;
            case 'q':
                if (seenq || !(nouveauRN & (1ULL << 60)) || !(nouveauTN & (1ULL << 56))) return false;
                seenq = true; nouveauRoiNoirBouge = false; nouvelleTourNoirGaucheBouge = false; break;
            default:
                return false;
            }
        }
    }

    int nouvelleCaseEnPassant = -1;
    if (epField != "-") {
        if (epField.size() != 2 || epField[0] < 'a' || epField[0] > 'h' ||
            (epField[1] != '3' && epField[1] != '6')) {
            return false;
        }
        const int epCol = epField[0] - 'a';
        const int epRang = epField[1] - '1';
        nouvelleCaseEnPassant = epRang * 8 + epCol;
        const U64 epBit = 1ULL << nouvelleCaseEnPassant;
        if ((nouveauPB | nouveauTB | nouveauCB | nouveauFB | nouveauDB | nouveauRB |
             nouveauPN | nouveauTN | nouveauCN | nouveauFN | nouveauDN | nouveauRN) & epBit) {
            return false;
        }
        // The target rank and pawn behind it must be consistent with the side to move.
        if (nouveauWhiteTurn) {
            if (epRang != 5 || !(nouveauPN & (1ULL << (nouvelleCaseEnPassant - 8)))) return false;
        }
        else {
            if (epRang != 2 || !(nouveauPB & (1ULL << (nouvelleCaseEnPassant + 8)))) return false;
        }
    }

    // Commit only after all FEN fields have been validated.
    PB = nouveauPB; TB = nouveauTB; CB = nouveauCB; FB = nouveauFB; DB = nouveauDB; RB = nouveauRB;
    PN = nouveauPN; TN = nouveauTN; CN = nouveauCN; FN = nouveauFN; DN = nouveauDN; RN = nouveauRN;
    whiteTurn = nouveauWhiteTurn;
    roiBlancBouge = nouveauRoiBlancBouge;
    roiNoirBouge = nouveauRoiNoirBouge;
    tourBlancGaucheBouge = nouvelleTourBlancGaucheBouge;
    tourBlancDroiteBouge = nouvelleTourBlancDroiteBouge;
    tourNoirGaucheBouge = nouvelleTourNoirGaucheBouge;
    tourNoirDroiteBouge = nouvelleTourNoirDroiteBouge;
    caseEnPassant = nouvelleCaseEnPassant;
    compteurCinquante = nouveauCompteurCinquante;
    numeroCoupComplet = nouveauNumeroCoupComplet;
    dernierFrom = -1;
    dernierTo = -1;
    historiquePGN.clear();
    historiquePositions.clear();
    historiqueHashes.clear();
    historiqueAnnuler.clear();
    // A loaded FEN is an independent position, not a continuation of a
    // randomly selected opening-book line.
    positionDansLivre = 0;
    horsLivre = true;
    zobristActuel = calculerZobrist();
    historiquePositions.push_back(positionEnString());
    historiqueHashes.push_back(zobristActuel);
    derniereProfondeurTerminee = 0;
    dernierScoreRecherche = 0;
    dernierTempsRechercheMs = 0;
    viderProgressionRecherche();
    return true;
}

extern "C" __declspec(dllexport) bool SetFEN(const char* fen)
{
    return chargerFEN(fen);
}


extern "C" __declspec(dllexport) const char* GetPGN()
{
    static string pgn = "";
    pgn = "";
    pgn += "[White \"Player\"]\n";
    pgn += "[Black \"Engine\"]\n";
    pgn += "[Result \"*\"]\n\n";
    for (int i = 0; i < (int)historiquePGN.size(); i++)
    {
        if (i % 2 == 0)
            pgn += to_string(i / 2 + 1) + ". ";
        pgn += historiquePGN[i] + " ";
    }
    return pgn.c_str();
}

extern "C" __declspec(dllexport) bool JouerCoupAlgebrique(const char* notation)
{
    string s(notation);
    genererTousLesCoups();
    filtrerCoupsLegaux();
    for (int i = 0; i < moveCount; i++)
    {
        int m = moveList[i];
        string alg = moveEnAlgebrique(m);
        string s2 = s;
        s2.erase(remove(s2.begin(), s2.end(), '+'), s2.end());
        s2.erase(remove(s2.begin(), s2.end(), '#'), s2.end());
        string alg2 = alg;
        alg2.erase(remove(alg2.begin(), alg2.end(), '+'), alg2.end());
        alg2.erase(remove(alg2.begin(), alg2.end(), '#'), alg2.end());
        if (alg2 == s2)
        {
            makeMove(m);
            actualiserEtatLivreOuverture();
            return true;
        }
    }
    return false;
}

// دالة Perft الأساسية — تعد الأوضاع بعمق معين
U64 perft(int profondeur)
{
    if (profondeur == 0) return 1;

    genererTousLesCoups();
    filtrerCoupsLegaux();

    U64 noeuds = 0;
    int nb = moveCount;
    int moves[512];
    memcpy(moves, moveList, nb * sizeof(int));

    for (int i = 0; i < nb; i++)
    {
        PositionSauvegardee sauvegarde = sauvegarderPosition();
        makeMove(moves[i], false);
        noeuds += perft(profondeur - 1);
        restaurerPosition(sauvegarde);
    }

    return noeuds;
}

extern "C" __declspec(dllexport) void PerftDivide(int profondeur, char* resultat, int taille)
{
    genererTousLesCoups();
    filtrerCoupsLegaux();
    string s = "";
    U64 total = 0;
    int nb = moveCount;
    int moves[512];
    memcpy(moves, moveList, nb * sizeof(int));
    for (int i = 0; i < nb; i++)
    {
        PositionSauvegardee sauvegarde = sauvegarderPosition();
        makeMove(moves[i], false);
        U64 noeuds = perft(profondeur - 1);
        restaurerPosition(sauvegarde);
        string alg = moveEnAlgebrique(moves[i]);
        s += alg + ": " + to_string(noeuds) + "\n";
        total += noeuds;
    }

    s += "\nTotal: " + to_string(total);
    if (resultat == nullptr || taille <= 0) return;
    const size_t count = (std::min)(static_cast<size_t>(taille - 1), s.size());
    memcpy(resultat, s.data(), count);
    resultat[count] = '\0';
}

extern "C" __declspec(dllexport) unsigned long long PerftSimple(int profondeur)
{
    return perft(profondeur);
}

extern "C" __declspec(dllexport) int GetEvaluation()
{
    return evaluer();
}
extern "C" __declspec(dllexport) int GetNoeuds() {
    return static_cast<int>((std::min<U64>)(noeudsComptes, static_cast<U64>(std::numeric_limits<int>::max())));
}

extern "C" __declspec(dllexport) unsigned long long GetNoeuds64() {
    return static_cast<unsigned long long>(noeudsComptes);
}
extern "C" __declspec(dllexport) const char* GetNomOuverture()
{
    if (ouvertureChoisie < 0 || horsLivre)
        return "Hors livre";

    return OPENING_BOOK[ouvertureChoisie].nom;
}



extern "C" __declspec(dllexport) bool AnnulerDernierCoup()
{
    if (historiqueAnnuler.empty()) return false;

    PositionSauvegardee p = historiqueAnnuler.back();
    historiqueAnnuler.pop_back();
    restaurerPosition(p);

   
    if (!historiquePGN.empty())
        historiquePGN.pop_back();
    if (!historiquePositions.empty())
        historiquePositions.pop_back();

    // restaurerPosition() also restored the hash-history length saved before
    // the move, so repetition context is consistent after undo.
    actualiserEtatLivreOuverture();
    return true;
}

extern "C" __declspec(dllexport) int TailleHistorique()
{
    return (int)historiqueAnnuler.size();
}
extern "C" __declspec(dllexport) void SetUseTT(bool use) {
    useTT = use;
}
extern "C" __declspec(dllexport) void SetUseMoveOrdering(bool use) {
    useMoveOrdering = use;
}
extern "C" __declspec(dllexport) void SetUsePVS(bool use) {
    usePVS = use;
}
extern "C" __declspec(dllexport) void SetUseLMR(bool use) {
    useLMR = use;
}
extern "C" __declspec(dllexport) void SetUseAspirationWindows(bool use) {
    useAspirationWindows = use;
}

// Opening variety controls.  Benchmark callers should disable both book and
// variety so repeated matches start from identical, reproducible conditions.
extern "C" __declspec(dllexport) void SetUseOpeningBook(bool use) {
    utiliserLivreOuverture = use;
    actualiserEtatLivreOuverture();
}

extern "C" __declspec(dllexport) bool GetUseOpeningBook() {
    return utiliserLivreOuverture;
}

extern "C" __declspec(dllexport) void SetOpeningRandomnessEnabled(bool use) {
    aleaOuvertureActive = use;
}

extern "C" __declspec(dllexport) bool GetOpeningRandomnessEnabled() {
    return aleaOuvertureActive;
}

extern "C" __declspec(dllexport) void SetOpeningRandomnessPlies(int demiCoups) {
    aleaOuvertureDemiCoups = std::clamp(demiCoups, 0, 40);
}

extern "C" __declspec(dllexport) int GetOpeningRandomnessPlies() {
    return aleaOuvertureDemiCoups;
}

extern "C" __declspec(dllexport) void SetOpeningRandomnessMarginCp(int centipawns) {
    aleaOuvertureMargeCp = std::clamp(centipawns, 0, 250);
}

extern "C" __declspec(dllexport) int GetOpeningRandomnessMarginCp() {
    return aleaOuvertureMargeCp;
}

extern "C" __declspec(dllexport) void SetOpeningRandomnessAlternativeChancePercent(int percent) {
    aleaOuvertureChanceAlternativePourcent = std::clamp(percent, 0, 100);
}

extern "C" __declspec(dllexport) int GetOpeningRandomnessAlternativeChancePercent() {
    return aleaOuvertureChanceAlternativePourcent;
}

extern "C" __declspec(dllexport) void SetOpeningRandomnessMaxAlternatives(int maximum) {
    aleaOuvertureMaxAlternatives = std::clamp(maximum, 1, 12);
}

extern "C" __declspec(dllexport) void SetRandomSeed(unsigned long long graine) {
    initialiserGenerateurAleatoire(static_cast<U64>(graine));
}

extern "C" __declspec(dllexport) unsigned long long GetRandomSeed() {
    return static_cast<unsigned long long>(graineAleatoire);
}
extern "C" __declspec(dllexport) unsigned long long GetTTSondages() {
    return static_cast<unsigned long long>(ttSondages);
}
extern "C" __declspec(dllexport) unsigned long long GetTTTouches() {
    return static_cast<unsigned long long>(ttTouches);
}
extern "C" __declspec(dllexport) unsigned long long GetTTCoupures() {
    return static_cast<unsigned long long>(ttCoupures);
}
extern "C" __declspec(dllexport) unsigned long long GetPVSRecherches() {
    return static_cast<unsigned long long>(pvsRecherches);
}
extern "C" __declspec(dllexport) unsigned long long GetLMRReductions() {
    return static_cast<unsigned long long>(lmrReductions);
}
extern "C" __declspec(dllexport) unsigned long long GetAspirationRelances() {
    return static_cast<unsigned long long>(aspirationRelances);
}

extern "C" __declspec(dllexport) int IsGameOver()
{
    genererTousLesCoups();
    filtrerCoupsLegaux();

    if (moveCount > 0)
    {


        if (materielInsuffisant()) return 3;
        if (repetitionTriple())    return 4;
        if (compteurCinquante >= 100) return 5;
        return 0;
    }

    if (roiEnEchec(whiteTurn)) return 1;
    else                       return 2;
}