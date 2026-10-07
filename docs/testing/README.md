# Test rounds

Every build Claude hands over for testing comes with a round file here: `R<nn>-<topic>.md`. Claude
writes it; the owner fills in the results and says "R<nn> done" (or just "done").

## A round file

- **Header**: what changed, what to install (Minecraft only, Satisfactory mod, or both), how to start,
  and a short setup that the cases share.
- **Cases**, numbered `R<nn>.<k>`. Each has steps, what should happen, then two lines for the owner:

  ```
  Result:   PASS | FAIL | PARTIAL | SKIP
  Notes:
  ```

  Write one of the four words after `Result:`. Notes are optional for PASS; for anything else, say
  what actually happened. Screenshots: put them in `docs/testing/shots/` (ignored by git) and name the
  file in the notes, e.g. `R01.3.png`.
- **Questions**: things Claude needs to know that aren't pass/fail (answer inline).
- **Anything else**: free space at the end for problems not covered by a case.

## Afterwards

Claude reads the filled-in file, writes a short summary at its bottom (`## Outcome`: what passed, what's
being fixed, what moved to the next round), and logs it in MODLOG.md. Failed cases come back in the
next round, with their old ID noted (`was R01.4`). Finished round files stay as a history of what was
tested on which build.
