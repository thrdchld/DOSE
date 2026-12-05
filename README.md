# DOSE — Document Scan and Edit

A lightweight portable Windows desktop application for scanning, arranging, editing, and exporting document pages.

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
- Import multi-page PDF documents and multiple JPG, JPEG, PNG, BMP, TIF, and TIFF images
- PDF pages are rendered at 200 DPI into the same editable page workspace as imported images and scans
- Drag and drop PDF and image files into the application

Scan presets use the WIA acquisition intent and bias values to ask the scanner driver to prepare suitable settings. Drivers may interpret or ignore these requests. DPI and other device-specific controls remain in the driver's WIA dialog. See [WIA image intent](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/wiaaut/-wiaaut-wiaimageintent) and [WIA image bias](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/wiaaut/-wiaaut-wiaimagebias).

### Page organization and editing
- Thumbnail page workspace; double-click a page to open the dedicated editor window.
- Multi-select pages, including Ctrl+A
- Drag-and-drop page reordering, plus Move Up and Move Down
- Remove selected pages with the button or Delete key
- Clear All with confirmation
- Undo and redo recent page operations and edits with buttons or Ctrl+Z / Ctrl+Y; up to 50 history steps
- Rotate pages 90 degrees clockwise or counterclockwise
- Crop selection starts with a direct drag anywhere on the page; a click without dragging does not alter the selection. Drag inside the selection to move it, or outside to draw a new selection. Use Reset Crop or Esc to clear the selection.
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
- Ctrl+O: Import PDF and image files
- Ctrl+S: Export PDF
- Ctrl+Shift+S: Save images
- Ctrl+A: Select all pages
- Delete: Remove selected pages
- Ctrl+Z / Ctrl+Y: Undo / Redo
- Page Up / Page Down: Previous / next page
- Home / End: First / last page

Session data, scan preferences, output-folder preference, and persisted page copies are stored locally in the user's Local AppData folder under ScanAndPdfArranger (legacy data folder retained to preserve existing sessions). Imported or edited page images are copied there so the saved workspace does not depend on temporary scan/edit files remaining available. Large workspaces therefore consume local disk space.

OCR and searchable text are intentionally excluded.

## PDF import notes
- PDF rendering uses the x86 PDFium runtime bundled beside the executable; the runtime is sourced from the NAPS2.Pdfium.Binaries package (version 1.3.0).
- Imported PDF pages are rasterized at 200 DPI and become ordinary workspace images. They can be reordered, cropped, rotated, deleted, and exported with scanned or imported image pages.
- Password-protected or damaged PDFs are reported as failed imports; password entry is not implemented.
- PDF import is raster-based, so original selectable text, vector content, and PDF layers are not preserved. OCR/searchable text is intentionally excluded.

## Next development priorities

1. Refine the double-click editor workflow and validate crop interactions on Windows.
2. Continue prioritizing responsiveness, low memory use, and a simple thumbnail-first workspace.
3. Refine native Win32 styling only where it improves clarity without adding heavy dependencies.

TWAIN and OCR are intentionally not part of the project scope. The HTML file is a design and interaction reference; the application remains a native Win32 program and will not embed a browser engine.

## Development principles
- Keep the application native, small, and offline-capable.
- Avoid unnecessary runtime and third-party dependencies.
- Never claim Windows 7 runtime compatibility solely from a successful CI compile.
- Verify each implementation milestone through GitHub Actions; no local build is required.
- Prefer integrated feature batches over hands-on testing after every small change.
