#include "../src/pdfium_import.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <iostream>
using namespace Gdiplus;

static std::string MakeSmokePdf() {
    std::string pdf = "%PDF-1.4\n";
    std::vector<unsigned long long> offsets(6, 0);
    auto object = [&](int id, const std::string& body) {
        offsets[id] = static_cast<unsigned long long>(pdf.size());
        pdf += std::to_string(id) + " 0 obj\n" + body + "\nendobj\n";
    };

    object(1, "<< /Type /Catalog /Pages 2 0 R >>");
    object(2, "<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
    object(3, "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] "
              "/Resources << /Font << /F1 4 0 R >> >> /Contents 5 0 R >>");
    object(4, "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>");

    const std::string content = "BT /F1 24 Tf 72 720 Td (PDFium import smoke test) Tj ET\n";
    std::ostringstream stream;
    stream << "<< /Length " << content.size() << " >>\nstream\n"
           << content << "endstream";
    object(5, stream.str());

    const unsigned long long xrefOffset = static_cast<unsigned long long>(pdf.size());
    pdf += "xref\n0 6\n0000000000 65535 f \n";
    for (int i = 1; i <= 5; ++i) {
        std::ostringstream row;
        row << std::setw(10) << std::setfill('0') << offsets[i] << " 00000 n \n";
        pdf += row.str();
    }
    std::ostringstream trailer;
    trailer << "trailer\n<< /Size 6 /Root 1 0 R >>\nstartxref\n"
            << xrefOffset << "\n%%EOF\n";
    pdf += trailer.str();
    return pdf;
}

int wmain() {
    GdiplusStartupInput startup;
    ULONG_PTR token = 0;
    if (GdiplusStartup(&token, &startup, nullptr) != Ok) return 10;

    wchar_t tempRoot[MAX_PATH] = {};
    wchar_t tempName[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, tempRoot) ||
        !GetTempFileNameW(tempRoot, L"SPA", 0, tempName)) {
        GdiplusShutdown(token);
        return 11;
    }

    DeleteFileW(tempName);
    if (!CreateDirectoryW(tempName, nullptr)) {
        GdiplusShutdown(token);
        return 12;
    }

    std::wstring folder = tempName;
    std::wstring pdfPath = folder + L"\\smoke.pdf";
    {
        std::ofstream pdf(pdfPath, std::ios::binary | std::ios::trunc);
        const std::string data = MakeSmokePdf();
        pdf.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!pdf.good()) {
            DeleteFileW(pdfPath.c_str());
            RemoveDirectoryW(folder.c_str());
            GdiplusShutdown(token);
            return 13;
        }
    }

    std::vector<std::wstring> pages;
    std::wstring error;
    bool ok = PdfImport::RenderPdfToImages(pdfPath, folder, pages, error);
    if (ok && pages.size() == 1) {
        Image image(pages[0].c_str());
        ok = image.GetLastStatus() == Ok && image.GetWidth() > 0 && image.GetHeight() > 0;
    } else {
        ok = false;
    }

    for (const auto& page : pages) DeleteFileW(page.c_str());
    DeleteFileW(pdfPath.c_str());
    RemoveDirectoryW(folder.c_str());
    GdiplusShutdown(token);

    if (!ok) {
        std::wcerr << L"PDFium smoke test failed: " << error << std::endl;
        return 14;
    }
    std::wcout << L"PDFium smoke test passed: one PDF page rendered to JPEG." << std::endl;
    return 0;
}
