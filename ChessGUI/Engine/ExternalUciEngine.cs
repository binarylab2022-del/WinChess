using System;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Threading;
using System.Threading.Channels;
using System.Threading.Tasks;

namespace ChessGUI;

/// <summary>
/// Minimal, single-search-at-a-time UCI client used only for imported-engine
/// matches.  All protocol reads are serialised through one channel, so engine
/// output is never read concurrently by two UI operations.
/// </summary>
internal sealed class ExternalUciEngine : IAsyncDisposable
{
    private readonly Process _process;
    private readonly Channel<string> _stdout = Channel.CreateUnbounded<string>(
        new UnboundedChannelOptions { SingleReader = true, SingleWriter = false });
    private readonly StringBuilder _stderr = new();
    private readonly object _stderrLock = new();
    private bool _disposed;

    private ExternalUciEngine(Process process, string executablePath)
    {
        _process = process;
        ExecutablePath = executablePath;
        DisplayName = Path.GetFileNameWithoutExtension(executablePath);
    }

    internal string ExecutablePath { get; }
    internal string DisplayName { get; private set; }
    internal bool IsRunning => !_disposed && !_process.HasExited;

    internal static async Task<ExternalUciEngine> LaunchAsync(
        string executablePath,
        CancellationToken cancellationToken)
    {
        if (string.IsNullOrWhiteSpace(executablePath) || !File.Exists(executablePath))
            throw new FileNotFoundException("The selected UCI engine executable was not found.", executablePath);

        var startInfo = new ProcessStartInfo
        {
            FileName = executablePath,
            WorkingDirectory = Path.GetDirectoryName(executablePath) ?? AppContext.BaseDirectory,
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardInput = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            StandardOutputEncoding = Encoding.UTF8,
            StandardErrorEncoding = Encoding.UTF8
        };

        var process = new Process { StartInfo = startInfo, EnableRaisingEvents = true };
        if (!process.Start())
            throw new InvalidOperationException("The external engine process did not start.");

        var engine = new ExternalUciEngine(process, executablePath);
        process.OutputDataReceived += (_, e) =>
        {
            if (e.Data is not null)
                engine._stdout.Writer.TryWrite(e.Data);
        };
        process.ErrorDataReceived += (_, e) =>
        {
            if (string.IsNullOrWhiteSpace(e.Data)) return;
            lock (engine._stderrLock)
            {
                if (engine._stderr.Length < 4096)
                    engine._stderr.AppendLine(e.Data);
            }
        };
        process.Exited += (_, _) => engine._stdout.Writer.TryComplete();
        process.BeginOutputReadLine();
        process.BeginErrorReadLine();

        try
        {
            await engine.SendAsync("uci", cancellationToken);
            await engine.WaitForAsync(
                line =>
                {
                    if (line.StartsWith("id name ", StringComparison.OrdinalIgnoreCase))
                        engine.DisplayName = line[8..].Trim();
                    return string.Equals(line.Trim(), "uciok", StringComparison.OrdinalIgnoreCase);
                },
                TimeSpan.FromSeconds(6), cancellationToken);

            await engine.EnsureReadyAsync(cancellationToken);
            return engine;
        }
        catch
        {
            await engine.DisposeAsync();
            throw;
        }
    }

    internal async Task NewGameAsync(CancellationToken cancellationToken)
    {
        ThrowIfUnavailable();
        await SendAsync("ucinewgame", cancellationToken);
        await EnsureReadyAsync(cancellationToken);
    }

    internal async Task<string> GetBestMoveAsync(
        string fen,
        int moveTimeMilliseconds,
        CancellationToken cancellationToken)
    {
        ThrowIfUnavailable();
        if (string.IsNullOrWhiteSpace(fen))
            throw new ArgumentException("A FEN position is required.", nameof(fen));

        int safeTime = Math.Clamp(moveTimeMilliseconds, 50, 60 * 60 * 1000);
        await SendAsync($"position fen {fen}", cancellationToken);
        await SendAsync($"go movetime {safeTime}", cancellationToken);

        string bestMoveLine = await WaitForAsync(
            line => line.StartsWith("bestmove ", StringComparison.OrdinalIgnoreCase),
            TimeSpan.FromMilliseconds(safeTime + 10_000), cancellationToken);

        string[] tokens = bestMoveLine.Split(
            (char[]?)null, StringSplitOptions.RemoveEmptyEntries);
        if (tokens.Length < 2)
            throw new InvalidOperationException($"Invalid UCI bestmove response: '{bestMoveLine}'.");

        return tokens[1].Trim().ToLowerInvariant();
    }

    internal async Task StopAsync()
    {
        if (_disposed || _process.HasExited) return;
        try
        {
            await _process.StandardInput.WriteLineAsync("stop");
            await _process.StandardInput.FlushAsync();
        }
        catch (InvalidOperationException)
        {
            // The process has already exited.
        }
    }

    private async Task EnsureReadyAsync(CancellationToken cancellationToken)
    {
        await SendAsync("isready", cancellationToken);
        await WaitForAsync(
            line => string.Equals(line.Trim(), "readyok", StringComparison.OrdinalIgnoreCase),
            TimeSpan.FromSeconds(6), cancellationToken);
    }

    private async Task SendAsync(string command, CancellationToken cancellationToken)
    {
        ThrowIfUnavailable();
        cancellationToken.ThrowIfCancellationRequested();
        await _process.StandardInput.WriteLineAsync(command);
        await _process.StandardInput.FlushAsync();
    }

    private async Task<string> WaitForAsync(
        Func<string, bool> predicate,
        TimeSpan timeout,
        CancellationToken cancellationToken)
    {
        using var timeoutSource = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        timeoutSource.CancelAfter(timeout);
        try
        {
            while (await _stdout.Reader.WaitToReadAsync(timeoutSource.Token))
            {
                while (_stdout.Reader.TryRead(out string? line))
                {
                    if (predicate(line)) return line;
                }
            }
        }
        catch (OperationCanceledException) when (!cancellationToken.IsCancellationRequested)
        {
            throw new TimeoutException(
                $"The external engine did not respond within {timeout.TotalSeconds:F0} seconds. {GetStderrHint()}");
        }

        throw new InvalidOperationException(
            $"The external engine closed its UCI output stream. {GetStderrHint()}");
    }

    private string GetStderrHint()
    {
        lock (_stderrLock)
        {
            return _stderr.Length == 0 ? string.Empty : $"Engine diagnostics: {_stderr}";
        }
    }

    private void ThrowIfUnavailable()
    {
        if (_disposed) throw new ObjectDisposedException(nameof(ExternalUciEngine));
        if (_process.HasExited)
            throw new InvalidOperationException($"The external engine exited unexpectedly. {GetStderrHint()}");
    }

    public async ValueTask DisposeAsync()
    {
        if (_disposed) return;
        _disposed = true;

        try
        {
            if (!_process.HasExited)
            {
                await _process.StandardInput.WriteLineAsync("quit");
                await _process.StandardInput.FlushAsync();
                if (!_process.WaitForExit(1500))
                    _process.Kill(entireProcessTree: true);
            }
        }
        catch
        {
            if (!_process.HasExited)
            {
                try { _process.Kill(entireProcessTree: true); }
                catch { /* process already terminated */ }
            }
        }
        finally
        {
            _stdout.Writer.TryComplete();
            _process.Dispose();
        }
    }
}
