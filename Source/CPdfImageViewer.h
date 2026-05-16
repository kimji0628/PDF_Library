#pragma once

#include "pch.h"

// CPdfImageViewer: PDFium-based page rasterization (no text extraction in this phase).
// Implementation details (FPDF_DOCUMENT, FPDF_TEXTPAGE, etc.) stay in the .cpp file
// so text/search features can be added later without changing the public contract.

class CPdfImageViewer
{
public:
	CPdfImageViewer();
	~CPdfImageViewer();

	bool OpenPdfFile(const CString& strPdfPath);
	void Close();

	bool IsOpened() const;
	int GetPageCount() const;

	bool GetPageSize(int nPageIndex, double& pageWidth, double& pageHeight) const;

	bool RenderPageToBitmap(
		int nPageIndex,
		int nWidth,
		int nHeight,
		HBITMAP& hBitmap);

	bool DrawPage(
		CDC* pDC,
		int nPageIndex,
		const CRect& rcDraw);

private:
	void* m_pDocument; // FPDF_DOCUMENT (opaque in header)

	CPdfImageViewer(const CPdfImageViewer&) = delete;
	CPdfImageViewer& operator=(const CPdfImageViewer&) = delete;
};
