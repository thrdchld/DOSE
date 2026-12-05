# Feature Roadmap

This roadmap combines the accepted project blueprint with the workflow ideas in the supplied offline HTML reference and the feature direction of NAPS2. It is an implementation plan for this native Win32 application, not a promise of complete NAPS2 parity.

## Product constraints
- Native Win32 C++ x86, portable ZIP, offline-capable.
- Intended target: Windows 7 SP1 x86 and newer; runtime support remains unverified until tested on a real Windows 7 system.
- GitHub Actions is the only build environment.
- Keep the working WIA acquisition path stable.
- A4 is the only PDF page size. Orientation is selected automatically; images are fitted proportionally without stretching.
- English UI only. No OCR, searchable text, .NET runtime, installer, or administrator requirement.

## Current implementation status

### Implemented in the native app
- WIA acquisition dialog with persistent Color, Grayscale, Text, and Driver default presets using WIA intent and bias values.
- Multi-image and multi-page PDF import; PDF pages are rendered into the shared image-page workspace.
- Drag-and-drop import for PDF and image files.
- Thumbnail workspace, multi-select, Ctrl+A, batch delete, Clear All, and drag reorder.
- Undo/redo for adding, removing, clearing, reordering, scanning, rotating, and cropping pages; history is limited to 50 steps.
- Rotate and crop; crop frame has edge/corner resize handles and can be moved by dragging inside it.
- Preview zoom, pan, and fit reset.
- Merged multi-page A4 PDF export and separate-PDF export, with selected-page or all-page behavior.
- PDF quality presets: High, Balanced, and Smaller.
- Batch JPEG/PNG image export with automatic non-overwriting filenames.
- Remembered export folder.
- Local workspace autosave and restore, with persisted image copies under the user's Local AppData directory.
- Common keyboard shortcuts for import, export, selection, deletion, undo/redo, and page navigation.

### Still planned
- Direct DPI controls and reusable custom scanner profiles beyond the built-in WIA intent presets.
- TWAIN as an optional scanner backend.
- Password entry for encrypted PDFs, if later needed.
- More filename-conflict policies and session management controls.

## Complete planned workflow

### 1. Scan and import
- WIA scanning using installed Windows scanner drivers.
- Reusable scan profiles with DPI, color mode, and quality preferences where the driver exposes those settings.
- Import multiple JPG, JPEG, PNG, BMP, TIF, and TIFF images through file picker and drag-and-drop.
- Evaluate TWAIN as a secondary scanner backend after the WIA profile workflow is stable.
- PDF import through the bundled x86 PDFium runtime; pages are rasterized at 200 DPI before entering the shared workspace.

### 2. Organize pages
- Thumbnail/page workspace with clear selected-page state.
- Multi-select pages.
- Drag-and-drop page reordering, retaining keyboard/button alternatives.
- Remove one or multiple pages and clear the workspace.
- Undo and redo for page operations and image edits.
- Rotate pages left/right.
- Crop with visible edge/corner handles; drag inside the crop frame to move it and drag the boundary to resize it.
- Preview with fit, zoom, pan, and page navigation.

### PDF import behavior
- PDF pages are rasterized to ordinary page images at 200 DPI, then use the existing workspace editing and export path.
- The bundled PDFium binary is sourced from NAPS2.Pdfium.Binaries 1.3.0, which lists Windows 7+ x86 support.
- Password-protected/damaged PDFs are rejected with an import error; imported vector/text structure is not retained.

### 3. Export and files
- Multi-page PDF export, fixed A4, portrait/landscape chosen per page.
- Merged or separate PDF output.
- PDF image quality presets: High, Balanced, Smaller.
- Export selected/all pages as JPEG or PNG.
- Remembered output folder and automatic non-overwriting filenames.
- Further filename-conflict policies remain optional polish.

### 4. Session and usability
- Restore the previous working session after restart.
- Keyboard shortcuts for common page and preview actions.
- Clear status/error messages and confirmation for destructive operations.
- Responsive layout when the window is resized.

## Next implementation batches
1. **Scanner workflow:** investigate direct WIA DPI controls and custom profile storage without changing the known-good acquisition route.
2. **Advanced compatibility:** evaluate PDF import and TWAIN separately, checking license, binary size, x86 build support, and Windows 7 runtime requirements before adoption.
3. **Session and usability:** session management controls, more filename-conflict policies, and layout/error-handling polish.

Each batch should be implemented as a coherent change and built by GitHub Actions. The user should not need to test every small control change; hands-on testing is reserved for meaningful integrated milestones and hardware-dependent behavior.

## Risks and acceptance criteria
- A successful CI build proves compilation and packaging, not scanner operation or Windows 7 runtime compatibility.
- WIA intent and bias are requests to the driver; driver support and interpretation vary. DPI remains device/driver dependent.
- TWAIN support requires a separate driver interface and additional compatibility testing.
- PDF import/rendering requires a suitable library. Dependency size, license, x86 support, and Windows 7 support must be checked before inclusion.
- Session autosave copies working images into Local AppData. Large documents therefore consume local disk space.
- The app can be released as a usable beta with known limitations, provided core scan/import, page organization, crop/rotate, session restore, and A4 PDF export work and known issues are documented.

## Explicitly out of scope
- OCR and searchable PDF text.
- Non-A4 PDF page sizes.
- .NET runtime or installer-based deployment.
- Multilingual UI.
