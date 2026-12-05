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
- Multi-image import and file drag-and-drop.
- Thumbnail workspace, multi-select, Ctrl+A, batch delete, Clear All, and drag reorder.
- Undo/redo for adding, removing, clearing, reordering, scanning, rotating, and cropping pages; history is limited to 50 steps.
- Rotate and crop; crop frame has edge/corner resize handles and can be moved by dragging inside it.
- Preview zoom, pan, and fit reset.
- Multi-page A4 PDF export with High/Balanced/Smaller quality settings.
- Batch JPEG/PNG image export with automatic non-overwriting filenames.
- Local workspace autosave and restore, with persisted image copies under the user's Local AppData directory.
- Common keyboard shortcuts for import, export, selection, deletion, undo/redo, and page navigation.

### Still planned
- Direct DPI controls and reusable custom scanner profiles beyond the built-in WIA intent presets.
- TWAIN as an optional scanner backend.
- PDF import and separate-PDF export, after evaluating a suitable dependency.
- Persistent output-folder preferences, more filename-conflict policies, and additional session management controls.

## Complete planned workflow

### 1. Scan and import
- WIA scanning using installed Windows scanner drivers.
- Reusable scan profiles with DPI, color mode, and quality preferences where the driver exposes those settings.
- Import multiple JPG, JPEG, PNG, BMP, TIF, and TIFF images through file picker and drag-and-drop.
- Evaluate TWAIN as a secondary scanner backend after the WIA profile workflow is stable.

### 2. Organize pages
- Thumbnail/page workspace with clear selected-page state.
- Multi-select pages.
- Drag-and-drop page reordering, retaining keyboard/button alternatives.
- Remove one or multiple pages and clear the workspace.
- Undo and redo for page operations and image edits.
- Rotate pages left/right.
- Crop with visible edge/corner handles; drag inside the crop frame to move it and drag the boundary to resize it.
- Preview with fit, zoom, pan, and page navigation.

### 3. Export and files
- Multi-page PDF export, fixed A4, portrait/landscape chosen per page.
- PDF image quality presets: High, Balanced, Smaller.
- Export selected/all pages as JPEG or PNG.
- Output-folder preference and filename conflict handling.
- Evaluate importing existing PDFs and exporting separate PDFs as an advanced extension; these require a PDF parsing/rendering dependency and are not assumed to be free of packaging or Windows 7 compatibility costs.

### 4. Session and usability
- Restore the previous working session after restart.
- Keyboard shortcuts for common page and preview actions.
- Clear status/error messages and confirmation for destructive operations.
- Responsive layout when the window is resized.

## Next implementation batches
1. **Output workflow:** persistent output folder, additional filename conflict policies, and PDF export hardening.
2. **Scanner workflow:** investigate direct WIA DPI controls and custom profile storage without changing the known-good acquisition route.
3. **Session and usability:** session management controls, further keyboard shortcuts, and layout/error-handling polish.
4. **Advanced compatibility:** assess TWAIN and PDF import/export extensions separately before adopting dependencies.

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
