using System;
using System.Runtime.InteropServices;
using System.Text;


internal enum PieceCode : byte
{
    Empty = 0,
    WhitePawn = 1,
    WhiteRook = 2,
    WhiteKnight = 3,
    WhiteBishop = 4,
    WhiteQueen = 5,
    WhiteKing = 6,
    BlackPawn = 7,
    BlackRook = 8,
    BlackKnight = 9,
    BlackBishop = 10,
    BlackQueen = 11,
    BlackKing = 12
}

internal sealed class BoardSnapshot
{
    internal byte[] Squares { get; } = new byte[64];
    internal bool WhiteToMove { get; set; }
    internal int CastlingRights { get; set; }
    internal int EnPassantDisplaySquare { get; set; } = -1;
    internal int HalfmoveClock { get; set; }
    internal int FullmoveNumber { get; set; }

    internal PieceCode PieceAtCanonical(int row, int col) =>
        (PieceCode)Squares[row * 8 + col];
}

/// <summary>
/// A lock-protected snapshot published by the native search thread.  Reading it
/// does not touch the native board, move list, or transposition table, so the
/// WPF DispatcherTimer can safely refresh the analysis panel during a search.
/// </summary>
internal sealed class SearchProgress
{
    internal int CurrentDepth { get; init; }
    internal int CompletedDepth { get; init; }
    internal int Score { get; init; }
    internal ulong Nodes { get; init; }
    internal long ElapsedMilliseconds { get; init; }
    internal string BestMoveUci { get; init; } = "0000";
    internal string PrincipalVariationUci { get; init; } = string.Empty;
    internal bool IsSearching { get; init; }
}

internal static class ChessAPI
{
    private const string DllName = "ChessDLL.dll";

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void InitialiserJeu();

    // Reset only the board and game history.  Unlike InitialiserJeu this keeps
    // the native transposition table available for a subsequent analysis.
    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void ReinitialiserPosition();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void ViderTableTransposition();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetTailleHashMB(int megabytes);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetTailleHashMB();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetTailleHashMaximumMB();

    // Legacy single-square API retained for compatibility. New UI refreshes use
    // GetBoardSnapshot(), which retrieves all 64 piece codes and position
    // metadata atomically through one P/Invoke call.
    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetPieceAt(int row, int col);

    [DllImport(DllName,
        EntryPoint = "GetBoardSnapshot",
        CallingConvention = CallingConvention.Cdecl,
        ExactSpelling = true)]
    private static extern int GetBoardSnapshotNative(
        [Out] byte[] squares,
        int maxSquares,
        out int sideToMove,
        out int castlingRights,
        out int enPassantDisplaySquare,
        out int halfmoveClock,
        out int fullmoveNumber);

    internal static BoardSnapshot GetBoardSnapshot()
    {
        var snapshot = new BoardSnapshot();
        int copied = GetBoardSnapshotNative(
            snapshot.Squares,
            snapshot.Squares.Length,
            out int sideToMove,
            out int castlingRights,
            out int enPassantDisplaySquare,
            out int halfmoveClock,
            out int fullmoveNumber);

        if (copied != snapshot.Squares.Length)
            throw new InvalidOperationException(
                $"Native board snapshot returned {copied} squares; expected 64.");

        snapshot.WhiteToMove = sideToMove == 0;
        snapshot.CastlingRights = castlingRights;
        snapshot.EnPassantDisplaySquare = enPassantDisplaySquare;
        snapshot.HalfmoveClock = halfmoveClock;
        snapshot.FullmoveNumber = fullmoveNumber;
        return snapshot;
    }

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool VerifierRepresentationPlateau();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool CoteAuTraitEnEchec();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool JouerCoup(int fromRow, int fromCol, int toRow, int toCol);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool JouerCoupAvecPromotion(
        int fromRow, int fromCol, int toRow, int toCol, int promotion);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool EstPromotion(int fromRow, int fromCol, int toRow, int toCol);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool WhiteTurn();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int IsGameOver();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetCoupsLegaux(
        int fromRow,
        int fromCol,
        [Out] int[] toSquares,
        int maxSize);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void GetDernierCoup(
        out int fromRow,
        out int fromCol,
        out int toRow,
        out int toCol);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern IntPtr GetFEN();

    internal static string GetFENString() =>
        Marshal.PtrToStringAnsi(GetFEN()) ?? string.Empty;

    [DllImport(DllName,
        CallingConvention = CallingConvention.Cdecl,
        ExactSpelling = true,
        CharSet = CharSet.Ansi)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool SetFEN([MarshalAs(UnmanagedType.LPStr)] string fen);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern IntPtr GetPGN();

    internal static string GetPGNString() =>
        Marshal.PtrToStringAnsi(GetPGN()) ?? string.Empty;

    [DllImport(DllName,
        CallingConvention = CallingConvention.Cdecl,
        ExactSpelling = true,
        CharSet = CharSet.Ansi)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool JouerCoupAlgebrique([MarshalAs(UnmanagedType.LPStr)] string notation);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern IntPtr GetMeilleurCoupUCI(int profondeur);

    internal static string GetMeilleurCoupUCIString(int profondeur) =>
        Marshal.PtrToStringAnsi(GetMeilleurCoupUCI(profondeur)) ?? "0000";

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void JouerCoupIA(int profondeur);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern ulong PerftSimple(int profondeur);

    [DllImport(DllName,
        CallingConvention = CallingConvention.Cdecl,
        ExactSpelling = true,
        CharSet = CharSet.Ansi)]
    internal static extern void PerftDivide(int profondeur, StringBuilder resultat, int taille);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetEvaluation();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetNoeuds();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern ulong GetNoeuds64();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern IntPtr GetNomOuverture();

    internal static string GetNomOuvertureString() =>
        Marshal.PtrToStringAnsi(GetNomOuverture()) ?? string.Empty;

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool AnnulerDernierCoup();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int TailleHistorique();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern IntPtr GetPV();

    internal static string GetPVString() =>
        Marshal.PtrToStringAnsi(GetPV()) ?? string.Empty;

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern IntPtr GetPVUCI();

    internal static string GetPVUCIString() =>
        Marshal.PtrToStringAnsi(GetPVUCI()) ?? string.Empty;

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetTempsLimite(int ms);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void PreparerRecherche();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void StopSearch();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetDerniereProfondeurRecherche();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetDernierScoreRecherche();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern long GetDernierTempsRechercheMs();

    [DllImport(DllName,
        EntryPoint = "GetSearchProgress",
        CallingConvention = CallingConvention.Cdecl,
        ExactSpelling = true,
        CharSet = CharSet.Ansi)]
    private static extern void GetSearchProgressNative(
        out int currentDepth,
        out int completedDepth,
        out int score,
        out ulong nodes,
        out long elapsedMilliseconds,
        [Out] StringBuilder bestMoveUci,
        int bestMoveCapacity,
        [Out] StringBuilder principalVariationUci,
        int principalVariationCapacity,
        out int isSearching);

    internal static SearchProgress GetSearchProgress()
    {
        const int moveCapacity = 16;
        const int pvCapacity = 1024;
        var bestMove = new StringBuilder(moveCapacity);
        var pv = new StringBuilder(pvCapacity);

        GetSearchProgressNative(
            out int currentDepth,
            out int completedDepth,
            out int score,
            out ulong nodes,
            out long elapsedMilliseconds,
            bestMove,
            bestMove.Capacity,
            pv,
            pv.Capacity,
            out int isSearching);

        return new SearchProgress
        {
            CurrentDepth = currentDepth,
            CompletedDepth = completedDepth,
            Score = score,
            Nodes = nodes,
            ElapsedMilliseconds = elapsedMilliseconds,
            BestMoveUci = bestMove.ToString(),
            PrincipalVariationUci = pv.ToString(),
            IsSearching = isSearching != 0
        };
    }

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetUseTT([MarshalAs(UnmanagedType.I1)] bool use);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetUseMoveOrdering([MarshalAs(UnmanagedType.I1)] bool use);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetUsePVS([MarshalAs(UnmanagedType.I1)] bool use);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetUseLMR([MarshalAs(UnmanagedType.I1)] bool use);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetUseAspirationWindows([MarshalAs(UnmanagedType.I1)] bool use);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetUseOpeningBook([MarshalAs(UnmanagedType.I1)] bool use);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool GetUseOpeningBook();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetOpeningRandomnessEnabled([MarshalAs(UnmanagedType.I1)] bool use);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool GetOpeningRandomnessEnabled();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetOpeningRandomnessPlies(int plies);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetOpeningRandomnessPlies();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetOpeningRandomnessMarginCp(int centipawns);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetOpeningRandomnessMarginCp();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetOpeningRandomnessAlternativeChancePercent(int percent);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern int GetOpeningRandomnessAlternativeChancePercent();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetOpeningRandomnessMaxAlternatives(int maximum);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern void SetRandomSeed(ulong seed);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern ulong GetRandomSeed();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern ulong GetTTSondages();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern ulong GetTTTouches();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern ulong GetTTCoupures();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern ulong GetPVSRecherches();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern ulong GetLMRReductions();

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
    internal static extern ulong GetAspirationRelances();
}
