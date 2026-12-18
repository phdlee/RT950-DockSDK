# Giving your app to other people

## Before you publish

* `package.json`: `name` (the identity: the same name = an update, keep it), `version` (raise it for every release), `author`,
  `desc` (one line), `description` (40..1000 bytes: what it does, for whom, how to use it), 1..3 `categories`, only the `perms` it needs.
* `dock_api`: the lowest Dock version the app runs on. Without it a package needs the Dock version of this SDK; a radio with an older
  Dock refuses to start it ("needs a newer Dock"). Lower it only when the code checks `dk->version` / `<module>->h.ver` before it uses
  newer calls (VERSIONS.md).
* Its `test.json` passes, you looked at the screenshots, and the app ran on a real radio (TESTING.md, "What only a radio can show").
* If it transmits: TX_RULES.md.
* Licence: an app contains the SDK's start-up code, which is GPL version 3 (`LICENSE`). Give the app's source too, for example a link in `description`.
* Everything in the package is yours to give: no ROMs, recordings, fonts or pictures without a licence that allows it.

## Ways to install

* CEC RT-950 Manager, page **Apps**: install a `.cpk` file from the PC.
* `python -I sdk/tools/cpkinstall.py install COM5 build/myapp.cpk` (the programming cable).

## The App Store

https://phdlee.github.io/RT950-AppStore/ - free, needs a GitHub account:

1. Put the `.cpk` into a `.zip` (GitHub issues do not take `.cpk` files; zip at most 2 MB, package at most 128 KB).
2. Open https://github.com/phdlee/RT950-AppStore/issues/new?template=upload-app.yml, drop the zip and up to 6 screenshots (PNG / JPEG, the
   first one is shown on the app's card; the emulator's screenshots are fine), submit.
3. An automatic check reads the package (format, CRC, size, slot limits, `description`). About a minute later a comment says that
   the app is online, or what to fix.

An update is the same way: the same package name and a higher version. An app belongs to the GitHub account that uploaded it first.
Uploading publishes the app for everyone: an AI agent does it only when the user asked for exactly that.
