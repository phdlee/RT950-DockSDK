# The app manual (`manual.json`) - for every app you publish

Every package folder has a `manual.json`: how the app is used, short and exact, for **people** (the CEC RT-950 Manager shows it
as the app's manual) and for **AI assistants** (the Manager's assistant answers "how do I ..." from it). It is not compiled into
the package: `make` checks it and writes `build/<pkg>.json` next to `build/<pkg>.cpk` (same name), with the name, version,
author, categories and description taken from `package.json` (`sdk/tools/mkmanual.py`). New packages get one from `newpkg.py`.

Write it in plain English, present tense, the words the screen shows (key names as printed on the radio: MENU, EXIT, A/B, VM, *,
#, PTT, UP / DOWN, LEFT / RIGHT, SIDE A / B, 0-9, "held" for a long press).

```json
{
 "summary": "One or two sentences: what it is for.",
 "requires": ["what must be there: permissions, data files from the Manager, GPS time, a call sign ..."],
 "screens": [{"name": "MAIN", "what": "what it shows, top to bottom"}],
 "keys": [{"key": "MENU", "action": "what it does (per screen when it differs)"}],
 "how_to": [{"task": "a thing a user wants to do", "steps": ["press ...", "then ..."]}],
 "faq": [{"q": "a question users ask", "a": "the short answer"}],
 "limits": ["what it does not do - so an assistant never promises it"]
}
```

Required: `summary`, `keys` (each with `key` and `action`), `how_to` (each with `task` and `steps`). Recommended: `requires`,
`screens`, `faq`, `limits`. Keep it true to the code: when keys change, change the manual in the same commit.

A first version to fill in comes with every new package (`newpkg.py` / `new_package`). The newer samples (`samples/gpsinfo` ...) have one too.
