using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Threading;
using System.Threading.Tasks;
using System.Collections.Generic;
using System.IO;
using Microsoft.Win32;
using SharpVectors.Renderers.Wpf;
using SharpVectors.Converters;

namespace ChessGUI
{
    public partial class MainWindow : Window
    {

        private sealed class BoardCoordinate
        {
            internal BoardCoordinate(int row, int col)
            {
                Row = row;
                Col = col;
            }

            internal int Row { get; }
            internal int Col { get; }
        }

        private sealed class BoardTheme
        {
            internal BoardTheme(string name, Color light, Color dark)
            {
                Name = name;
                Light = new SolidColorBrush(light);
                Dark = new SolidColorBrush(dark);
                Light.Freeze();
                Dark.Freeze();
            }

            internal string Name { get; }
            internal SolidColorBrush Light { get; }
            internal SolidColorBrush Dark { get; }
        }

        private readonly Button[,] squares = new Button[8, 8];
        private readonly Dictionary<PieceCode, ImageSource> _pieceSources = new();
        private readonly List<Button> casesEnSurbrillance = new();
        private readonly List<Button> _hintSquares = new();
        private readonly BoardTheme[] _boardThemes =
        {
            new BoardTheme("Classic", Color.FromRgb(240, 217, 181), Color.FromRgb(181, 136, 99)),
            new BoardTheme("Blue", Color.FromRgb(222, 232, 245), Color.FromRgb(112, 145, 181)),
            new BoardTheme("Green", Color.FromRgb(238, 238, 210), Color.FromRgb(118, 150, 86)),
            new BoardTheme("Slate", Color.FromRgb(222, 227, 230), Color.FromRgb(102, 122, 138))
        };

        private BoardSnapshot _boardSnapshot = new();
        private Button? selectedSquare;
        private int selectedRow;
        private int selectedCol;
        private bool whiteIsHuman = true;
        private bool blackIsHuman = false;
        private System.Threading.CancellationTokenSource _cts =
            new System.Threading.CancellationTokenSource();
        private Task _computerLoopTask = Task.CompletedTask;
        private bool _engineThinking = false;
        private bool _boardFlipped = false;
        private int _boardThemeIndex = 0;
        private Button? derniereFrom;
        private Button? derniereTo;
        private int depthWhite = 4;
        private int depthBlack = 4;

        // The timer reads only ChessAPI.GetSearchProgress(), a native snapshot
        // protected by a mutex. It never reads board state while the worker
        // thread owns the engine position.
        private readonly DispatcherTimer _liveAnalysisTimer;
        private Task _analysisTask = Task.CompletedTask;
        private bool _analysisRootWhiteToMove = true;

        // Imported UCI engines are isolated in a child process.  They are used
        // only by the benchmark controller, never by the native board thread.
        private ExternalUciEngine? _externalUciEngine;
        private CancellationTokenSource? _benchmarkCts;
        private Task _benchmarkTask = Task.CompletedTask;
        private bool _benchmarkRunning;
        private int _benchmarkWins;
        private int _benchmarkDraws;
        private int _benchmarkLosses;

        private ContentPresenter? GetPresenter(Button cell)
       {
            var innerGrid = cell.Content as Grid;
            if (innerGrid == null) return null;
            foreach (var child in innerGrid.Children)
                if (child is ContentPresenter cp) return cp;
            return null;
        }
        private SolidColorBrush CouleurCase(int displayRow, int displayCol)
        {
            BoardTheme theme = _boardThemes[_boardThemeIndex];
            return ((displayRow + displayCol) % 2 == 0) ? theme.Light : theme.Dark;
        }

        private BoardCoordinate CoordinateOf(Button cell) => (BoardCoordinate)cell.Tag;

        // Native row/column coordinates always use White at the bottom.
        // The visual board may be flipped without changing the engine position.
        private (int row, int col) ToEngineCoordinate(int displayRow, int displayCol) =>
            _boardFlipped ? (7 - displayRow, 7 - displayCol) : (displayRow, displayCol);

        private (int row, int col) ToDisplayCoordinate(int engineRow, int engineCol) =>
            _boardFlipped ? (7 - engineRow, 7 - engineCol) : (engineRow, engineCol);

        private Button GetCellForEngineCoordinate(int engineRow, int engineCol)
        {
            var display = ToDisplayCoordinate(engineRow, engineCol);
            return squares[display.row, display.col];
        }

        /// <summary>
        /// Initializes the WinChess main window, board controls,
        /// native chess engine, and live-analysis services.
        /// </summary>
        public MainWindow()
        {
            InitializeComponent();

            _liveAnalysisTimer = new DispatcherTimer(DispatcherPriority.Background)
            {
                Interval = TimeSpan.FromMilliseconds(120)
            };
            _liveAnalysisTimer.Tick += LiveAnalysisTimer_Tick;

            CreerGrid8x8();
            MettreAJourCoordonnees();
            ChessAPI.InitialiserJeu();
            ChessAPI.SetOpeningRandomnessEnabled(ChkOpeningVariety.IsChecked == true);
            ChessAPI.SetOpeningRandomnessPlies((int)SliderOpeningVariety.Value);
            ChessAPI.SetOpeningRandomnessMarginCp((int)SliderOpeningMargin.Value);
            ChessAPI.SetOpeningRandomnessAlternativeChancePercent(
                (int)SliderOpeningAlternativeChance.Value);
            ChessAPI.SetOpeningRandomnessMaxAlternatives(3);
            UpdateOpeningVarietySummary();
            AfficherPiecesDepuisEngine();
            MettreAJourIndicateurTour();
            ResetLiveAnalysisDisplay();
            ComputerTurnIfNeeded();
        }

        /// <inheritdoc />
        protected override void OnClosed(EventArgs e)
        {
            _benchmarkCts?.Cancel();
            ChessAPI.StopSearch();
            if (_externalUciEngine is not null)
            {
                try
                {
                    _externalUciEngine.DisposeAsync().AsTask().GetAwaiter().GetResult();
                }
                catch
                {
                    // Shutdown must not prevent the window from closing.
                }
                _externalUciEngine = null;
            }
            base.OnClosed(e);
        }

        private void CreerGrid8x8()
        {
            for (int i = 0; i < 8; i++)
            {
                BoardGrid.RowDefinitions.Add(new RowDefinition());
                BoardGrid.ColumnDefinitions.Add(new ColumnDefinition());
            }
            for (int row = 0; row < 8; row++)
            {
                for (int col = 0; col < 8; col++)
                {
                    var cell = new Button
                    {
                        Margin = new Thickness(0),
                        Background = CouleurCase(row, col),
                        BorderThickness = new Thickness(0),
                        Padding = new Thickness(0),
                        Tag = new BoardCoordinate(row, col)
                    };
                    cell.Click += Cell_Click;
                    var innerGrid = new Grid();
                    var imgHolder = new ContentPresenter
                    {
                        HorizontalAlignment = HorizontalAlignment.Center,
                        VerticalAlignment = VerticalAlignment.Center,
                        IsHitTestVisible = false
                    };
                    innerGrid.Children.Add(imgHolder);
                    cell.Content = innerGrid;
                    Grid.SetRow(cell, row);
                    Grid.SetColumn(cell, col);
                    BoardGrid.Children.Add(cell);
                    squares[row, col] = cell;
                }
            }
        }

        private void MettreAJourCoordonnees()
        {
            RankCoordinates.ItemsSource = _boardFlipped
                ? new[] { "1", "2", "3", "4", "5", "6", "7", "8" }
                : new[] { "8", "7", "6", "5", "4", "3", "2", "1" };
            FileCoordinates.ItemsSource = _boardFlipped
                ? new[] { "h", "g", "f", "e", "d", "c", "b", "a" }
                : new[] { "a", "b", "c", "d", "e", "f", "g", "h" };
        }

        private void ReappliquerCouleursPlateau()
        {
            for (int row = 0; row < 8; row++)
            {
                for (int col = 0; col < 8; col++)
                {
                    Button cell = squares[row, col];
                    cell.Background = CouleurCase(row, col);
                    cell.BorderThickness = new Thickness(0);
                }
            }
            casesEnSurbrillance.Clear();
            _hintSquares.Clear();
            derniereFrom = null;
            derniereTo = null;
            selectedSquare = null;
        }

        private void AfficherPiecesDepuisEngine()
        {
            _boardSnapshot = ChessAPI.GetBoardSnapshot();
            for (int displayRow = 0; displayRow < 8; displayRow++)
            {
                for (int displayCol = 0; displayCol < 8; displayCol++)
                {
                    var engine = ToEngineCoordinate(displayRow, displayCol);
                    PieceCode piece = _boardSnapshot.PieceAtCanonical(engine.row, engine.col);
                    ContentPresenter? presenter = GetPresenter(squares[displayRow, displayCol]);
                    if (presenter != null)
                        presenter.Content = PieceToImage(piece);
                }
            }
            MettreAJourPrises();
            MettreAJourEtatPosition();
            MettreAJourListeCoups();
        }

        private ImageSource? ChargerSourcePiece(PieceCode piece)
        {
            if (piece == PieceCode.Empty) return null;
            if (_pieceSources.TryGetValue(piece, out ImageSource? source) && source is not null) return source;

            string[] names =
            {
                "", "wP", "wR", "wN", "wB", "wQ", "wK",
                "bP", "bR", "bN", "bB", "bQ", "bK"
            };
            string path = System.IO.Path.Combine(
                AppContext.BaseDirectory, "pieces", $"{names[(int)piece]}.svg");
            var settings = new WpfDrawingSettings
            {
                IncludeRuntime = true,
                TextAsGeometry = false
            };
            var converter = new FileSvgReader(settings);
            DrawingGroup? drawing = converter.Read(path);
            if (drawing == null) return null;

            var image = new DrawingImage(drawing);
            if (image.CanFreeze) image.Freeze();
            _pieceSources[piece] = image;
            return image;
        }

        private Image? PieceToImage(PieceCode piece)
        {
            ImageSource? source = ChargerSourcePiece(piece);
            if (source == null) return null;
            return new Image
            {
                Source = source,
                Width = 55,
                Height = 55,
                Stretch = Stretch.Uniform,
                IsHitTestVisible = false
            };
        }

        private static string FormatCastlingRights(int rights)
        {
            string value = string.Empty;
            if ((rights & 1) != 0) value += "K";
            if ((rights & 2) != 0) value += "Q";
            if ((rights & 4) != 0) value += "k";
            if ((rights & 8) != 0) value += "q";
            return value.Length == 0 ? "-" : value;
        }

        private static string DisplaySquareName(int displaySquare)
        {
            if (displaySquare < 0 || displaySquare >= 64) return "-";
            int row = displaySquare / 8;
            int col = displaySquare % 8;
            return $"{(char)('a' + col)}{8 - row}";
        }

        private void MettreAJourEtatPosition()
        {
            bool check = ChessAPI.CoteAuTraitEnEchec();
            string side = _boardSnapshot.WhiteToMove ? "White" : "Black";
            TxtPositionState.Text =
                $"{side}{(check ? " — CHECK" : string.Empty)}\n" +
                $"Castling: {FormatCastlingRights(_boardSnapshot.CastlingRights)}\n" +
                $"EP: {DisplaySquareName(_boardSnapshot.EnPassantDisplaySquare)}  " +
                $"Half: {_boardSnapshot.HalfmoveClock}  Move: {_boardSnapshot.FullmoveNumber}";
        }

        private void MettreAJourListeCoups()
        {
            string pgn = ChessAPI.GetPGNString();
            string movesOnly = System.Text.RegularExpressions.Regex.Replace(pgn, @"\[.*?\]", string.Empty);
            string[] coups = movesOnly.Split(
                new[] { ' ', '\n', '\r', '\t' },
                StringSplitOptions.RemoveEmptyEntries);
            var visibles = new List<string>();
            foreach (string token in coups)
            {
                if (token != "*") visibles.Add(token);
            }
            MovesList.ItemsSource = visibles;
            ScrollCoups.ScrollToBottom();
        }

        private async void Cell_Click(object sender, RoutedEventArgs e)
        {
            // The native engine owns a single mutable global position. User
            // clicks are ignored while a background search owns that state.
            if (_engineThinking || _benchmarkRunning || sender is not Button clicked) return;

            BoardCoordinate display = CoordinateOf(clicked);
            var engine = ToEngineCoordinate(display.Row, display.Col);
            int row = engine.row;
            int col = engine.col;

            Button? previousSelection = selectedSquare;
            if (previousSelection is null)
            {
                PieceCode piece = _boardSnapshot.PieceAtCanonical(row, col);
                if (piece == PieceCode.Empty) return;

                ClearHintHighlight();
                selectedSquare = clicked;
                selectedRow = row;
                selectedCol = col;
                clicked.BorderBrush = Brushes.Yellow;
                clicked.BorderThickness = new Thickness(3);
                AfficherCoupsLegaux(row, col);
                return;
            }

            previousSelection.BorderThickness = new Thickness(0);
            EffacerSurbrillance();
            ClearHintHighlight();

            if (ChessAPI.EstPromotion(selectedRow, selectedCol, row, col))
            {
                int promo = DemanderPromotion();
                bool ok = ChessAPI.JouerCoupAvecPromotion(
                    selectedRow, selectedCol, row, col, promo);
                selectedSquare = null;
                if (ok)
                {
                    MarquerDerniereCase(selectedRow, selectedCol, row, col);
                    AfficherPiecesDepuisEngine();
                    MettreAJourIndicateurTour();
                    ComputerTurnIfNeeded();
                }
            }
            else
            {
                bool ok = ChessAPI.JouerCoup(selectedRow, selectedCol, row, col);
                selectedSquare = null;
                if (ok)
                {
                    MarquerDerniereCase(selectedRow, selectedCol, row, col);
                    AfficherPiecesDepuisEngine();
                    MettreAJourIndicateurTour();
                    ComputerTurnIfNeeded();
                }
            }
        }

        private int DemanderPromotion()
        {
            var dialog = new Window
            {
                Title = "Promotion",
                Width = 320,
                Height = 120,
                WindowStartupLocation = WindowStartupLocation.CenterOwner,
                Owner = this,
                ResizeMode = ResizeMode.NoResize
            };
            int result = 5;
            var panel = new StackPanel
            {
                Orientation = Orientation.Horizontal,
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(10)
            };
            bool blanc = ChessAPI.WhiteTurn();
            var pieces = blanc
                ? new (string symbol, int value)[]
                    { ("\u2655", 5), ("\u2656", 2), ("\u2657", 4), ("\u2658", 3) }
                : new (string symbol, int value)[]
                    { ("\u265b", 5), ("\u265c", 2), ("\u265d", 4), ("\u265e", 3) };

            foreach (var (symbol, value) in pieces)
            {
                var btn = new Button
                {
                    Content = symbol,
                    FontSize = 36,
                    Width = 65,
                    Height = 65,
                    Margin = new Thickness(5),
                    Tag = value,
                    Background = blanc ? Brushes.White : Brushes.Black,
                    Foreground = blanc ? Brushes.Black : Brushes.White,
                };
                btn.Click += (s, ev) =>
                {
                    if (s is Button button && button.Tag is int promotionValue) result = promotionValue;
                    dialog.Close();
                };
                panel.Children.Add(btn);
            }
            dialog.Content = panel;
            dialog.ShowDialog();
            return result;
        }
        private string GetEvalString()
        {
            int eval = ChessAPI.GetEvaluation();
            return eval > 0
                ? $"+{eval / 100.0:F1}"
                : $"{eval / 100.0:F1}";
        }

        private static string FormatElapsed(long milliseconds)
        {
            if (milliseconds < 1000) return $"{milliseconds} ms";
            return $"{milliseconds / 1000.0:F2} s";
        }

        private string FormatSearchScore(int score)
        {
            const int mateScore = 900000;
            const int mateThreshold = 899000;
            if (Math.Abs(score) >= mateThreshold)
            {
                int pliesToMate = Math.Max(1, mateScore - Math.Abs(score));
                int movesToMate = (pliesToMate + 1) / 2;
                bool rootSideWins = score > 0;
                bool whiteWins = rootSideWins == _analysisRootWhiteToMove;
                return $"Mate in {movesToMate} — {(whiteWins ? "White" : "Black")}";
            }

            // Negamax reports the value from the root side-to-move perspective.
            // Convert it to the conventional White-positive presentation.
            int whitePerspective = _analysisRootWhiteToMove ? score : -score;
            return whitePerspective >= 0
                ? $"+{whitePerspective / 100.0:F2} (White)"
                : $"{whitePerspective / 100.0:F2} (White)";
        }

        private void RefreshLiveAnalysis()
        {
            SearchProgress progress = ChessAPI.GetSearchProgress();
            string bestMove = string.IsNullOrWhiteSpace(progress.BestMoveUci) || progress.BestMoveUci == "0000"
                ? "—"
                : progress.BestMoveUci;
            string pv = string.IsNullOrWhiteSpace(progress.PrincipalVariationUci)
                ? "—"
                : progress.PrincipalVariationUci;
            long nps = progress.ElapsedMilliseconds > 0
                ? (long)(progress.Nodes * 1000UL / (ulong)progress.ElapsedMilliseconds)
                : 0;

            TxtAnalyseCoup.Text = $"Best move: {bestMove}";
            TxtAnalyseScore.Text = progress.CompletedDepth > 0
                ? $"Score: {FormatSearchScore(progress.Score)}"
                : "Score: calculating…";
            TxtAnalysePV.Text = pv;
            TxtLiveDepth.Text = progress.CompletedDepth > 0
                ? $"{progress.CompletedDepth} complete · {Math.Max(progress.CurrentDepth, progress.CompletedDepth)} current"
                : $"{progress.CurrentDepth} current";
            TxtLiveTime.Text = FormatElapsed(progress.ElapsedMilliseconds);
            TxtLiveNodes.Text = progress.Nodes.ToString("N0");
            TxtLiveNps.Text = nps.ToString("N0");
            TxtAnalyseStats.Text = progress.CompletedDepth > 0
                ? $"Last completed depth {progress.CompletedDepth}. The PV is updated only after a full iteration."
                : "Searching the first complete iteration…";

            if (progress.IsSearching)
            {
                TxtAnalyseStatus.Text = "Searching";
            }
            else if (_engineThinking)
            {
                TxtAnalyseStatus.Text = "Finishing";
            }
        }

        private void LiveAnalysisTimer_Tick(object? sender, EventArgs e)
        {
            if (_engineThinking)
                RefreshLiveAnalysis();
        }

        private void BeginLiveAnalysis(string status, bool rootWhiteToMove)
        {
            _analysisRootWhiteToMove = rootWhiteToMove;
            PanelAnalyse.Visibility = Visibility.Visible;
            TxtAnalyseStatus.Text = status;
            TxtAnalyseCoup.Text = "Best move: —";
            TxtAnalyseScore.Text = "Score: calculating…";
            TxtAnalysePV.Text = "—";
            TxtLiveDepth.Text = "0 current";
            TxtLiveTime.Text = "0 ms";
            TxtLiveNodes.Text = "0";
            TxtLiveNps.Text = "0";
            TxtAnalyseStats.Text = "The display refreshes after each completed search depth.";
            BtnAnalyse.IsEnabled = false;
            BtnAnalyseToolbar.IsEnabled = false;
            BtnHint.IsEnabled = false;
            BtnStopAnalyse.IsEnabled = true;
            _liveAnalysisTimer.Start();
        }

        private void FinishLiveAnalysis(string status)
        {
            RefreshLiveAnalysis();
            _liveAnalysisTimer.Stop();
            TxtAnalyseStatus.Text = status;
            BtnAnalyse.IsEnabled = true;
            BtnAnalyseToolbar.IsEnabled = true;
            BtnHint.IsEnabled = true;
            BtnStopAnalyse.IsEnabled = false;
        }

        private void ResetLiveAnalysisDisplay()
        {
            _liveAnalysisTimer.Stop();
            PanelAnalyse.Visibility = Visibility.Visible;
            TxtAnalyseStatus.Text = "Ready";
            TxtAnalyseCoup.Text = "Best move: —";
            TxtAnalyseScore.Text = "Score: —";
            TxtAnalysePV.Text = "—";
            TxtLiveDepth.Text = "—";
            TxtLiveTime.Text = "—";
            TxtLiveNodes.Text = "—";
            TxtLiveNps.Text = "—";
            TxtAnalyseStats.Text = "Choose Analyze to evaluate the current position.";
            BtnAnalyse.IsEnabled = true;
            BtnAnalyseToolbar.IsEnabled = true;
            BtnHint.IsEnabled = true;
            BtnStopAnalyse.IsEnabled = false;
        }

        private async Task AnalyzeCurrentPositionAsync(bool highlightBestMove, string status)
        {
            if (_engineThinking || _benchmarkRunning || ChessAPI.IsGameOver() != 0) return;

            _engineThinking = true;
            _analysisRootWhiteToMove = _boardSnapshot.WhiteToMove;
            BeginLiveAnalysis(status, _analysisRootWhiteToMove);
            try
            {
                int depth = _boardSnapshot.WhiteToMove ? depthWhite : depthBlack;
                ChessAPI.PreparerRecherche();

                // Keep the result-bearing task in a local Task<string>. The field is
                // intentionally typed as Task because it is also used to wait safely for
                // non-result operations when stopping or replacing an active search.
                Task<string> searchTask = Task.Run(() => ChessAPI.GetMeilleurCoupUCIString(depth));
                _analysisTask = searchTask;
                string bestMoveUci = await searchTask;

                RefreshLiveAnalysis();
                SearchProgress finalProgress = ChessAPI.GetSearchProgress();
                string displayedBestMove = string.IsNullOrWhiteSpace(finalProgress.BestMoveUci)
                    ? bestMoveUci
                    : finalProgress.BestMoveUci;
                if (highlightBestMove && TryParseUciMove(displayedBestMove,
                    out int fromRow, out int fromCol, out int toRow, out int toCol))
                {
                    HighlightHintMove(fromRow, fromCol, toRow, toCol);
                }

                FinishLiveAnalysis(finalProgress.CompletedDepth > 0
                    ? $"Completed depth {finalProgress.CompletedDepth}"
                    : "Stopped before depth 1");
            }
            finally
            {
                _analysisTask = Task.CompletedTask;
                _engineThinking = false;
                if (BtnStopAnalyse.IsEnabled)
                    FinishLiveAnalysis("Stopped");
            }
        }

        private async Task StopAllSearchesAsync()
        {
            ChessAPI.StopSearch();
            _cts.Cancel();
            if (_benchmarkRunning)
            {
                _benchmarkCts?.Cancel();
                if (_externalUciEngine is not null)
                    await _externalUciEngine.StopAsync();
            }

            try
            {
                await Task.WhenAll(_computerLoopTask, _analysisTask);
            }
            catch (System.OperationCanceledException)
            {
                // Expected when the user stops an engine or analysis task.
            }
        }

        private async void BtnAnalyse_Click(object sender, RoutedEventArgs e)
        {
            await AnalyzeCurrentPositionAsync(highlightBestMove: true,
                status: "Analyzing position");
        }

        private async void BtnStopAnalyse_Click(object sender, RoutedEventArgs e)
        {
            if (!_engineThinking) return;
            TxtAnalyseStatus.Text = "Stopping…";
            await StopAllSearchesAsync();
        }
        private void UpdateOpeningVarietySummary()
        {
            if (TxtOpeningVariety is null || TxtOpeningMargin is null ||
                TxtOpeningAlternativeChance is null)
            {
                return;
            }

            bool enabled = ChkOpeningVariety?.IsChecked == true;
            int plies = (int)SliderOpeningVariety.Value;
            int margin = (int)SliderOpeningMargin.Value;
            int chance = (int)SliderOpeningAlternativeChance.Value;

            TxtOpeningVariety.Text = enabled ? $"{plies} plies" : "off";
            TxtOpeningMargin.Text = $"{margin} cp";
            TxtOpeningAlternativeChance.Text = $"{chance}%";

            if (TxtOpeningVarietyDescription is not null)
            {
                TxtOpeningVarietyDescription.Text = enabled
                    ? $"Only moves at most {margin} cp behind the completed best root score are eligible. " +
                      $"The best move is retained {100 - chance}% of the time. " +
                      "When the book has several continuations, they are searched before variation is allowed."
                    : "Disabled: the engine always plays its deterministic best move or its deterministic book continuation.";
            }
        }

        private void ChkOpeningVariety_Changed(object sender, RoutedEventArgs e)
        {
            if (ChkOpeningVariety is null) return;
            ChessAPI.SetOpeningRandomnessEnabled(ChkOpeningVariety.IsChecked == true);
            UpdateOpeningVarietySummary();
        }

        private void SliderOpeningVariety_Changed(object sender,
            RoutedPropertyChangedEventArgs<double> e)
        {
            ChessAPI.SetOpeningRandomnessPlies((int)SliderOpeningVariety.Value);
            UpdateOpeningVarietySummary();
        }

        private void SliderOpeningMargin_Changed(object sender,
            RoutedPropertyChangedEventArgs<double> e)
        {
            if (SliderOpeningMargin is null) return;
            ChessAPI.SetOpeningRandomnessMarginCp((int)SliderOpeningMargin.Value);
            UpdateOpeningVarietySummary();
        }

        private void SliderOpeningAlternativeChance_Changed(object sender,
            RoutedPropertyChangedEventArgs<double> e)
        {
            if (SliderOpeningAlternativeChance is null) return;
            ChessAPI.SetOpeningRandomnessAlternativeChancePercent(
                (int)SliderOpeningAlternativeChance.Value);
            UpdateOpeningVarietySummary();
        }

        private async void BtnImportEngine_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;

            var dialog = new OpenFileDialog
            {
                Title = "Select a UCI chess engine",
                Filter = "Executable files (*.exe)|*.exe|All files (*.*)|*.*",
                CheckFileExists = true,
                Multiselect = false
            };
            if (dialog.ShowDialog(this) != true) return;

            BtnImportEngine.IsEnabled = false;
            TxtExternalEngine.Text = "Connecting to the selected UCI engine…";
            try
            {
                using var connectCts = new System.Threading.CancellationTokenSource(
                    TimeSpan.FromSeconds(12));
                ExternalUciEngine imported = await ExternalUciEngine.LaunchAsync(
                    dialog.FileName, connectCts.Token);

                ExternalUciEngine? previous = _externalUciEngine;
                _externalUciEngine = imported;
                if (previous is not null)
                    await previous.DisposeAsync();

                TxtExternalEngine.Text = $"Loaded: {imported.DisplayName}\n{Path.GetFileName(imported.ExecutablePath)}";
                TxtBenchmarkStatus.Text =
                    "Ready. Benchmarks alternate colors and disable the internal opening book and opening variety.";
            }
            catch (Exception ex)
            {
                TxtExternalEngine.Text = "No external UCI engine loaded.";
                TxtBenchmarkStatus.Text = "Import failed.";
                MessageBox.Show(
                    $"Could not start a valid UCI engine.\n\n{ex.Message}",
                    "UCI engine import",
                    MessageBoxButton.OK,
                    MessageBoxImage.Warning);
            }
            finally
            {
                BtnImportEngine.IsEnabled = true;
            }
        }

        private async void BtnRemoveEngine_Click(object sender, RoutedEventArgs e)
        {
            if (_benchmarkRunning || _engineThinking) return;
            ExternalUciEngine? previous = _externalUciEngine;
            _externalUciEngine = null;
            if (previous is not null)
                await previous.DisposeAsync();

            TxtExternalEngine.Text = "No external UCI engine loaded.";
            TxtBenchmarkStatus.Text = "Import a standard UCI executable to run alternating-color matches.";
        }

        private static bool TryReadBenchmarkValue(
            string text, int minimum, int maximum, out int value)
        {
            return int.TryParse(text, out value) && value >= minimum && value <= maximum;
        }

        private async void BtnBenchmark_Click(object sender, RoutedEventArgs e)
        {
            if (_benchmarkRunning || _engineThinking) return;
            if (_externalUciEngine is null || !_externalUciEngine.IsRunning)
            {
                MessageBox.Show(
                    "Import a working UCI engine executable first.",
                    "Benchmark",
                    MessageBoxButton.OK,
                    MessageBoxImage.Information);
                return;
            }

            if (!TryReadBenchmarkValue(TxtBenchmarkGames.Text, 1, 200, out int games) ||
                !TryReadBenchmarkValue(TxtBenchmarkTime.Text, 100, 600000, out int timePerMove))
            {
                MessageBox.Show(
                    "Games must be between 1 and 200. Time per move must be between 100 and 600000 ms.",
                    "Benchmark settings",
                    MessageBoxButton.OK,
                    MessageBoxImage.Warning);
                return;
            }

            await StopAllSearchesAsync();
            _benchmarkCts?.Dispose();
            _benchmarkCts = new System.Threading.CancellationTokenSource();
            _benchmarkTask = RunBenchmarkAsync(games, timePerMove, _benchmarkCts.Token);
            await _benchmarkTask;
        }

        private async void BtnStopBenchmark_Click(object sender, RoutedEventArgs e)
        {
            if (!_benchmarkRunning) return;
            TxtBenchmarkStatus.Text = "Stopping benchmark…";
            _benchmarkCts?.Cancel();
            ChessAPI.StopSearch();
            if (_externalUciEngine is not null)
                await _externalUciEngine.StopAsync();
        }

        private static bool TryParseUciMoveWithPromotion(
            string uci,
            out int fromRow,
            out int fromCol,
            out int toRow,
            out int toCol,
            out int promotion)
        {
            promotion = 0;
            if (!TryParseUciMove(uci, out fromRow, out fromCol, out toRow, out toCol))
                return false;

            if (uci.Length == 4) return true;
            if (uci.Length != 5) return false;

            promotion = char.ToLowerInvariant(uci[4]) switch
            {
                'q' => 5,
                'r' => 2,
                'b' => 4,
                'n' => 3,
                _ => 0
            };
            return promotion != 0;
        }

        private bool PlayExternalUciMove(string uci)
        {
            if (!TryParseUciMoveWithPromotion(uci,
                out int fromRow, out int fromCol, out int toRow, out int toCol,
                out int promotion))
            {
                return false;
            }

            return promotion == 0
                ? ChessAPI.JouerCoup(fromRow, fromCol, toRow, toCol)
                : ChessAPI.JouerCoupAvecPromotion(fromRow, fromCol, toRow, toCol, promotion);
        }

        private void RefreshBoardAfterAutomatedMove()
        {
            ChessAPI.GetDernierCoup(out int fromRow, out int fromCol, out int toRow, out int toCol);
            if (fromRow >= 0) MarquerDerniereCase(fromRow, fromCol, toRow, toCol);
            AfficherPiecesDepuisEngine();
            MettreAJourIndicateurTour();
        }

        private static string GameOverText(int status)
        {
            return status switch
            {
                1 => "checkmate",
                2 => "stalemate",
                3 => "insufficient material",
                4 => "threefold repetition",
                5 => "50-move rule",
                _ => "unfinished"
            };
        }

        private void UpdateBenchmarkScoreboard()
        {
            TxtBenchmarkResults.Text =
                $"Main engine: {_benchmarkWins}W {_benchmarkDraws}D {_benchmarkLosses}L";
        }

        private async Task RunBenchmarkAsync(
            int games,
            int timePerMove,
            System.Threading.CancellationToken token)
        {
            ExternalUciEngine? external = _externalUciEngine;
            if (external is null) return;

            bool previousBook = ChessAPI.GetUseOpeningBook();
            bool previousVariety = ChessAPI.GetOpeningRandomnessEnabled();
            int previousTime = (int)SliderTemps.Value;
            _benchmarkWins = _benchmarkDraws = _benchmarkLosses = 0;
            _benchmarkRunning = true;
            BtnBenchmark.IsEnabled = false;
            BtnBenchmarkToolbar.IsEnabled = false;
            BtnStopBenchmark.IsEnabled = true;
            BtnImportEngine.IsEnabled = false;
            BtnRemoveEngine.IsEnabled = false;
            UpdateBenchmarkScoreboard();

            try
            {
                // An engine-vs-engine comparison must be repeatable. The main
                // engine therefore starts each game from the normal initial
                // position with its private book and variety disabled.
                ChessAPI.SetUseOpeningBook(false);
                ChessAPI.SetOpeningRandomnessEnabled(false);
                ChessAPI.SetTempsLimite(timePerMove);

                const int maxPlies = 400;
                for (int game = 0; game < games; ++game)
                {
                    token.ThrowIfCancellationRequested();
                    bool mainIsWhite = (game % 2) == 0;
                    ChessAPI.InitialiserJeu();
                    ChessAPI.SetUseOpeningBook(false);
                    ChessAPI.SetOpeningRandomnessEnabled(false);
                    await external.NewGameAsync(token);
                    ReappliquerCouleursPlateau();
                    RefreshBoardAfterAutomatedMove();

                    string colorText = mainIsWhite ? "White" : "Black";
                    TxtBenchmarkStatus.Text =
                        $"Game {game + 1}/{games}: main engine is {colorText}.";

                    bool resolved = false;
                    for (int ply = 0; ply < maxPlies && !resolved; ++ply)
                    {
                        token.ThrowIfCancellationRequested();
                        int statusBeforeMove = ChessAPI.IsGameOver();
                        if (statusBeforeMove != 0)
                        {
                            if (statusBeforeMove == 1)
                            {
                                bool whiteWon = !ChessAPI.WhiteTurn();
                                if (whiteWon == mainIsWhite) ++_benchmarkWins;
                                else ++_benchmarkLosses;
                            }
                            else
                            {
                                ++_benchmarkDraws;
                            }
                            TxtBenchmarkStatus.Text =
                                $"Game {game + 1}/{games}: {GameOverText(statusBeforeMove)}.";
                            resolved = true;
                            break;
                        }

                        bool mainToMove = ChessAPI.WhiteTurn() == mainIsWhite;
                        if (mainToMove)
                        {
                            int historyBeforeSearch = ChessAPI.TailleHistorique();
                            _engineThinking = true;
                            _analysisRootWhiteToMove = ChessAPI.WhiteTurn();
                            BeginLiveAnalysis($"Benchmark {game + 1}/{games}: main engine thinking", _analysisRootWhiteToMove);
                            try
                            {
                                int depth = mainIsWhite ? depthWhite : depthBlack;
                                ChessAPI.PreparerRecherche();
                                await Task.Run(() => ChessAPI.JouerCoupIA(depth), token);
                            }
                            finally
                            {
                                _engineThinking = false;
                                SearchProgress progress = ChessAPI.GetSearchProgress();
                                FinishLiveAnalysis(progress.CompletedDepth > 0
                                    ? $"Benchmark main depth {progress.CompletedDepth}"
                                    : "Benchmark main search stopped");
                            }

                            if (ChessAPI.TailleHistorique() == historyBeforeSearch)
                            {
                                ++_benchmarkLosses;
                                TxtBenchmarkStatus.Text =
                                    $"Game {game + 1}/{games}: main engine did not return a legal move.";
                                resolved = true;
                                break;
                            }
                        }
                        else
                        {
                            TxtBenchmarkStatus.Text =
                                $"Game {game + 1}/{games}: {external.DisplayName} thinking…";
                            string? response = await external.GetBestMoveAsync(
                                ChessAPI.GetFENString(), timePerMove, token);
                            if (string.IsNullOrWhiteSpace(response) || !PlayExternalUciMove(response))
                            {
                                ++_benchmarkWins;
                                TxtBenchmarkStatus.Text =
                                    $"Game {game + 1}/{games}: external engine returned invalid move '{response}'.";
                                resolved = true;
                                break;
                            }
                        }

                        RefreshBoardAfterAutomatedMove();
                        UpdateBenchmarkScoreboard();
                    }

                    if (!resolved)
                    {
                        ++_benchmarkDraws;
                        TxtBenchmarkStatus.Text =
                            $"Game {game + 1}/{games}: drawn after {maxPlies} plies (safety limit).";
                    }
                    UpdateBenchmarkScoreboard();
                }

                TxtBenchmarkStatus.Text =
                    $"Benchmark complete: {games} games, colors alternated, equal {timePerMove} ms/move.";
            }
            catch (OperationCanceledException)
            {
                TxtBenchmarkStatus.Text = "Benchmark stopped by user.";
            }
            catch (Exception ex)
            {
                TxtBenchmarkStatus.Text = "Benchmark stopped because of an engine error.";
                MessageBox.Show(
                    $"Benchmark error:\n\n{ex.Message}",
                    "Benchmark",
                    MessageBoxButton.OK,
                    MessageBoxImage.Warning);
            }
            finally
            {
                ChessAPI.StopSearch();
                ChessAPI.SetUseOpeningBook(previousBook);
                ChessAPI.SetOpeningRandomnessEnabled(previousVariety);
                ChessAPI.SetTempsLimite(previousTime);
                SliderTemps.Value = previousTime;
                _engineThinking = false;
                _benchmarkRunning = false;
                BtnBenchmark.IsEnabled = true;
                BtnBenchmarkToolbar.IsEnabled = true;
                BtnStopBenchmark.IsEnabled = false;
                BtnImportEngine.IsEnabled = true;
                BtnRemoveEngine.IsEnabled = true;
                _benchmarkTask = Task.CompletedTask;
            }
        }

        private async Task StopComputerLoopAsync()
        {
            _cts.Cancel();
            ChessAPI.StopSearch();
            try
            {
                await _computerLoopTask;
            }
            catch (System.OperationCanceledException)
            {
                // Cancellation is an expected control-flow path.
            }
        }

        async void ComputerTurnIfNeeded()
        {
            if (_benchmarkRunning) return;
            await StopComputerLoopAsync();
            _cts = new System.Threading.CancellationTokenSource();
            _computerLoopTask = RunComputerLoop(_cts.Token);
            await _computerLoopTask;
        }
        async Task RunComputerLoop(System.Threading.CancellationToken token)
        {
            while (!token.IsCancellationRequested && !_benchmarkRunning)
            {
                int status = ChessAPI.IsGameOver();
                if (status != 0)
                {
                    string message = "";
                    switch (status)
                    {
                        case 1:
                            bool blancEnEchec = ChessAPI.WhiteTurn();
                            message = blancEnEchec
                                ? "0-1  Black wins by checkmate !"
                                : "1-0  White wins by checkmate !";
                            break;
                        case 2: message = "1/2-1/2  Stalemate !"; break;
                        case 3: message = "1/2-1/2  Insufficient material !"; break;
                        case 4: message = "1/2-1/2  Threefold repetition !"; break;
                        case 5: message = "1/2-1/2  50-move rule !"; break;
                    }
                    MessageBox.Show(message, "Game over");
                    return;
                }

                bool whiteTurn = ChessAPI.WhiteTurn();
                bool computerMustPlay = (whiteTurn && !whiteIsHuman) || (!whiteTurn && !blackIsHuman);
                if (!computerMustPlay) return;

                try { await Task.Delay(500, token); }
                catch { return; }
                if (token.IsCancellationRequested) return;

                bool isWhiteTurn = ChessAPI.WhiteTurn();
                int depth = isWhiteTurn ? depthWhite : depthBlack;
                _engineThinking = true;
                BeginLiveAnalysis($"Engine thinking as {(isWhiteTurn ? "White" : "Black")}", isWhiteTurn);
                try
                {
                    // Arm the native search before Task.Run starts. This avoids
                    // losing a StopSearch request in the scheduling window.
                    ChessAPI.PreparerRecherche();
                    await Task.Run(() => ChessAPI.JouerCoupIA(depth));
                }
                finally
                {
                    _engineThinking = false;
                    SearchProgress finalProgress = ChessAPI.GetSearchProgress();
                    FinishLiveAnalysis(finalProgress.CompletedDepth > 0
                        ? $"Engine completed depth {finalProgress.CompletedDepth}"
                        : "Engine search stopped");
                }

                if (token.IsCancellationRequested) return;
                ChessAPI.GetDernierCoup(out int fr, out int fc, out int tr, out int tc);
                if (fr != -1) MarquerDerniereCase(fr, fc, tr, tc);
                AfficherPiecesDepuisEngine();
                MettreAJourIndicateurTour();
                MettreAJourPrises();

                int eval = ChessAPI.GetEvaluation();
                string evalStr = eval > 0 ? $"+{eval / 100.0:F1}" : $"{eval / 100.0:F1}";
                TxtEval.Text = evalStr;
                TxtTime.Text = $"{ChessAPI.GetDernierTempsRechercheMs()} ms";
                TxtNodes.Text = $"{ChessAPI.GetNoeuds64():N0}  d{ChessAPI.GetDerniereProfondeurRecherche()}";
                try { await Task.Delay(100, token); }
                catch { return; }
            }
        }

        private async void BtnNouvellePartie_Click(object sender, RoutedEventArgs e)
        {
            if (_benchmarkRunning) return;
            await StopAllSearchesAsync();
            _cts = new System.Threading.CancellationTokenSource();
            ReappliquerCouleursPlateau();
            MovesList.ItemsSource = null;
            MovesList.Items.Clear();
            ChessAPI.InitialiserJeu();
            prisesBlanches.Children.Clear();
            prisesNoires.Children.Clear();
            AfficherPiecesDepuisEngine();
            MettreAJourIndicateurTour();
            ResetLiveAnalysisDisplay();
            ComputerTurnIfNeeded();
        }

        private void MettreAJourIndicateurTour()
        {
            bool blanc = _boardSnapshot.WhiteToMove;
            bool echec = ChessAPI.CoteAuTraitEnEchec();
            TxtOpening.Text = ChessAPI.GetNomOuvertureString();
            TourIndicateur.Fill = blanc ? Brushes.White : Brushes.Black;
            TourIndicateur.Stroke = blanc ? Brushes.Gray : Brushes.White;
            TourIndicateur.StrokeThickness = 1;
            TourTexte.Text = (blanc ? "White's Turn" : "Black's Turn") +
                (echec ? " — CHECK" : string.Empty);
            int eval = ChessAPI.GetEvaluation();
            string evalStr = eval > 0 ? $"+{eval / 100.0:F1}" : $"{eval / 100.0:F1}";
            TxtEval.Text = $"Eval: {evalStr}";
            if (blanc)
            {
                NomJoueurBlanc.Foreground = new SolidColorBrush(Colors.White);
                IndicateurBlanc.BorderBrush = new SolidColorBrush(Colors.Yellow);
                IndicateurBlanc.BorderThickness = new Thickness(2);
                NomJoueurNoir.Foreground = new SolidColorBrush(Color.FromRgb(0x70, 0x70, 0x70));
                IndicateurNoir.BorderBrush = new SolidColorBrush(Colors.White);
                IndicateurNoir.BorderThickness = new Thickness(1);
            }
            else
            {
                NomJoueurNoir.Foreground = new SolidColorBrush(Colors.White);
                IndicateurNoir.BorderBrush = new SolidColorBrush(Colors.Yellow);
                IndicateurNoir.BorderThickness = new Thickness(2);
                NomJoueurBlanc.Foreground = new SolidColorBrush(Color.FromRgb(0x70, 0x70, 0x70));
                IndicateurBlanc.BorderBrush = new SolidColorBrush(Colors.Gray);
                IndicateurBlanc.BorderThickness = new Thickness(1);
            }
            MettreAJourNomsJoueurs();
            TxtTime.Text = "—";
            TxtNodes.Text = ChessAPI.GetNoeuds64().ToString("N0");
        }
        private void MettreAJourNomsJoueurs()
        {
            NomJoueurBlanc.Text = whiteIsHuman ? "Player (White)" : "Engine (White)";
            NomJoueurNoir.Text = blackIsHuman ? "Player (Black)" : "Engine (Black)";
        }
        private void BtnMode_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            if (whiteIsHuman && !blackIsHuman)
            {
                whiteIsHuman = false;
                blackIsHuman = false;
                BtnMode.Content = "Engine vs Engine";
            }
            else if (!whiteIsHuman && !blackIsHuman)
            {
                whiteIsHuman = false;
                blackIsHuman = true;
                BtnMode.Content = "Engine vs Player";
            }
            else
            {
                whiteIsHuman = true;
                blackIsHuman = false;
                BtnMode.Content = "Player vs Engine";
            }

            MettreAJourNomsJoueurs();
            ComputerTurnIfNeeded();
        }

        private static bool TryParseUciMove(
            string uci,
            out int fromRow,
            out int fromCol,
            out int toRow,
            out int toCol)
        {
            fromRow = fromCol = toRow = toCol = -1;
            if (string.IsNullOrWhiteSpace(uci) || uci.Length < 4 || uci == "0000")
                return false;

            int fileFrom = char.ToLowerInvariant(uci[0]) - 'a';
            int rankFrom = uci[1] - '1';
            int fileTo = char.ToLowerInvariant(uci[2]) - 'a';
            int rankTo = uci[3] - '1';
            if (fileFrom is < 0 or > 7 || fileTo is < 0 or > 7 ||
                rankFrom is < 0 or > 7 || rankTo is < 0 or > 7)
                return false;

            fromRow = 7 - rankFrom;
            fromCol = fileFrom;
            toRow = 7 - rankTo;
            toCol = fileTo;
            return true;
        }

        private async void BtnHint_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            bool humanToMove = _boardSnapshot.WhiteToMove ? whiteIsHuman : blackIsHuman;
            if (!humanToMove)
            {
                MessageBox.Show("Hints are available when it is the human player's turn.",
                    "Hint", MessageBoxButton.OK, MessageBoxImage.Information);
                return;
            }

            await AnalyzeCurrentPositionAsync(highlightBestMove: true,
                status: "Calculating hint");
        }

        private void BtnFlip_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            _boardFlipped = !_boardFlipped;
            ReappliquerCouleursPlateau();
            MettreAJourCoordonnees();
            AfficherPiecesDepuisEngine();
            ChessAPI.GetDernierCoup(out int fromRow, out int fromCol, out int toRow, out int toCol);
            if (fromRow >= 0) MarquerDerniereCase(fromRow, fromCol, toRow, toCol);
        }

        private void BtnTheme_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            _boardThemeIndex = (_boardThemeIndex + 1) % _boardThemes.Length;
            ReappliquerCouleursPlateau();
            AfficherPiecesDepuisEngine();
            ChessAPI.GetDernierCoup(out int fromRow, out int fromCol, out int toRow, out int toCol);
            if (fromRow >= 0) MarquerDerniereCase(fromRow, fromCol, toRow, toCol);
            TxtAnalyseStats.Text = $"Board theme: {_boardThemes[_boardThemeIndex].Name}";
            PanelAnalyse.Visibility = Visibility.Visible;
        }
        private void AfficherCoupsLegaux(int engineRow, int engineCol)
        {
            EffacerSurbrillance();
            int[] toSquares = new int[64];
            int count = ChessAPI.GetCoupsLegaux(engineRow, engineCol, toSquares, 64);
            for (int i = 0; i < count; i++)
            {
                int toRow = toSquares[i] / 8;
                int toCol = toSquares[i] % 8;
                Button cell = GetCellForEngineCoordinate(toRow, toCol);
                bool hasPiece = _boardSnapshot.PieceAtCanonical(toRow, toCol) != PieceCode.Empty;
                cell.Background = hasPiece
                    ? new SolidColorBrush(Color.FromArgb(180, 180, 20, 20))
                    : new SolidColorBrush(Color.FromArgb(180, 20, 85, 30));
                casesEnSurbrillance.Add(cell);
            }
        }

        private void EffacerSurbrillance()
        {
            foreach (Button cell in casesEnSurbrillance)
            {
                BoardCoordinate display = CoordinateOf(cell);
                cell.Background = CouleurCase(display.Row, display.Col);
            }
            casesEnSurbrillance.Clear();
        }

        private void ClearHintHighlight()
        {
            foreach (Button cell in _hintSquares)
            {
                if (cell != selectedSquare)
                {
                    cell.BorderThickness = new Thickness(0);
                }
            }
            _hintSquares.Clear();
        }

        private void HighlightHintMove(int fromRow, int fromCol, int toRow, int toCol)
        {
            ClearHintHighlight();
            Button from = GetCellForEngineCoordinate(fromRow, fromCol);
            Button to = GetCellForEngineCoordinate(toRow, toCol);
            foreach (Button cell in new[] { from, to })
            {
                cell.BorderBrush = Brushes.MediumPurple;
                cell.BorderThickness = new Thickness(3);
                _hintSquares.Add(cell);
            }
        }

        private void MarquerDerniereCase(int fromRow, int fromCol, int toRow, int toCol)
        {
            if (derniereFrom != null)
            {
                BoardCoordinate oldFrom = CoordinateOf(derniereFrom);
                derniereFrom.Background = CouleurCase(oldFrom.Row, oldFrom.Col);
            }
            if (derniereTo != null)
            {
                BoardCoordinate oldTo = CoordinateOf(derniereTo);
                derniereTo.Background = CouleurCase(oldTo.Row, oldTo.Col);
            }
            SolidColorBrush couleurDerniere = new(Color.FromArgb(200, 205, 210, 60));
            derniereFrom = GetCellForEngineCoordinate(fromRow, fromCol);
            derniereTo = GetCellForEngineCoordinate(toRow, toCol);
            derniereFrom.Background = couleurDerniere;
            derniereTo.Background = couleurDerniere;
        }

        private void MettreAJourPrises()
        {
            prisesBlanches.Children.Clear();
            prisesNoires.Children.Clear();
            int[] manquantesBlanches = CompterPiecesManquantes(true);
            AfficherPrises(prisesNoires, manquantesBlanches, false);
            int[] manquantesNoires = CompterPiecesManquantes(false);
            AfficherPrises(prisesBlanches, manquantesNoires, true);
        }

        private int[] CompterPiecesManquantes(bool blanc)
        {
            int[] depart = { 8, 2, 2, 2, 1 };
            int[] actuels = new int[5];
            foreach (byte raw in _boardSnapshot.Squares)
            {
                PieceCode piece = (PieceCode)raw;
                if (blanc)
                {
                    if (piece == PieceCode.WhitePawn) actuels[0]++;
                    if (piece == PieceCode.WhiteKnight) actuels[1]++;
                    if (piece == PieceCode.WhiteBishop) actuels[2]++;
                    if (piece == PieceCode.WhiteRook) actuels[3]++;
                    if (piece == PieceCode.WhiteQueen) actuels[4]++;
                }
                else
                {
                    if (piece == PieceCode.BlackPawn) actuels[0]++;
                    if (piece == PieceCode.BlackKnight) actuels[1]++;
                    if (piece == PieceCode.BlackBishop) actuels[2]++;
                    if (piece == PieceCode.BlackRook) actuels[3]++;
                    if (piece == PieceCode.BlackQueen) actuels[4]++;
                }
            }
            int[] manquantes = new int[5];
            for (int i = 0; i < 5; i++)
                manquantes[i] = Math.Max(0, depart[i] - actuels[i]);
            return manquantes;
        }

        private void AfficherPrises(WrapPanel panel, int[] manquantes, bool iconeNoire)
        {
            PieceCode[] pieces = iconeNoire
                ? new[] { PieceCode.BlackPawn, PieceCode.BlackKnight, PieceCode.BlackBishop, PieceCode.BlackRook, PieceCode.BlackQueen }
                : new[] { PieceCode.WhitePawn, PieceCode.WhiteKnight, PieceCode.WhiteBishop, PieceCode.WhiteRook, PieceCode.WhiteQueen };
            for (int i = 0; i < manquantes.Length; i++)
            {
                for (int j = 0; j < manquantes[i]; j++)
                {
                    Image? image = PieceToImage(pieces[i]);
                    if (image == null) continue;
                    image.Width = 22;
                    image.Height = 22;
                    image.Margin = new Thickness(1);
                    panel.Children.Add(image);
                }
            }
        }

        private void BtnFEN_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            string fenActuel = ChessAPI.GetFENString();
            var dialog = new Window
            {
                Title = "FEN Position",
                Width = 540,
                Height = 220,
                WindowStartupLocation = WindowStartupLocation.CenterOwner,
                Owner = this,
                ResizeMode = ResizeMode.NoResize,
                Background = new SolidColorBrush(Color.FromRgb(43, 43, 43))
            };
            var panel = new StackPanel { Margin = new Thickness(15) };
            panel.Children.Add(new TextBlock
            {
                Text = "Current position :",
                Foreground = Brushes.LightGray,
                FontSize = 12,
                Margin = new Thickness(0, 0, 0, 4)
            });
            var txtActuel = new TextBox
            {
                Text = fenActuel,
                FontSize = 11,
                IsReadOnly = true,
                Background = new SolidColorBrush(Color.FromRgb(60, 60, 60)),
                Foreground = Brushes.White,
                BorderThickness = new Thickness(1),
                BorderBrush = Brushes.Gray,
                Padding = new Thickness(5),
                Margin = new Thickness(0, 0, 0, 12)
            };
            panel.Children.Add(txtActuel);
            panel.Children.Add(new TextBlock
            {
                Text = "Load FEN position :",
                Foreground = Brushes.LightGray,
                FontSize = 12,
                Margin = new Thickness(0, 0, 0, 4)
            });
            var txtNouveau = new TextBox
            {
                FontSize = 11,
                Background = new SolidColorBrush(Color.FromRgb(60, 60, 60)),
                Foreground = Brushes.White,
                BorderThickness = new Thickness(1),
                BorderBrush = Brushes.Gray,
                Padding = new Thickness(5),
                Margin = new Thickness(0, 0, 0, 12)
            };
            panel.Children.Add(txtNouveau);
            var btnPanel = new StackPanel
            {
                Orientation = Orientation.Horizontal,
                HorizontalAlignment = HorizontalAlignment.Right
            };
            var btnCopier = new Button
            {
                Content = "Copy",
                Width = 110,
                Height = 32,
                Background = new SolidColorBrush(Color.FromRgb(33, 150, 243)),
                Foreground = Brushes.White,
                BorderThickness = new Thickness(0),
                FontSize = 13,
                Margin = new Thickness(0, 0, 8, 0)
            };
            btnCopier.Click += (s, ev) =>
            {
                Clipboard.SetText(fenActuel);
                btnCopier.Content = "Copy !";
            };
            var btnCharger = new Button
            {
                Content = "Load",
                Width = 110,
                Height = 32,
                Background = new SolidColorBrush(Color.FromRgb(76, 175, 80)),
                Foreground = Brushes.White,
                BorderThickness = new Thickness(0),
                FontSize = 13
            };
            btnCharger.Click += (s, ev) =>
            {
                string nouvFen = txtNouveau.Text.Trim();
                if (nouvFen.Length > 0)
                {
                    if (!ChessAPI.SetFEN(nouvFen))
                    {
                        MessageBox.Show(
                            "The FEN is invalid. The current position was not changed.",
                            "Invalid FEN",
                            MessageBoxButton.OK,
                            MessageBoxImage.Warning);
                        return;
                    }

                    ReappliquerCouleursPlateau();
                    AfficherPiecesDepuisEngine();
                    MettreAJourIndicateurTour();
                    ResetLiveAnalysisDisplay();
                    dialog.Close();
                    ComputerTurnIfNeeded();
                }
            };
            btnPanel.Children.Add(btnCopier);
            btnPanel.Children.Add(btnCharger);
            panel.Children.Add(btnPanel);
            dialog.Content = panel;
            dialog.ShowDialog();
        }
        private void BtnPGN_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            string pgn = ChessAPI.GetPGNString();
            var dialog = new Window
            {
                Title = "PGN History",
                Width = 480,
                Height = 320,
                WindowStartupLocation = WindowStartupLocation.CenterOwner,
                Owner = this,
                ResizeMode = ResizeMode.NoResize,
                Background = new SolidColorBrush(Color.FromRgb(43, 43, 43))
            };
            var panel = new StackPanel { Margin = new Thickness(15) };
            var txt = new TextBox
            {
                Text = pgn.Length > 0 ? pgn : "No moves played.",
                FontSize = 13,
                IsReadOnly = true,
                Background = new SolidColorBrush(Color.FromRgb(60, 60, 60)),
                Foreground = Brushes.White,
                BorderThickness = new Thickness(1),
                BorderBrush = Brushes.Gray,
                Padding = new Thickness(8),
                Height = 200,
                TextWrapping = TextWrapping.Wrap,
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                Margin = new Thickness(0, 0, 0, 12)
            };
            var btnPanel = new StackPanel
            {
                Orientation = Orientation.Horizontal,
                HorizontalAlignment = HorizontalAlignment.Right
            };
            var btnCopier = new Button
            {
                Content = "Copy",
                Width = 110,
                Height = 32,
                Background = new SolidColorBrush(Color.FromRgb(33, 150, 243)),
                Foreground = Brushes.White,
                BorderThickness = new Thickness(0),
                FontSize = 13,
                Margin = new Thickness(0, 0, 8, 0)
            };
            btnCopier.Click += (s, ev) =>
            {
                Clipboard.SetText(pgn);
                btnCopier.Content = "Copy !";
            };
            var btnSauver = new Button
            {
                Content = "Save",
                Width = 130,
                Height = 32,
                Background = new SolidColorBrush(Color.FromRgb(76, 175, 80)),
                Foreground = Brushes.White,
                BorderThickness = new Thickness(0),
                FontSize = 13
            };
            btnSauver.Click += (s, ev) =>
            {
            var save = new Microsoft.Win32.SaveFileDialog
            {
                Filter = "PGN files (*.pgn)|*.pgn",
                FileName = "Game"
            };
                if (save.ShowDialog() == true)
                {
                    System.IO.File.WriteAllText(save.FileName, pgn);
                    btnSauver.Content = "Save !";
                }
            };
            btnPanel.Children.Add(btnCopier);
            btnPanel.Children.Add(btnSauver);
            panel.Children.Add(txt);
            panel.Children.Add(btnPanel);
            dialog.Content = panel;
            dialog.ShowDialog();
        }
        private async void BtnChargerPGN_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            var open = new Microsoft.Win32.OpenFileDialog
            {
                Filter = "PGN files (*.pgn)|*.pgn|Text files (*.txt)|*.txt",
                Title = "Load PGN game"
            };
            if (open.ShowDialog() != true) return;
            string contenu = System.IO.File.ReadAllText(open.FileName);
            List<string> coups = ParsePGN(contenu);
            if (coups.Count == 0)
            {
                MessageBox.Show("No moves found in this file.", "Error", MessageBoxButton.OK);
                return;
            }
            await StopAllSearchesAsync();
            _cts = new System.Threading.CancellationTokenSource();
            ChessAPI.InitialiserJeu();
            ReappliquerCouleursPlateau();
            AfficherPiecesDepuisEngine();
            MettreAJourIndicateurTour();
            foreach (string coup in coups)
            {
                bool ok = ChessAPI.JouerCoupAlgebrique(coup);
                if (!ok)
                {
                    MessageBox.Show($"Invalid move : {coup}", "Error", MessageBoxButton.OK);
                    break;
                }
                int fr, fc, tr, tc;
                ChessAPI.GetDernierCoup(out fr, out fc, out tr, out tc);
                if (fr != -1) MarquerDerniereCase(fr, fc, tr, tc);
                AfficherPiecesDepuisEngine();
                MettreAJourIndicateurTour();
            }
            ResetLiveAnalysisDisplay();
        }
        private List<string> ParsePGN(string pgn)
        {
            var coups = new List<string>();
            string texte = System.Text.RegularExpressions.Regex.Replace(pgn, @"\[.*?\]", "");
            texte = System.Text.RegularExpressions.Regex.Replace(texte, @"\{.*?\}", "");
            texte = System.Text.RegularExpressions.Regex.Replace(texte, @"\d+\.", "");
            texte = System.Text.RegularExpressions.Regex.Replace(texte, @"(1-0|0-1|1/2-1/2|\*)", "");
            string[] tokens = texte.Split(new char[] { ' ', '\n', '\r', '\t' });
            foreach (string t in tokens)
            {
                string coup = t.Trim();
                if (coup.Length > 0)
                    coups.Add(coup);
            }
            return coups;
        }
        private void BtnDebut_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            ChessAPI.InitialiserJeu();
            ReappliquerCouleursPlateau();
            AfficherPiecesDepuisEngine();
            MettreAJourIndicateurTour();
            ResetLiveAnalysisDisplay();
        }
        private void BtnPerft_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            var dialog = new Window
            {
                Title = "Perft Test",
                Width = 500,
                Height = 400,
                WindowStartupLocation = WindowStartupLocation.CenterOwner,
                Owner = this,
                ResizeMode = ResizeMode.NoResize,
                Background = new SolidColorBrush(Color.FromRgb(30, 30, 46))
            };
            var panel = new StackPanel { Margin = new Thickness(15) };
            panel.Children.Add(new TextBlock
            {
                Text = "Choose depth :",
                Foreground = Brushes.White,
                FontSize = 13,
                Margin = new Thickness(0, 0, 0, 8)
            });
            var sliderPanel = new StackPanel
            {
                Orientation = Orientation.Horizontal,
                Margin = new Thickness(0, 0, 0, 12)
            };
            var slider = new Slider
            {
                Minimum = 1,
                Maximum = 5,
                Value = 3,
                Width = 300,
                TickFrequency = 1,
                IsSnapToTickEnabled = true
            };
            var lblDepth = new TextBlock
            {
                Text = "3",
                Foreground = Brushes.White,
                FontSize = 16,
                FontWeight = FontWeights.Bold,
                Margin = new Thickness(15, 0, 0, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            slider.ValueChanged += (s, ev) => lblDepth.Text = ((int)slider.Value).ToString();
            sliderPanel.Children.Add(slider);
            sliderPanel.Children.Add(lblDepth);
            panel.Children.Add(sliderPanel);
            var btnRun = new Button
            {
                Content = "Run Perft",
                Width = 150,
                Height = 35,
                Background = new SolidColorBrush(Color.FromRgb(255, 152, 0)),
                Foreground = Brushes.White,
                BorderThickness = new Thickness(0),
                FontSize = 13,
                FontWeight = FontWeights.Bold,
                HorizontalAlignment = HorizontalAlignment.Left,
                Margin = new Thickness(0, 0, 0, 12)
            };
            var txtResult = new TextBox
            {
                FontSize = 12,
                IsReadOnly = true,
                Background = new SolidColorBrush(Color.FromRgb(20, 20, 35)),
                Foreground = Brushes.LightGreen,
                BorderThickness = new Thickness(1),
                BorderBrush = Brushes.Gray,
                Padding = new Thickness(8),
                Height = 220,
                FontFamily = new System.Windows.Media.FontFamily("Consolas"),
                TextWrapping = TextWrapping.Wrap,
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto
            };
            btnRun.Click += async (s, ev) =>
            {
                if (_engineThinking || _benchmarkRunning) return;
                int depth = (int)slider.Value;
                txtResult.Text = "Calculating...";
                btnRun.IsEnabled = false;
                _engineThinking = true;
                dialog.UpdateLayout();
                try
                {
                    // _analysisTask is stored as Task so StopAllSearchesAsync can wait
                    // for any kind of background operation. Keep this local task typed as
                    // Task<string> because PerftDivide produces text that must be displayed.
                    Task<string> perftTask = Task.Run(() =>
                    {
                        var sb = new System.Text.StringBuilder(8192);
                        ChessAPI.PerftDivide(depth, sb, 8192);
                        return sb.ToString();
                    });
                    _analysisTask = perftTask;
                    string res = await perftTask;
                    txtResult.Text = res;
                }
                finally
                {
                    _analysisTask = Task.CompletedTask;
                    _engineThinking = false;
                    btnRun.IsEnabled = true;
                }
            };
            panel.Children.Add(btnRun);
            panel.Children.Add(txtResult);
            dialog.Content = panel;
            dialog.ShowDialog();
        }
        private async void BtnAnnuler_Click(object sender, RoutedEventArgs e)
        {
            await StopAllSearchesAsync();
            _cts = new System.Threading.CancellationTokenSource();
            bool ok1 = ChessAPI.AnnulerDernierCoup(); 
            bool ok2 = ChessAPI.AnnulerDernierCoup(); 
            if (ok1 || ok2)
            {
                ReappliquerCouleursPlateau();
                AfficherPiecesDepuisEngine();
                ChessAPI.GetDernierCoup(out int fromRow, out int fromCol, out int toRow, out int toCol);
                if (fromRow >= 0) MarquerDerniereCase(fromRow, fromCol, toRow, toCol);
                MettreAJourIndicateurTour();
                MettreAJourPrises();
                ResetLiveAnalysisDisplay();
                int eval = ChessAPI.GetEvaluation();
                string evalStr = eval > 0
                    ? $"+{eval / 100.0:F1}"
                    : $"{eval / 100.0:F1}";
                TxtEval.Text = $"Eval: {evalStr}";
            }
        }

        private void SliderTemps_Changed(object sender,
        RoutedPropertyChangedEventArgs<double> e)
        {
            int ms = (int)SliderTemps.Value;
            if (TxtTemps != null)
                TxtTemps.Text = $"{ms / 1000.0:F1}s";
            ChessAPI.SetTempsLimite(ms);
        }
        private void BtnDepth_Click(object sender, RoutedEventArgs e)
        {
            if (_engineThinking || _benchmarkRunning) return;
            var dialog = new Window
            {
                Title = "Search Depth Settings",
                Width = 320,
                Height = 220,
                WindowStartupLocation = WindowStartupLocation.CenterOwner,
                Owner = this,
                ResizeMode = ResizeMode.NoResize,
                Background = new SolidColorBrush(Color.FromRgb(30, 30, 46))
            };

            var panel = new StackPanel { Margin = new Thickness(15) };

           
            panel.Children.Add(new TextBlock
            {
                Text = "White / Engine 1 depth :",
                Foreground = Brushes.White,
                FontSize = 13,
                Margin = new Thickness(0, 0, 0, 5)
            });

            var panelW = new StackPanel
            {
                Orientation = Orientation.Horizontal,
                Margin = new Thickness(0, 0, 0, 15)
            };
            var sliderW = new Slider
            {
                Minimum = 1,
                Maximum = 6,
                Value = depthWhite,
                Width = 220,
                TickFrequency = 1,
                IsSnapToTickEnabled = true
            };
            var lblW = new TextBlock
            {
                Text = depthWhite.ToString(),
                Foreground = Brushes.White,
                FontSize = 16,
                FontWeight = FontWeights.Bold,
                Margin = new Thickness(12, 0, 0, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            sliderW.ValueChanged += (s, ev) =>
                lblW.Text = ((int)sliderW.Value).ToString();
            panelW.Children.Add(sliderW);
            panelW.Children.Add(lblW);
            panel.Children.Add(panelW);

            
            panel.Children.Add(new TextBlock
            {
                Text = "Black / Engine 2 depth :",
                Foreground = Brushes.White,
                FontSize = 13,
                Margin = new Thickness(0, 0, 0, 5)
            });

            var panelB = new StackPanel
            {
                Orientation = Orientation.Horizontal,
                Margin = new Thickness(0, 0, 0, 15)
            };
            var sliderB = new Slider
            {
                Minimum = 1,
                Maximum = 6,
                Value = depthBlack,
                Width = 220,
                TickFrequency = 1,
                IsSnapToTickEnabled = true
            };
            var lblB = new TextBlock
            {
                Text = depthBlack.ToString(),
                Foreground = Brushes.White,
                FontSize = 16,
                FontWeight = FontWeights.Bold,
                Margin = new Thickness(12, 0, 0, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            sliderB.ValueChanged += (s, ev) =>
                lblB.Text = ((int)sliderB.Value).ToString();
            panelB.Children.Add(sliderB);
            panelB.Children.Add(lblB);
            panel.Children.Add(panelB);

            
            var btnOK = new Button
            {
                Content = "✔ Apply",
                Width = 100,
                Height = 32,
                Background = new SolidColorBrush(Color.FromRgb(46, 196, 182)),
                Foreground = Brushes.White,
                BorderThickness = new Thickness(0),
                FontSize = 13,
                HorizontalAlignment = HorizontalAlignment.Right
            };
            btnOK.Click += (s, ev) =>
            {
                depthWhite = (int)sliderW.Value;
                depthBlack = (int)sliderB.Value;
                dialog.Close();
            };
            panel.Children.Add(btnOK);

            dialog.Content = panel;
            dialog.ShowDialog();
        }

    }
}