# Code signing policy

Free code signing provided by [SignPath.io](https://about.signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).

## What is signed

Only `zonkey.exe` (Windows), built by the GitHub Actions workflow
[`.github/workflows/release.yml`](.github/workflows/release.yml) from a tagged commit (`v*`) of this repository.
Builds made on a developer's own machine are never signed.

## Team roles

- Committers and reviewers: [quockhanh2376](https://github.com/quockhanh2376)
- Approvers: [quockhanh2376](https://github.com/quockhanh2376)

Every signing request is approved by hand in SignPath before the signed file is published.
All members use multi-factor authentication on GitHub and SignPath.

## Privacy

This program will not transfer any information to other networked systems unless specifically requested by the user or the person installing or operating it.

Zonkey reads keystrokes only to turn Telex typing into Vietnamese text in the active window. It keeps no record of what is typed, and its settings (`zonkey.dat`, `zonkey-dict.txt`) stay next to `zonkey.exe` on the user's machine.

## Why Zonkey needs these permissions

Like every Vietnamese input method on Windows (Unikey, EVKey), Zonkey uses a low-level keyboard hook to read keys and `SendInput` to replace the typed word.
The optional "Luôn chạy với quyền admin" setting relaunches Zonkey with administrator rights and registers a Task Scheduler logon task, because Windows blocks a normal program from typing into windows that run as administrator.
