// Prevent the Windows SDK min/max macros from colliding with std::min/std::max.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#ifdef min
#undef min
#endif

#ifdef max
#undef max
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <climits>
#include <cstdint>
#include <iostream>
#include <limits>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using FnInit = void(__cdecl*)();
using FnResetPosition = void(__cdecl*)();
using FnSetFen = bool(__cdecl*)(const char*);
using FnPlayMove = bool(__cdecl*)(int, int, int, int);
using FnPlayPromotion = bool(__cdecl*)(int, int, int, int, int);
using FnWhiteTurn = bool(__cdecl*)();
using FnSetTimeLimit = void(__cdecl*)(int);
using FnPrepareSearch = void(__cdecl*)();
using FnStopSearch = void(__cdecl*)();
using FnBestMove = const char* (__cdecl*)(int);
using FnGetInt = int(__cdecl*)();
using FnGetLongLong = long long(__cdecl*)();
using FnGetUnsignedLongLong = unsigned long long(__cdecl*)();
using FnGetString = const char* (__cdecl*)();
using FnClearHash = void(__cdecl*)();
using FnSetHashSize = void(__cdecl*)(int);
using FnSetBool = void(__cdecl*)(bool);

HMODULE g_dll = nullptr;
FnInit g_init = nullptr;
FnResetPosition g_resetPosition = nullptr;
FnSetFen g_setFen = nullptr;
FnPlayMove g_playMove = nullptr;
FnPlayPromotion g_playPromotion = nullptr;
FnWhiteTurn g_whiteTurn = nullptr;
FnSetTimeLimit g_setTimeLimit = nullptr;
FnPrepareSearch g_prepareSearch = nullptr;
FnStopSearch g_stopSearch = nullptr;
FnBestMove g_getBestMove = nullptr;
FnGetInt g_getDepth = nullptr;
FnGetInt g_getScore = nullptr;
FnGetLongLong g_getTimeMs = nullptr;
FnGetUnsignedLongLong g_getNodes = nullptr;
FnGetString g_getPvUci = nullptr;
FnClearHash g_clearHash = nullptr;
FnSetHashSize g_setHashSize = nullptr;
FnGetInt g_getHashSize = nullptr;
FnGetInt g_getHashMaximum = nullptr;
FnSetBool g_setUsePvs = nullptr;
FnSetBool g_setUseLmr = nullptr;
FnSetBool g_setUseAspirationWindows = nullptr;

std::thread g_searchThread;
std::atomic_bool g_searchRunning{ false };
std::mutex g_outputMutex;
int g_moveOverheadMs = 30;

constexpr int kDefaultDepth = 20;
constexpr int kMaximumSearchMs = 24 * 60 * 60 * 1000;
constexpr int kMateScore = 900000;
constexpr int kMateThreshold = 899000;

void writeLine(const std::string& line) {
    std::lock_guard<std::mutex> lock(g_outputMutex);
    std::cout << line << '\n' << std::flush;
}

std::string trim(const std::string& input) {
    const auto first = input.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = input.find_last_not_of(" \t\r\n");
    return input.substr(first, last - first + 1);
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::vector<std::string> split(const std::string& line) {
    std::istringstream stream(line);
    std::vector<std::string> tokens;
    std::string token;
    while (stream >> token) tokens.push_back(token);
    return tokens;
}

bool parseInt(const std::string& text, int& value) {
    try {
        size_t consumed = 0;
        const long long parsed = std::stoll(text, &consumed, 10);
        if (consumed != text.size() || parsed < INT_MIN || parsed > INT_MAX) {
            return false;
        }
        value = static_cast<int>(parsed);
        return true;
    }
    catch (...) {
        return false;
    }
}

bool parseBool(const std::string& text, bool& value) {
    const std::string normalized = lower(trim(text));
    if (normalized == "true" || normalized == "1" || normalized == "on") {
        value = true;
        return true;
    }
    if (normalized == "false" || normalized == "0" || normalized == "off") {
        value = false;
        return true;
    }
    return false;
}

std::string executableDirectory() {
    char path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return {};

    std::string result(path, length);
    const size_t separator = result.find_last_of("\\/");
    return separator == std::string::npos ? std::string() : result.substr(0, separator + 1);
}

template <typename T>
bool loadExport(T& target, const char* name) {
    target = reinterpret_cast<T>(GetProcAddress(g_dll, name));
    return target != nullptr;
}

bool loadDll() {
    const std::string besideExecutable = executableDirectory() + "ChessDLL.dll";
    g_dll = LoadLibraryA(besideExecutable.c_str());
    if (!g_dll) {
        g_dll = LoadLibraryA("ChessDLL.dll");
    }
    if (!g_dll) return false;

    const bool valid =
        loadExport(g_init, "InitialiserJeu") &&
        loadExport(g_resetPosition, "ReinitialiserPosition") &&
        loadExport(g_setFen, "SetFEN") &&
        loadExport(g_playMove, "JouerCoup") &&
        loadExport(g_playPromotion, "JouerCoupAvecPromotion") &&
        loadExport(g_whiteTurn, "WhiteTurn") &&
        loadExport(g_setTimeLimit, "SetTempsLimite") &&
        loadExport(g_prepareSearch, "PreparerRecherche") &&
        loadExport(g_stopSearch, "StopSearch") &&
        loadExport(g_getBestMove, "GetMeilleurCoupUCI") &&
        loadExport(g_getDepth, "GetDerniereProfondeurRecherche") &&
        loadExport(g_getScore, "GetDernierScoreRecherche") &&
        loadExport(g_getTimeMs, "GetDernierTempsRechercheMs") &&
        loadExport(g_getNodes, "GetNoeuds64") &&
        loadExport(g_getPvUci, "GetPVUCI") &&
        loadExport(g_clearHash, "ViderTableTransposition") &&
        loadExport(g_setHashSize, "SetTailleHashMB") &&
        loadExport(g_getHashSize, "GetTailleHashMB") &&
        loadExport(g_getHashMaximum, "GetTailleHashMaximumMB") &&
        loadExport(g_setUsePvs, "SetUsePVS") &&
        loadExport(g_setUseLmr, "SetUseLMR") &&
        loadExport(g_setUseAspirationWindows, "SetUseAspirationWindows");

    if (!valid) {
        FreeLibrary(g_dll);
        g_dll = nullptr;
    }
    return valid;
}

void stopAndJoinSearch() {
    if (g_searchThread.joinable()) {
        if (g_searchRunning.load(std::memory_order_acquire)) {
            g_stopSearch();
        }
        g_searchThread.join();
    }
    g_searchRunning.store(false, std::memory_order_release);
}

bool validSquare(char file, char rank) {
    return file >= 'a' && file <= 'h' && rank >= '1' && rank <= '8';
}

bool applyUciMove(const std::string& notation, std::string& error) {
    const std::string move = lower(notation);
    if (move.size() != 4 && move.size() != 5) {
        error = "invalid UCI move length: " + notation;
        return false;
    }
    if (!validSquare(move[0], move[1]) || !validSquare(move[2], move[3])) {
        error = "invalid UCI coordinates: " + notation;
        return false;
    }

    const int fromCol = move[0] - 'a';
    const int fromRank = move[1] - '1';
    const int toCol = move[2] - 'a';
    const int toRank = move[3] - '1';
    const int fromRow = 7 - fromRank;
    const int toRow = 7 - toRank;

    if (move.size() == 4) {
        if (!g_playMove(fromRow, fromCol, toRow, toCol)) {
            error = "illegal move: " + notation;
            return false;
        }
        return true;
    }

    int promotion = 0;
    switch (move[4]) {
    case 'q': promotion = 5; break;
    case 'r': promotion = 2; break;
    case 'b': promotion = 4; break;
    case 'n': promotion = 3; break;
    default:
        error = "invalid promotion piece: " + notation;
        return false;
    }

    if (!g_playPromotion(fromRow, fromCol, toRow, toCol, promotion)) {
        error = "illegal promotion move: " + notation;
        return false;
    }
    return true;
}

bool applyPosition(const std::vector<std::string>& tokens, std::string& error) {
    if (tokens.size() < 2) {
        error = "position requires startpos or fen";
        return false;
    }

    size_t index = 1;
    if (tokens[index] == "startpos") {
        g_resetPosition();
        ++index;
    }
    else if (tokens[index] == "fen") {
        ++index;
        if (tokens.size() < index + 6) {
            error = "FEN requires six fields";
            return false;
        }

        std::ostringstream fen;
        for (size_t field = 0; field < 6; ++field) {
            if (field != 0) fen << ' ';
            fen << tokens[index + field];
        }
        if (!g_setFen(fen.str().c_str())) {
            error = "invalid FEN";
            return false;
        }
        index += 6;
    }
    else {
        error = "position requires startpos or fen";
        return false;
    }

    if (index == tokens.size()) return true;
    if (tokens[index] != "moves") {
        error = "unexpected token after position";
        return false;
    }

    ++index;
    for (; index < tokens.size(); ++index) {
        if (!applyUciMove(tokens[index], error)) return false;
    }
    return true;
}

struct SearchRequest {
    int depth = kDefaultDepth;
    int timeMs = 2000;
    bool ignoredNodeLimit = false;
    bool ignoredSearchMoves = false;
};

SearchRequest parseGo(const std::vector<std::string>& tokens) {
    SearchRequest request;
    int wtime = -1;
    int btime = -1;
    int winc = 0;
    int binc = 0;
    int movestogo = 0;
    int movetime = -1;
    bool infinite = false;
    bool hasDepth = false;

    for (size_t i = 1; i < tokens.size(); ++i) {
        const std::string key = tokens[i];
        int value = 0;
        const auto readValue = [&](int& output) -> bool {
            return i + 1 < tokens.size() && parseInt(tokens[++i], output);
        };

        if (key == "depth") {
            if (readValue(value)) {
                request.depth = std::clamp(value, 1, 64);
                hasDepth = true;
            }
        }
        else if (key == "movetime") {
            if (readValue(movetime)) movetime = (std::max)(1, movetime);
        }
        else if (key == "wtime") {
            readValue(wtime);
        }
        else if (key == "btime") {
            readValue(btime);
        }
        else if (key == "winc") {
            readValue(winc);
        }
        else if (key == "binc") {
            readValue(binc);
        }
        else if (key == "movestogo") {
            readValue(movestogo);
        }
        else if (key == "nodes") {
            request.ignoredNodeLimit = readValue(value);
        }
        else if (key == "searchmoves") {
            request.ignoredSearchMoves = true;
            break;
        }
        else if (key == "infinite") {
            infinite = true;
        }
    }

    if (infinite) {
        request.timeMs = kMaximumSearchMs;
        if (!hasDepth) request.depth = 64;
    }
    else if (movetime >= 0) {
        request.timeMs = (std::max)(1, movetime - g_moveOverheadMs);
    }
    else {
        const bool whiteToMove = g_whiteTurn();
        const int remaining = whiteToMove ? wtime : btime;
        const int increment = whiteToMove ? winc : binc;

        if (remaining >= 0) {
            const int moves = movestogo > 0 ? movestogo : 30;
            long long budget = static_cast<long long>(remaining) / (std::max)(1, moves);
            budget += static_cast<long long>((std::max)(0, increment)) * 3 / 4;
            const long long safetyCap = (std::max)(1, static_cast<int>(remaining * 0.90));
            budget = (std::min)(budget, safetyCap);
            request.timeMs = static_cast<int>(std::clamp<long long>(
                budget - g_moveOverheadMs, 1, kMaximumSearchMs));
        }
        else if (hasDepth) {
            // A depth-limited request should not be accidentally interrupted by
            // the normal GUI-style time default.
            request.timeMs = kMaximumSearchMs;
        }
    }

    return request;
}

std::string formatScore(int score) {
    if (std::abs(score) >= kMateThreshold) {
        const int plies = (std::max)(0, kMateScore - std::abs(score));
        const int moves = (std::max)(1, (plies + 1) / 2);
        return "score mate " + std::to_string(score >= 0 ? moves : -moves);
    }
    return "score cp " + std::to_string(score);
}

void startSearch(const SearchRequest& request) {
    stopAndJoinSearch();
    // Preparation happens on the command thread before the worker exists, so a
    // following UCI stop command cannot be overwritten by search start-up.
    g_prepareSearch();
    g_searchRunning.store(true, std::memory_order_release);

    g_searchThread = std::thread([request] {
        g_setTimeLimit(request.timeMs);
        const char* rawBestMove = g_getBestMove(request.depth);
        const std::string bestMove = rawBestMove && *rawBestMove ? rawBestMove : "0000";

        const int depth = g_getDepth();
        const int score = g_getScore();
        const long long timeMs = (std::max)(0LL, g_getTimeMs());
        const unsigned long long nodes = g_getNodes();
        const unsigned long long nps = timeMs > 0
            ? (nodes * 1000ULL) / static_cast<unsigned long long>(timeMs)
            : 0ULL;
        const char* rawPv = g_getPvUci();
        const std::string pv = rawPv ? rawPv : "";

        std::ostringstream info;
        info << "info depth " << depth << ' ' << formatScore(score)
             << " nodes " << nodes << " nps " << nps << " time " << timeMs;
        if (!pv.empty()) info << " pv " << pv;
        writeLine(info.str());
        writeLine("bestmove " + bestMove);
        g_searchRunning.store(false, std::memory_order_release);
    });
}

void handleSetOption(const std::vector<std::string>& tokens) {
    stopAndJoinSearch();

    size_t nameStart = 0;
    for (size_t i = 1; i < tokens.size(); ++i) {
        if (tokens[i] == "name") {
            nameStart = i + 1;
            break;
        }
    }
    if (nameStart == 0 || nameStart >= tokens.size()) {
        writeLine("info string invalid setoption command");
        return;
    }

    size_t valueMarker = tokens.size();
    for (size_t i = nameStart; i < tokens.size(); ++i) {
        if (tokens[i] == "value") {
            valueMarker = i;
            break;
        }
    }

    std::ostringstream nameBuilder;
    for (size_t i = nameStart; i < valueMarker; ++i) {
        if (i != nameStart) nameBuilder << ' ';
        nameBuilder << tokens[i];
    }
    const std::string name = lower(nameBuilder.str());

    std::ostringstream valueBuilder;
    if (valueMarker < tokens.size()) {
        for (size_t i = valueMarker + 1; i < tokens.size(); ++i) {
            if (i != valueMarker + 1) valueBuilder << ' ';
            valueBuilder << tokens[i];
        }
    }
    const std::string valueText = valueBuilder.str();

    if (name == "clear hash") {
        g_clearHash();
        return;
    }

    if (name == "use pvs" || name == "use lmr" || name == "use aspiration windows") {
        bool enabled = false;
        if (!parseBool(valueText, enabled)) {
            writeLine("info string option requires true or false: " + name);
            return;
        }
        if (name == "use pvs") g_setUsePvs(enabled);
        else if (name == "use lmr") g_setUseLmr(enabled);
        else g_setUseAspirationWindows(enabled);
        return;
    }

    int value = 0;
    if (!parseInt(valueText, value)) {
        writeLine("info string option requires an integer value: " + name);
        return;
    }

    if (name == "hash") {
        g_setHashSize(value);
        writeLine("info string hash set to " + std::to_string(g_getHashSize()) + " MB");
    }
    else if (name == "move overhead") {
        g_moveOverheadMs = std::clamp(value, 0, 5000);
    }
    else {
        writeLine("info string unsupported option: " + name);
    }
}

} // namespace

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    if (!loadDll()) {
        std::cerr << "Cannot load ChessDLL.dll or a required integration export." << std::endl;
        return 1;
    }

    g_init();
    g_setHashSize(64);

    std::string line;
    while (std::getline(std::cin, line)) {
        const std::vector<std::string> tokens = split(trim(line));
        if (tokens.empty()) continue;

        const std::string command = tokens[0];
        if (command == "uci") {
            writeLine("id name WinChess");
            writeLine("id author Touil Ghassen, BAZIZ Chafia, BOUAKAZ Ahlem");
            writeLine("option name Hash type spin default 64 min 1 max " + std::to_string(g_getHashMaximum()));
            writeLine("option name Move Overhead type spin default 30 min 0 max 5000");
            writeLine("option name Use PVS type check default true");
            writeLine("option name Use LMR type check default true");
            writeLine("option name Use Aspiration Windows type check default true");
            writeLine("option name Clear Hash type button");
            writeLine("uciok");
        }
        else if (command == "isready") {
            writeLine("readyok");
        }
        else if (command == "ucinewgame") {
            stopAndJoinSearch();
            g_clearHash();
            g_resetPosition();
        }
        else if (command == "setoption") {
            handleSetOption(tokens);
        }
        else if (command == "position") {
            stopAndJoinSearch();
            std::string error;
            if (!applyPosition(tokens, error)) {
                writeLine("info string invalid position command: " + error);
            }
        }
        else if (command == "go") {
            const SearchRequest request = parseGo(tokens);
            if (request.ignoredNodeLimit) {
                writeLine("info string go nodes is not implemented; using time/depth limits");
            }
            if (request.ignoredSearchMoves) {
                writeLine("info string go searchmoves is not implemented; searching all legal moves");
            }
            startSearch(request);
        }
        else if (command == "stop") {
            stopAndJoinSearch();
        }
        else if (command == "ponderhit") {
            // The engine does not implement ponder mode.  A normal timed search
            // is already running, so there is no state change to make here.
        }
        else if (command == "quit") {
            stopAndJoinSearch();
            break;
        }
    }

    stopAndJoinSearch();
    if (g_dll) FreeLibrary(g_dll);
    return 0;
}
