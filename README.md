# Scan and Pdf Arranger

A lightweight portable Windows desktop application for arranging scanned or imported image pages and exporting PDF documents.

## Platform and build
- Native Win32 C++ application, 32-bit (x86)
- Intended target: Windows 7 SP1 x86 and newer
- No .NET Framework dependency; MSVC runtime statically linked (/MT)
- No installer; no administrator privileges required to launch
- Official builds and packaging run through GitHub Actions

**Compatibility note:** a successful x86 build does not prove Windows 7 runtime compatibility. A real Windows 7 SP1 x86 test is still required. Scanner operation depends on a compatible scanner driver installed in Windows.

## Implemented features

### Scan and import
- WIA acquisition dialog
- Scan presets: Color, Grayscale, Text, and Driver default, with quality/size bias
- Last-used scan preset is saved locally
- Import multiple JPG, JPEG, PNG, BMP, TIF, and TIFF images
- Drag and drop image files into the application

Scan presets use the WIA acquisition intent and bias values to ask the scanner driver to prepare suitable settings. Drivers may interpret or ignore these requests. DPI and other device-specific controls remain in the driver's WIA dialog. See [WIA image intent](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/wiaaut/-wiaaut-wiaimageintent) and [WIA image bias](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/wiaaut/-wiaaut-wiaimagebias).

### Page organization and editing
- Thumbnail page list and selected-page preview
- Multi-select pages, including Ctrl+A
- Drag-and-drop page reordering, plus Move Up and Move Down
- Remove selected pages with the button or Delete key
- Clear All with confirmation
- Undo and redo recent page operations and edits with buttons or Ctrl+Z / Ctrl+Y; up to 50 history steps
- Rotate pages 90 degrees clockwise or counterclockwise
- Crop using visible edge and corner handles; drag inside the crop frame to move the selection
- Zoom the preview with the mouse wheel, pan by right-dragging, and double-click to reset fit

### Export and session
- Export selected pages, or all pages when none are selected, as one merged PDF or separate PDFs
- Fixed A4 PDF pages, automatically using portrait or landscape orientation
- Images fit proportionally inside A4 with centered placement; no stretching or automatic cropping
- PDF image quality: High (90), Balanced (80), or Smaller file (65)
- Export selected pages, or all pages when none are selected, as JPEG or PNG
- Automatically avoid overwriting existing image/PDF files by adding a numbered suffix
- Remember the last export folder
- Automatically save and restore the last workspace between launches

Keyboard shortcuts:
- Ctrl+O: Import images
- Ctrl+S: Export PDF
- Ctrl+Shift+S: Save images
- Ctrl+A: Select all pages
- Delete: Remove selected pages
- Ctrl+Z / Ctrl+Y: Undo / Redo
- Page Up / Page Down: Previous / next page
- Home / End: First / last page

Session data, scan preferences, output-folder preference, and persisted page copies are stored locally in the user's Local AppData folder under ScanAndPdfArranger. Imported or edited page images are copied there so the saved workspace does not depend on temporary scan/edit files remaining available. Large workspaces therefore consume local disk space.

OCR and searchable text are intentionally excluded.

## Planned, not implemented
- Direct DPI controls and reusable custom scanner profiles beyond the built-in WIA intent presets
- TWAIN as an additional scanner backend
- Import existing PDF documents; this requires a PDF parsing/rendering dependency to be evaluated for x86 and Windows 7 compatibility
- More filename-conflict policies and session management controls

## Development principles
- Keep the application native, small, and offline-capable.
- Avoid unnecessary runtime and third-party dependencies.
- Never claim Windows 7 runtime compatibility solely from a successful CI compile.
- Verify each implementation milestone through GitHub Actions; no local build is required.
- Prefer integrated feature batches over hands-on testing after every small change.
