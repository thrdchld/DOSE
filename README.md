# Scan and Pdf Arranger

A lightweight portable Windows desktop application for arranging image pages and preparing PDF documents.

## Platform and build
- Native Win32 C++ application, 32-bit (x86)
- Intended target: Windows 7 SP1 x86 and newer
- No .NET Framework dependency
- MSVC runtime statically linked (/MT)
- No installer; no administrator privileges required to launch
- Official builds and packaging run through GitHub Actions

**Compatibility note:** setting the Windows 7 API target and building x86 does not prove runtime compatibility. A real Windows 7 SP1 x86 test is still required before support can be marked verified. Scanner operation also depends on a compatible scanner driver installed in Windows.

## Current milestone
- Import multiple JPG, JPEG, PNG, BMP, TIF, and TIFF images
- Thumbnail page list and selected-page preview
- Remove a page
- Rotate the selected page 90 degrees clockwise or counterclockwise
- Crop a page by dragging a selection over its preview
- Move a page up or down
- Export arranged pages as a multi-page PDF (each source image becomes one page; pages are JPEG-compressed)
- Acquire a scan through Windows Image Acquisition (WIA), with Color, Grayscale, Text/document, or Driver default intent choices

Not implemented yet: explicit DPI selection, saved scan profiles, and advanced scanner settings. The scan intent choices ask WIA to preset suitable driver properties; the actual color mode and quality remain dependent on what the installed scanner driver supports. DPI is not currently controlled by the app.

OCR is intentionally excluded. The interface is English-only, with no localization system or language selector.

## Development principles
- Keep the application native, small, and offline-capable.
- Avoid unnecessary runtime and third-party dependencies.
- Never claim Windows 7 runtime compatibility solely from a successful CI compile.
- Verify each milestone through GitHub Actions; no local build is required.
