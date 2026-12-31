# Security Policy

## Supported versions

Only the [latest release](https://github.com/sergiokapone/WinDjView/releases/latest) gets fixes.

## What matters here

DjVu files come from anywhere, so a document that can do more than be shown is a security problem:
a crash or a hang while decoding, reading outside of memory, a link that starts a program without
a question, or a document that damages the settings. The same is true for the update of the program
(it accepts only archives whose SHA-256 is in `SHA256SUMS.txt` of the release).

## Reporting a vulnerability

Please do not attach a harmful document to a public issue. Use
[a private report](https://github.com/sergiokapone/WinDjView/security/advisories/new) instead.
If it is not available, open an issue without details and ask for a contact.
Please add the version of the program (*Help → About*), x86 or x64, and the document.
