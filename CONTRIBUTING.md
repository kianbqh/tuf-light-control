# Contributing

Bug reports, hardware compatibility results and focused pull requests are welcome.

## Before opening an issue

Include:

- Windows version and architecture;
- motherboard, GPU and relevant Aura device models;
- `GameSDK Service` version;
- exact reproduction steps;
- full status or error text shown by TUF Light Control.

Do not post credentials, personal paths or unrelated logs.

## Building

Use an x64 MinGW-w64 toolchain with `gcc.exe` and `windres.exe` available on `PATH`:

```powershell
.\build.ps1 -Clean
```

The build must pass `-Wall -Wextra -Wpedantic -Werror` and produce `dist\TufLight.exe`.

## Testing

Run non-hardware checks first. GUI tests are available through `scripts\Test-Gui.ps1`; `Toggle` mode changes physical lighting and must only be used intentionally on a compatible machine.

Keep changes small, preserve the zero-resident-process design, and do not silently take over an Aura session owned by another application.
