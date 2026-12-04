# Scan and Pdf Arranger

Lightweight Windows desktop application for scanning documents, arranging pages, and exporting PDF files.

## Platform target

- Windows 7 Service Pack 1, 32-bit and 64-bit (initial compatibility target)
- .NET Framework 4.8
- Windows Forms
- Application platform target: x86
- Build and packaging: GitHub Actions only

Windows 7 requires the .NET Framework 4.8 runtime to be installed. This project does not bundle or install the runtime.

## Build policy

All official builds run on GitHub Actions using a Windows runner. No local build is required. Successful CI builds publish a ZIP artifact containing the application output.

## Current status

The repository is being initialized. The first milestone establishes a reproducible x86 build and a lightweight application shell. Scanner integration (WIA/TWAIN), page editing, and PDF export will be implemented and tested in subsequent milestones.

## Development principles

- Keep the UI lightweight; use native Windows Forms controls.
- Keep the application offline-capable.
- Prefer x86-compatible dependencies and avoid modern runtime requirements that exclude Windows 7.
- Do not claim Windows 7 runtime compatibility solely because compilation succeeds; validate on Windows 7 SP1 separately.

## License

License will be selected before distributing builds that include third-party components.
