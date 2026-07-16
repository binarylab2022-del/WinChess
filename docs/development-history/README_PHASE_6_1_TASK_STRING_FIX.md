# Phase 6.1 — Task<string> Compile Fix

## Symptom

Visual Studio reports:

```text
Cannot implicitly convert type 'void' to 'string'
```

for:

```csharp
string res = await _analysisTask;
```

## Cause

`_analysisTask` is deliberately declared as `Task`, not `Task<string>`, because it tracks both result-producing and non-result background operations. Awaiting a `Task` produces `void`; it cannot be assigned to `string`.

## Fix

The update preserves the shared field as `Task` for safe stop/wait behavior, and introduces local typed tasks:

```csharp
Task<string> perftTask = Task.Run(() => { ... return sb.ToString(); });
_analysisTask = perftTask;
string res = await perftTask;
```

The live engine analysis method receives the same correction using `Task<string> searchTask`. Its return value is used as a fallback when the native progress snapshot does not yet expose the final best move.
