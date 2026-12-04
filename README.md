# Scan and Pdf Arranger

A lightweight portable Windows desktop application for arranging scanned or imported image pages and exporting PDF documents.

## Platform and build
- Native Win32 C++ application, 32-bit (x86)
- Intended target: Windows 7 SP1 x86 and newer
- No .NET Framework dependency
- MSVC runtime statically linked (/MT)
- No installer; no administrator privileges required to launch
- Official builds and packaging run through GitHub Actions

**Compatibility note:** setting the Windows 7 API target and building x86 does not prove runtime compatibility. A real Windows 7 SP1 x86 test is still required before support can be marked verified. Scanner operation depends on a compatible scanner driver installed in Windows.

## Current features
- Import multiple JPG, JPEG, PNG, BMP, TIF, and TIFF images through the file picker or by dragging files into the application
- Thumbnail page list and selected-page preview
- Remove pages and move pages up or down
- Rotate pages 90 degrees clockwise or counterclockwise
- Crop a page by dragging a selection over its preview
- Export arranged pages as a multi-page PDF
- Export every PDF page on A4 paper, automatically using portrait or landscape orientation to match the source image
- Fit images proportionally inside A4 with centered placement; no stretching or automatic cropping
- Choose PDF image quality during export: High (90), Balanced (80), or Smaller file (65)
- Acquire a scan through the Windows Image Acquisition (WIA) acquisition dialog; scanner-specific options are controlled by the installed driver

PDF pages use A4 dimensions. Each image is scaled proportionally to fit within the page and centered, leaving white margins where needed. The app does not stretch or crop the image during export; use the Crop tool to remove unwanted areas before exporting. OCR and searchable text are intentionally excluded.

## Not implemented yet
- Saved scan profiles
- PDF page-size presets (such as A4 and Letter)
- Advanced scanner settings outside the standard WIA acquisition dialog

## Development principles
- Keep the application native, small, and offline-capable.
- Avoid unnecessary runtime and third-party dependencies.
- Never claim Windows 7 runtime compatibility solely from a successful CI compile.
- Verify each milestone through GitHub Actions; no local build is required.
