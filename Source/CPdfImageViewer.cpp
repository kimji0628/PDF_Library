#include "pch.h"
#include "CPdfImageViewer.h"

#include "fpdfview.h"

#include <mutex>

namespace {

std::mutex g_pdfiumMutex;
int g_pdfiumClients = 0;

void EnsurePdfiumLocked()
{
	if (g_pdfiumClients == 0)
	{
		FPDF_LIBRARY_CONFIG cfg{};
		cfg.version = 2;
		cfg.m_pUserFontPaths = nullptr;
		cfg.m_pIsolate = nullptr;
		cfg.m_v8EmbedderSlot = 0;
		FPDF_InitLibraryWithConfig(&cfg);
	}
	++g_pdfiumClients;
}

void ReleasePdfiumLocked()
{
	if (g_pdfiumClients <= 0)
		return;
	if (--g_pdfiumClients == 0)
		FPDF_DestroyLibrary();
}

bool CStringToUtf8Path(const CString& strWide, CStringA& outUtf8)
{
#ifdef UNICODE
	if (strWide.IsEmpty())
	{
		outUtf8.Empty();
		return true;
	}
	int cb = WideCharToMultiByte(CP_UTF8, 0, strWide, -1, nullptr, 0, nullptr, nullptr);
	if (cb <= 0)
		return false;
	char* buf = outUtf8.GetBuffer(cb);
	WideCharToMultiByte(CP_UTF8, 0, strWide, -1, buf, cb, nullptr, nullptr);
	outUtf8.ReleaseBuffer();
	return true;
#else
	outUtf8 = strWide;
	return true;
#endif
}

} // namespace

/*
	Sample usage (Dialog / View OnPaint):

		CPdfImageViewer pdf;
		if (pdf.OpenPdfFile(_T(".\\Data\\sample.pdf")))
		{
			CRect rcClient;
			GetClientRect(&rcClient);
			CPaintDC dc(this);
			pdf.DrawPage(&dc, 0, rcClient);
		}

		// Or render to a DIB for caching / zoom:
		HBITMAP hBmp = nullptr;
		if (pdf.RenderPageToBitmap(0, 800, 1100, hBmp))
		{
			// ... use hBmp ...
			if (hBmp)
				::DeleteObject(hBmp);
		}
*/

CPdfImageViewer::CPdfImageViewer()
	: m_pDocument(nullptr)
{
}

CPdfImageViewer::~CPdfImageViewer()
{
	Close();
}

bool CPdfImageViewer::OpenPdfFile(const CString& strPdfPath)
{
	Close();

	CStringA pathUtf8;
	if (!CStringToUtf8Path(strPdfPath, pathUtf8))
		return false;

	{
		std::lock_guard<std::mutex> lock(g_pdfiumMutex);
		EnsurePdfiumLocked();
	}

	FPDF_DOCUMENT doc = FPDF_LoadDocument(pathUtf8.GetString(), nullptr);
	if (!doc)
	{
		std::lock_guard<std::mutex> lock(g_pdfiumMutex);
		ReleasePdfiumLocked();
		return false;
	}

	m_pDocument = doc;
	return true;
}

void CPdfImageViewer::Close()
{
	if (!m_pDocument)
		return;

	FPDF_CloseDocument(static_cast<FPDF_DOCUMENT>(m_pDocument));
	m_pDocument = nullptr;

	std::lock_guard<std::mutex> lock(g_pdfiumMutex);
	ReleasePdfiumLocked();
}

bool CPdfImageViewer::IsOpened() const
{
	return m_pDocument != nullptr;
}

int CPdfImageViewer::GetPageCount() const
{
	if (!m_pDocument)
		return 0;
	return FPDF_GetPageCount(static_cast<FPDF_DOCUMENT>(m_pDocument));
}

bool CPdfImageViewer::GetPageSize(int nPageIndex, double& pageWidth, double& pageHeight) const
{
	if (!m_pDocument)
		return false;
	const int nPages = FPDF_GetPageCount(static_cast<FPDF_DOCUMENT>(m_pDocument));
	if (nPageIndex < 0 || nPageIndex >= nPages)
		return false;
	const int ok = FPDF_GetPageSizeByIndex(
		static_cast<FPDF_DOCUMENT>(m_pDocument),
		nPageIndex,
		&pageWidth,
		&pageHeight);
	return ok != 0 && pageWidth > 0.0 && pageHeight > 0.0;
}

bool CPdfImageViewer::RenderPageToBitmap(
	int nPageIndex,
	int nWidth,
	int nHeight,
	HBITMAP& hBitmap)
{
	if (!m_pDocument || nWidth <= 0 || nHeight <= 0)
		return false;
	if (nPageIndex < 0 || nPageIndex >= GetPageCount())
		return false;

	FPDF_PAGE page = FPDF_LoadPage(static_cast<FPDF_DOCUMENT>(m_pDocument), nPageIndex);
	if (!page)
		return false;

	FPDF_BITMAP pdfBmp = FPDFBitmap_Create(nWidth, nHeight, 1);
	if (!pdfBmp)
	{
		FPDF_ClosePage(page);
		return false;
	}

	FPDFBitmap_FillRect(pdfBmp, 0, 0, nWidth, nHeight, 0xFFFFFFFF);
	FPDF_RenderPageBitmap(pdfBmp, page, 0, 0, nWidth, nHeight, 0, 0);
	FPDF_ClosePage(page);

	const int srcStride = FPDFBitmap_GetStride(pdfBmp);
	const void* srcBuf = FPDFBitmap_GetBuffer(pdfBmp);
	if (!srcBuf || srcStride <= 0)
	{
		FPDFBitmap_Destroy(pdfBmp);
		return false;
	}

	BITMAPINFOHEADER bih{};
	bih.biSize = sizeof(bih);
	bih.biWidth = nWidth;
	bih.biHeight = -nHeight;
	bih.biPlanes = 1;
	bih.biBitCount = 32;
	bih.biCompression = BI_RGB;

	BITMAPINFO bi{};
	bi.bmiHeader = bih;

	void* dibBits = nullptr;
	HDC hdcScreen = ::GetDC(nullptr);
	HBITMAP hDib = ::CreateDIBSection(
		hdcScreen,
		&bi,
		DIB_RGB_COLORS,
		&dibBits,
		nullptr,
		0);
	::ReleaseDC(nullptr, hdcScreen);

	if (!hDib || !dibBits)
	{
		FPDFBitmap_Destroy(pdfBmp);
		return false;
	}

	const int dstStride = ((nWidth * 32 + 31) / 32) * 4;
	const size_t rowCopy = static_cast<size_t>(nWidth) * 4u;
	const auto* src = static_cast<const BYTE*>(srcBuf);
	auto* dst = static_cast<BYTE*>(dibBits);
	for (int y = 0; y < nHeight; ++y)
	{
		::memcpy(dst + static_cast<size_t>(y) * dstStride, src + static_cast<size_t>(y) * srcStride, rowCopy);
		if (static_cast<size_t>(dstStride) > rowCopy)
			::memset(dst + static_cast<size_t>(y) * dstStride + rowCopy, 0, static_cast<size_t>(dstStride) - rowCopy);
	}

	FPDFBitmap_Destroy(pdfBmp);

	if (hBitmap)
		::DeleteObject(hBitmap);
	hBitmap = hDib;
	return true;
}

bool CPdfImageViewer::DrawPage(CDC* pDC, int nPageIndex, const CRect& rcDraw)
{
	if (!pDC || !m_pDocument)
		return false;
	const int w = rcDraw.Width();
	const int h = rcDraw.Height();
	if (w <= 0 || h <= 0)
		return false;
	if (nPageIndex < 0 || nPageIndex >= GetPageCount())
		return false;

	FPDF_PAGE page = FPDF_LoadPage(static_cast<FPDF_DOCUMENT>(m_pDocument), nPageIndex);
	if (!page)
		return false;

	const int saved = pDC->SaveDC();
	if (saved)
		pDC->IntersectClipRect(&rcDraw);

	// Smoother scaled PDF output (GDI stretch quality similar to common viewers)
	pDC->SetStretchBltMode(HALFTONE);
	::SetBrushOrgEx(pDC->GetSafeHdc(), 0, 0, nullptr);

	const BOOL ok = FPDF_RenderPage(
		pDC->GetSafeHdc(),
		page,
		rcDraw.left,
		rcDraw.top,
		w,
		h,
		0,
		0);
	if (saved)
		pDC->RestoreDC(-1);
	FPDF_ClosePage(page);
	return ok != FALSE;
}
