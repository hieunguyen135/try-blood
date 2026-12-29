# What a key is allowed to do

The binary reads workspace metadata and emits data or script bytes. A terminal key never executes a command inside the binary. The shell hook is the only automatic executor.

```mermaid
stateDiagram-v2
    [*] --> Browse : picker
    [*] --> Review : remove exact name
    Browse --> Renaming : Ctrl R on a match
    Renaming --> Renaming : edit or rejected submission
    Renaming --> Browse : Esc
    Renaming --> Finished : valid rename
    Browse --> Marking : Ctrl D on a match
    Marking --> Browse : unmark last or Esc
    Marking --> Marking : filter or toggle
    Marking --> Review : Enter with matching marks
    Review --> Review : edit or scroll frozen names
    Review --> Marking : cancel or wrong answer (picker)
    Review --> Finished : cancel or wrong answer (standalone)
    Review --> Finished : Enter with exact YES
    Browse --> Finished : open, create or cancel
    Finished --> [*]
```

`picker.blood` takes the current `Mode` before dispatch. Only `resume` installs a successor. Otherwise the machine is `Finished` and any later key cancels. `Focus` classifies the selected row for both rendering and Enter. Only `Review` holds a delete snapshot. Its `Origin` retains the previous mark set or records a standalone removal. Changing the filter cannot silently add a target to the snapshot. The view never owns or changes selection.

## Boundaries

- `options.blood`: arguments → `Route` → `Command`. Only `Exec` enters the workspace planner. `--` ends option parsing. `ColorMode` resolves once for the output channel; it cannot change data into a script.
- `keys.blood`: pending bytes → scalar, command, paste delimiter or ignored input. `Typing` and `Paste(depth)` share the same decoder in replay and live use. Commands inside a paste are discarded. A lone Esc expires on idle; incomplete UTF-8 and CSI do not. An unmatched paste start keeps commands disabled until the closing delimiter or interruption.
- `terminal.blood`: `Source` chooses live or replay. `Wake` distinguishes idle, readable, EOF and interruption. The live driver owns one linear console, restored by deferred cleanup. Scalar batches re-rank before the next command, not after every pasted character.
- `ranking.blood`: for each query token, `Matcher.latest[k]` tracks the rightmost reachable start of a length-k prefix. The descending update prevents reusing one character. Highlights are the union of token witnesses.
- `operations.blood`: exact lookup moves from missing to found to ambiguous; a literal full name wins even after ambiguity. `Request` separates visits, creations, renames, removals and Git requests from data, invalid input and cancellation. `scripts.blood` checks the whole plan before output. A successful hook evaluates only the script descriptor, never data on stdout. Shell failures propagate through command chains; this is not a transaction.

## Verification

`just verify-all` checks the implementation, not a separate mock picker. The bounded suites cover 69 browser states × 19 keys, 1,555 standalone confirmation prefixes, 259 rename prefixes and scrolling across changing review sizes. `rank_verification.blood` compares all 4,840 short single-token cases and 6,760 two-token cases against an independently enumerated witness. `input_verification.blood` tries every three-read split of a nested paste, malformed bytes and interrupted reads. `cli_verification.blood` covers routing, option termination, ambiguity, color and collisions. Generated properties, actual shells, Git and PTYs complement these finite models.

These checks neither prove all possible input histories nor model every terminal, OS, shell configuration or concurrent filesystem change. Use a trusted workspace root. Review the generated script with `try exec` when in doubt.
