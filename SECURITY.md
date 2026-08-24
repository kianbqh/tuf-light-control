# Security policy

## Supported version

Security fixes are applied to the latest published release.

## Reporting a vulnerability

Please use GitHub's private vulnerability reporting for this repository:

<https://github.com/kianbqh/tuf-light-control/security/advisories/new>

Do not include access tokens, personal paths, account details or unrelated system logs in a public issue.

## Security boundaries

- The application talks only to the ASUS GameSDK endpoint on `127.0.0.1`.
- Routine lighting operations run without administrator privileges.
- UAC is requested only when the user explicitly starts or restarts the fixed ASUS service name.
- External Aura sessions are not forcefully taken over by default.
- Release binaries are currently unsigned; verify downloads with `SHA256SUMS.txt` from the same GitHub Release.
