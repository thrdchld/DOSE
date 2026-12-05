# Feature Roadmap

This roadmap follows the supplied `pdf_arranger_offline.html` as the primary UI reference and NAPS2 as the workflow reference. The native Win32 application should reproduce the useful layout and interaction patterns without embedding a browser engine or copying the HTML implementation.

## Product constraints
- Native Win32 C++ x86, portable ZIP, offline-capable.
- Intended target: Windows 7 SP1 x86 and newer; runtime support remains unverified until tested on a real Windows 7 system.
- GitHub Actions is the only build environment.
- Keep the working WIA acquisition path stable.
- A4 is the only PDF page size. Orientation is selected automatically; images are fitted proportionally without stretching.
- No OCR, searchable text, TWAIN, .NET runtime, installer, administrator requirement, or multilingual UI.
- Performance and predictable responsiveness take priority over adding more features.

## Current implementation status

### Implemented
- WIA acquisition with Color, Grayscale, Text, and Driver default presets.
- Multi-image and multi-page PDF import into one shared page workspace.
- Drag-and-drop file import.
- Thumbnail page grid, native multi-select, Ctrl+A, batch delete, Clear All, and multi-page drag reorder.
- Undo/redo for page operations and edits, up to 50 steps.
- Background image/PDF import and background PDF/JPEG/PNG export workers.
- Grouped native toolbar and resizable thumbnail workspace; removing the permanently visible preview and moving editing into a double-click page editor is the next UI task.
- Crop, rotate, zoom, pan, and fit reset; direct-drag crop selection is implemented, editor-window workflow remains to be completed.
- Merged multi-page A4 PDF export and separate-PDF export.
- JPEG/PNG batch export.
- Local workspace autosave and restore.
- Common keyboard shortcuts.

### Remaining performance concerns
- Workspace rebuild still deletes and reinserts all ListView items after page mutations; selection-only changes already use direct selection updates, but reorder/undo still rebuild the view.
- Session persistence still runs synchronously from workspace rebuild and may copy page assets on the UI thread.
- WIA acquisition remains synchronous while the scanner driver is working.
- Thumbnail and preview bitmap caches are implemented, but there is no measured end-to-end benchmark yet.
- These are code-level bottleneck candidates; measure before/after timings and validate on realistic multi-page documents rather than assuming every one causes the user's observed slowdown.

## Next implementation batches

### 1. Performance and responsiveness (first priority)

**Implemented:** Per-page thumbnail caching reuses cached images across workspace rebuilds and validates them against source path, file size, and last-write timestamp. A changed source gets a refreshed thumbnail; undo/redo snapshots retain independent image-list entries when a page is replaced. A bounded decoded preview bitmap cache also avoids repeatedly decoding the selected source during redraw, zoom, pan, and crop interaction.

**Implemented:** Image/PDF decoding and rendering during import run on a worker thread. PDF encoding and JPEG/PNG image export also run on a worker thread; UI updates and result dialogs return to the main thread. These operations currently wait for completion before the app closes; progress reporting and cancellation are not yet implemented.
- Profile import, thumbnail generation, selection, reorder, crop, preview, autosave, scan, and export with realistic image sizes and page counts.
- Cache thumbnails and reuse them when the underlying page image has not changed.
- Avoid rebuilding all thumbnails for selection-only changes or simple page reordering.
- Separate UI updates from expensive file/image processing; move safe long-running work off the UI thread with progress and cancellation where appropriate.
- Make session persistence incremental and avoid recopying unchanged page assets.
- Reduce repeated image decoding and unnecessary full-resolution allocations.
- Preserve undo/redo, session recovery, and file integrity.
- Record before/after timings and memory use in CI or a reproducible test harness where practical.

### 2. Native UI redesign to match the supplied HTML (in progress)
Treat `pdf_arranger_offline.html` as the visual and interaction specification:
- **Implemented:** grouped native toolbar for import/scan, export, undo/redo, page edits, and cleanup.
- **Implemented:** responsive ListView thumbnail grid. **Remaining:** remove the permanent preview panel and open a dedicated editor on page double-click.
- **Implemented:** native Ctrl/Shift multi-selection and batch movement of selected pages through drag-and-drop.
- **Implemented:** visible blue insertion marker while dragging pages.
- **Remaining:** validate drag-marquee selection and insertion behavior on Windows 7/10/11; refine only if runtime testing exposes issues.
- Page cards should continue to show clear selection state, portrait/landscape proportions, and useful page labels.
- Bottom status bar showing page count, selection count, and operation status.
- Cleaner native dialogs for export options, output folder settings, and destructive-action confirmation, adapting only workflows that make sense for a desktop application.
- Keep editing out of the main workspace; open the page editor only when a page is double-clicked.
- Recreate the design using native Win32 controls/custom drawing; do not introduce WebView, Electron, browser runtime, or HTML rendering dependency.

### 3. Scanner settings (later, not a current priority)
- Consider direct WIA DPI controls and reusable profiles only after performance and UI work are stable.
- Keep the existing WIA driver dialog and current presets working.
- Do not add TWAIN.

## Out of scope
- OCR and searchable PDF text.
- TWAIN scanner backend.
- Non-A4 PDF page sizes.
- .NET runtime, installer, or administrator requirement.
- Multilingual UI.

## Risks and acceptance criteria
- A successful CI build proves compilation and packaging, not Windows 7 runtime compatibility or scanner operation.
- WIA settings vary by scanner driver; direct DPI controls can only be offered where the device exposes them.
- PDF pages are rasterized at 200 DPI; selectable text and vector structure are not preserved.
- Performance improvements must be measured on representative batches and must not regress editing, undo/redo, autosave recovery, or export correctness.
- UI redesign must preserve the existing core workflows and remain usable at the target Windows 7 x86 baseline.
- Build and automated tests run through GitHub Actions only. Real scanner and Windows 7 compatibility checks remain hardware/OS dependent.
