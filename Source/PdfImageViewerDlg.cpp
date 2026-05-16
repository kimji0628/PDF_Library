#include "pch.h"
#include "PdfImageViewerDlg.h"
#include "afxdialogex.h"
#include "afxdlgs.h"

#include <algorithm>
#include <cmath>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace {
constexpr int kStatusBarHeightPx = 24;
constexpr COLORREF kViewerCanvas = RGB(240, 240, 240);
constexpr COLORREF kPagePaper = RGB(255, 255, 255);
constexpr COLORREF kPageBorder = RGB(0, 0, 0);
constexpr COLORREF kThumbPanelBg = RGB(245, 245, 245);
constexpr COLORREF kThumbCurrentBorder = RGB(0, 120, 215);
constexpr COLORREF kThumbIdleBorder = RGB(190, 190, 190);
constexpr int kThumbLabelHeight = 18;
constexpr double kZoomMin = 0.25;
constexpr double kZoomMax = 5.0;
constexpr double kZoomStep = 1.25;
constexpr int kWheelScrollPixels = 48;
constexpr int kThumbWheelScrollPixels = 40;
constexpr int kPanMarginPx = 8;
}

BEGIN_MESSAGE_MAP(CPdfImageViewerDlg, CDialogEx)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_SIZE()
	ON_WM_DESTROY()
	ON_WM_MOUSEWHEEL()
	ON_WM_LBUTTONDOWN()
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONUP()
	ON_WM_CANCELMODE()
	ON_WM_SETCURSOR()
	ON_COMMAND(IDM_PDF_OPEN, &CPdfImageViewerDlg::OnFileOpen)
	ON_COMMAND(ID_APP_EXIT, &CPdfImageViewerDlg::OnCancel)
	ON_COMMAND(ID_VIEW_FIRST_PAGE, &CPdfImageViewerDlg::OnViewFirstPage)
	ON_COMMAND(ID_VIEW_PREV_PAGE, &CPdfImageViewerDlg::OnViewPrevPage)
	ON_COMMAND(ID_VIEW_NEXT_PAGE, &CPdfImageViewerDlg::OnViewNextPage)
	ON_COMMAND(ID_VIEW_LAST_PAGE, &CPdfImageViewerDlg::OnViewLastPage)
	ON_COMMAND(ID_VIEW_ZOOM_IN, &CPdfImageViewerDlg::OnViewZoomIn)
	ON_COMMAND(ID_VIEW_ZOOM_OUT, &CPdfImageViewerDlg::OnViewZoomOut)
	ON_COMMAND(ID_VIEW_FIT_PAGE, &CPdfImageViewerDlg::OnViewFitPage)
	ON_COMMAND(ID_VIEW_ACTUAL_SIZE, &CPdfImageViewerDlg::OnViewActualSize)
	ON_COMMAND(ID_VIEW_THUMBNAILS, &CPdfImageViewerDlg::OnViewThumbnails)
	ON_UPDATE_COMMAND_UI_RANGE(ID_VIEW_FIRST_PAGE, ID_VIEW_LAST_PAGE, &CPdfImageViewerDlg::OnUpdateViewNav)
	ON_UPDATE_COMMAND_UI(ID_VIEW_ZOOM_IN, &CPdfImageViewerDlg::OnUpdateViewZoom)
	ON_UPDATE_COMMAND_UI(ID_VIEW_ZOOM_OUT, &CPdfImageViewerDlg::OnUpdateViewZoom)
	ON_UPDATE_COMMAND_UI(ID_VIEW_FIT_PAGE, &CPdfImageViewerDlg::OnUpdateViewFit)
	ON_UPDATE_COMMAND_UI(ID_VIEW_ACTUAL_SIZE, &CPdfImageViewerDlg::OnUpdateViewActualSize)
	ON_UPDATE_COMMAND_UI(ID_VIEW_THUMBNAILS, &CPdfImageViewerDlg::OnUpdateViewThumbnails)
END_MESSAGE_MAP()

CPdfImageViewerDlg::CPdfImageViewerDlg(CWnd* pParent)
	: CDialogEx(IDD, pParent)
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
}

void CPdfImageViewerDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}

BOOL CPdfImageViewerDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();
	SetIcon(m_hIcon, FALSE);
	SetIcon(m_hIcon, TRUE);

	if (m_menuMain.LoadMenu(IDR_MAINMENU))
		SetMenu(&m_menuMain);

	m_nCurrentPage = 0;
	m_nPageCount = 0;
	m_dZoomScale = 1.0;
	m_bFitPageMode = true;
	m_nPanOffsetX = 0;
	m_nPanOffsetY = 0;
	m_bDragging = false;
	m_bShowThumbnail = true;
	m_nThumbnailPanelWidth = 180;
	m_nThumbnailScrollY = 0;
	m_nThumbnailWidth = 120;
	m_nThumbnailHeight = 160;
	m_nThumbnailGap = 15;

	const CString pdfPath = GetExeDirectory() + _T("\\Data\\sample.pdf");
	OpenPdfPath(pdfPath);

	Invalidate(FALSE);
	return TRUE;
}

void CPdfImageViewerDlg::OnDestroy()
{
	if (m_bDragging && GetCapture() == this)
		ReleaseCapture();
	ClearThumbnails();
	SetMenu(nullptr);
	if (m_menuMain.GetSafeHmenu())
		m_menuMain.DestroyMenu();
	CDialogEx::OnDestroy();
}

void CPdfImageViewerDlg::ClearThumbnails()
{
	for (HBITMAP h : m_vecThumbnailBitmaps)
	{
		if (h)
			::DeleteObject(h);
	}
	m_vecThumbnailBitmaps.clear();
}

bool CPdfImageViewerDlg::BuildThumbnails()
{
	ClearThumbnails();
	if (!m_pdf.IsOpened() || m_nPageCount <= 0)
		return true;

	m_vecThumbnailBitmaps.resize(static_cast<size_t>(m_nPageCount), nullptr);
	for (int i = 0; i < m_nPageCount; ++i)
	{
		HBITMAP hBmp = nullptr;
		if (!m_pdf.RenderPageToBitmap(i, m_nThumbnailWidth, m_nThumbnailHeight, hBmp))
			hBmp = nullptr;
		m_vecThumbnailBitmaps[static_cast<size_t>(i)] = hBmp;
	}
	return true;
}

int CPdfImageViewerDlg::ThumbnailRowStride() const
{
	return m_nThumbnailHeight + m_nThumbnailGap + kThumbLabelHeight;
}

void CPdfImageViewerDlg::ClampThumbnailScroll()
{
	if (!m_bShowThumbnail || m_nPageCount <= 0)
	{
		m_nThumbnailScrollY = 0;
		return;
	}
	const CRect rcThumb = GetThumbnailPanelRect();
	if (rcThumb.IsRectEmpty())
	{
		m_nThumbnailScrollY = 0;
		return;
	}
	const int stride = ThumbnailRowStride();
	const int totalH = m_nThumbnailGap + m_nPageCount * stride + m_nThumbnailGap;
	const int maxScroll = (std::max)(0, totalH - rcThumb.Height());
	if (m_nThumbnailScrollY < 0)
		m_nThumbnailScrollY = 0;
	if (m_nThumbnailScrollY > maxScroll)
		m_nThumbnailScrollY = maxScroll;
}

void CPdfImageViewerDlg::OpenPdfPath(const CString& path)
{
	ClearThumbnails();

	if (!m_pdf.OpenPdfFile(path))
	{
		m_nPageCount = 0;
		m_nCurrentPage = 0;
		m_nPanOffsetX = 0;
		m_nPanOffsetY = 0;
		m_nThumbnailScrollY = 0;
		CString msg;
		msg.Format(_T("Could not open PDF:\n%s"), path.GetString());
		AfxMessageBox(msg, MB_ICONWARNING);
		return;
	}

	m_nPageCount = m_pdf.GetPageCount();
	m_dZoomScale = 1.0;
	m_bFitPageMode = true;
	m_nPanOffsetX = 0;
	m_nPanOffsetY = 0;
	m_nThumbnailScrollY = 0;
	m_nCurrentPage = 0;
	ShowPage(0);
	BuildThumbnails();
	ClampThumbnailScroll();
	Invalidate(FALSE);
}

void CPdfImageViewerDlg::ShowPage(int nPageIndex)
{
	if (m_nPageCount <= 0)
	{
		m_nCurrentPage = 0;
		Invalidate(FALSE);
		return;
	}

	int clamped = nPageIndex;
	if (clamped < 0)
		clamped = 0;
	if (clamped > m_nPageCount - 1)
		clamped = m_nPageCount - 1;
	m_nCurrentPage = clamped;
	Invalidate(FALSE);
}

CRect CPdfImageViewerDlg::GetContentRect() const
{
	CRect rc;
	GetClientRect(&rc);
	if (rc.Height() > kStatusBarHeightPx)
		rc.bottom -= kStatusBarHeightPx;
	return rc;
}

CRect CPdfImageViewerDlg::GetThumbnailPanelRect() const
{
	if (!m_bShowThumbnail)
		return CRect(0, 0, 0, 0);
	CRect rc = GetContentRect();
	rc.right = rc.left + m_nThumbnailPanelWidth;
	return rc;
}

CRect CPdfImageViewerDlg::GetViewerPaintRect() const
{
	CRect rc = GetContentRect();
	const CRect rcThumb = GetThumbnailPanelRect();
	if (!rcThumb.IsRectEmpty())
		rc.left = rcThumb.right;
	return rc;
}

bool CPdfImageViewerDlg::IsPointInViewerArea(CPoint ptClient) const
{
	return GetViewerPaintRect().PtInRect(ptClient) != FALSE;
}

bool CPdfImageViewerDlg::IsPointInThumbnailPanel(CPoint ptClient) const
{
	return GetThumbnailPanelRect().PtInRect(ptClient) != FALSE;
}

CRect CPdfImageViewerDlg::ComputePageDrawRect(const CRect& rcArea) const
{
	CRect rcDraw = rcArea;
	if (!m_pdf.IsOpened() || m_nPageCount <= 0)
		return rcDraw;

	double pageW = 0.0;
	double pageH = 0.0;
	if (!m_pdf.GetPageSize(m_nCurrentPage, pageW, pageH))
		return rcDraw;

	const int areaW = rcArea.Width();
	const int areaH = rcArea.Height();
	if (areaW <= 0 || areaH <= 0)
		return rcDraw;

	int drawW = 0;
	int drawH = 0;

	if (m_bFitPageMode)
	{
		const double scaleX = static_cast<double>(areaW) / pageW;
		const double scaleY = static_cast<double>(areaH) / pageH;
		const double scale = (std::min)(scaleX, scaleY);
		drawW = static_cast<int>(::floor(pageW * scale));
		drawH = static_cast<int>(::floor(pageH * scale));
	}
	else
	{
		drawW = static_cast<int>(::floor(pageW * m_dZoomScale));
		drawH = static_cast<int>(::floor(pageH * m_dZoomScale));
	}

	drawW = (std::max)(drawW, 1);
	drawH = (std::max)(drawH, 1);

	if (m_bFitPageMode)
	{
		if (drawW > areaW)
			drawW = areaW;
		if (drawH > areaH)
			drawH = areaH;
	}

	const int centerX = rcArea.left + (areaW - drawW) / 2;
	const int centerY = rcArea.top + (areaH - drawH) / 2;
	const int drawX = centerX + (m_bFitPageMode ? 0 : m_nPanOffsetX);
	const int drawY = centerY + (m_bFitPageMode ? 0 : m_nPanOffsetY);
	rcDraw.SetRect(drawX, drawY, drawX + drawW, drawY + drawH);
	return rcDraw;
}

void CPdfImageViewerDlg::ClampPanOffsets()
{
	if (m_bFitPageMode || !m_pdf.IsOpened() || m_nPageCount <= 0)
	{
		m_nPanOffsetX = 0;
		m_nPanOffsetY = 0;
		return;
	}

	const CRect rcArea = GetViewerPaintRect();
	double pageW = 0.0;
	double pageH = 0.0;
	if (!m_pdf.GetPageSize(m_nCurrentPage, pageW, pageH))
		return;

	const int areaW = rcArea.Width();
	const int areaH = rcArea.Height();
	if (areaW <= 0 || areaH <= 0)
		return;

	const int drawW = (std::max)(1, static_cast<int>(::floor(pageW * m_dZoomScale)));
	const int drawH = (std::max)(1, static_cast<int>(::floor(pageH * m_dZoomScale)));

	const int centerX = rcArea.left + (areaW - drawW) / 2;
	const int centerY = rcArea.top + (areaH - drawH) / 2;

	const int panLeftX = rcArea.left + kPanMarginPx - centerX;
	const int panRightX = rcArea.right - kPanMarginPx - drawW - centerX;
	const int minPanX = (std::min)(panLeftX, panRightX);
	const int maxPanX = (std::max)(panLeftX, panRightX);
	if (minPanX <= maxPanX)
		m_nPanOffsetX = (std::max)(minPanX, (std::min)(maxPanX, m_nPanOffsetX));
	else
		m_nPanOffsetX = 0;

	const int panTopY = rcArea.top + kPanMarginPx - centerY;
	const int panBottomY = rcArea.bottom - kPanMarginPx - drawH - centerY;
	const int minPanY = (std::min)(panTopY, panBottomY);
	const int maxPanY = (std::max)(panTopY, panBottomY);
	if (minPanY <= maxPanY)
		m_nPanOffsetY = (std::max)(minPanY, (std::min)(maxPanY, m_nPanOffsetY));
	else
		m_nPanOffsetY = 0;
}

void CPdfImageViewerDlg::ApplyZoomFactor(double multiplier)
{
	if (!m_pdf.IsOpened() || m_nPageCount <= 0)
		return;
	m_bFitPageMode = false;
	double next = m_dZoomScale * multiplier;
	if (next < kZoomMin)
		next = kZoomMin;
	if (next > kZoomMax)
		next = kZoomMax;
	m_dZoomScale = next;
	ClampPanOffsets();
	Invalidate(FALSE);
}

void CPdfImageViewerDlg::DrawThumbnailPanel(CDC* pDC, const CRect& rcPanel)
{
	if (rcPanel.IsRectEmpty() || m_nPageCount <= 0)
		return;

	pDC->FillSolidRect(&rcPanel, kThumbPanelBg);

	const int saved = pDC->SaveDC();
	pDC->IntersectClipRect(&rcPanel);

	const int stride = ThumbnailRowStride();
	const int panelW = rcPanel.Width();
	const int xImg = rcPanel.left + (panelW - m_nThumbnailWidth) / 2;

	for (int i = 0; i < m_nPageCount; ++i)
	{
		const int top = rcPanel.top + m_nThumbnailGap + i * stride - m_nThumbnailScrollY;
		CRect rcImg(xImg, top, xImg + m_nThumbnailWidth, top + m_nThumbnailHeight);
		CRect rcLabel(rcPanel.left + 4, top + m_nThumbnailHeight, rcPanel.right - 4,
			top + m_nThumbnailHeight + kThumbLabelHeight);

		if (rcLabel.bottom < rcPanel.top || rcImg.top > rcPanel.bottom)
			continue;

		pDC->FillSolidRect(&rcImg, kPagePaper);

		if (i < static_cast<int>(m_vecThumbnailBitmaps.size()) && m_vecThumbnailBitmaps[static_cast<size_t>(i)] != nullptr)
		{
			CDC memDC;
			memDC.CreateCompatibleDC(pDC);
			HGDIOBJ hOld = ::SelectObject(memDC.GetSafeHdc(), m_vecThumbnailBitmaps[static_cast<size_t>(i)]);
			pDC->BitBlt(rcImg.left, rcImg.top, rcImg.Width(), rcImg.Height(), &memDC, 0, 0, SRCCOPY);
			::SelectObject(memDC.GetSafeHdc(), hOld);
		}
		else
			pDC->FillSolidRect(&rcImg, RGB(220, 220, 220));

		CString label;
		label.Format(_T("Page %d"), i + 1);
		pDC->SetBkMode(TRANSPARENT);
		pDC->SetTextColor(RGB(40, 40, 40));
		pDC->DrawText(label, &rcLabel, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

		const COLORREF br = (i == m_nCurrentPage) ? kThumbCurrentBorder : kThumbIdleBorder;
		const int thick = (i == m_nCurrentPage) ? 2 : 1;
		CPen pen(PS_SOLID, thick, br);
		CPen* pOldPen = pDC->SelectObject(&pen);
		CBrush* pOldBr = static_cast<CBrush*>(pDC->SelectStockObject(NULL_BRUSH));
		pDC->Rectangle(&rcImg);
		pDC->SelectObject(pOldBr);
		pDC->SelectObject(pOldPen);
	}

	pDC->RestoreDC(saved);
}

BOOL CPdfImageViewerDlg::OnEraseBkgnd(CDC* pDC)
{
	CRect rc;
	GetClientRect(&rc);
	pDC->FillSolidRect(&rc, kViewerCanvas);
	return TRUE;
}

void CPdfImageViewerDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this);
		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);
		const int cxIcon = GetSystemMetrics(SM_CXICON);
		const int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		const int x = (rect.Width() - cxIcon + 1) / 2;
		const int y = (rect.Height() - cyIcon + 1) / 2;
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CPaintDC dc(this);
		CRect rcFull;
		GetClientRect(&rcFull);

		dc.FillSolidRect(&rcFull, kViewerCanvas);

		CRect rcStatus = rcFull;
		rcStatus.top = rcFull.bottom - kStatusBarHeightPx;

		const CRect rcThumb = GetThumbnailPanelRect();
		const CRect rcViewer = GetViewerPaintRect();

		if (!rcThumb.IsRectEmpty())
			DrawThumbnailPanel(&dc, rcThumb);

		dc.FillSolidRect(&rcViewer, kViewerCanvas);

		if (m_pdf.IsOpened() && m_nPageCount > 0)
		{
			const CRect rcDraw = ComputePageDrawRect(rcViewer);
			dc.FillSolidRect(&rcDraw, kPagePaper);
			m_pdf.DrawPage(&dc, m_nCurrentPage, rcDraw);
			CBrush brBorder(kPageBorder);
			dc.FrameRect(&rcDraw, &brBorder);
		}

		dc.FillSolidRect(&rcStatus, GetSysColor(COLOR_3DFACE));
		dc.SetBkMode(TRANSPARENT);
		dc.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
		CString line;
		if (m_nPageCount > 0)
		{
			if (m_bFitPageMode)
				line.Format(_T("Page %d / %d   Fit Page"), m_nCurrentPage + 1, m_nPageCount);
			else
			{
				const int pct = static_cast<int>(::floor(m_dZoomScale * 100.0 + 0.5));
				line.Format(_T("Page %d / %d   Zoom %d%%"), m_nCurrentPage + 1, m_nPageCount, pct);
			}
		}
		else
			line = _T("Page - / -");
		rcStatus.DeflateRect(8, 4, 8, 4);
		dc.DrawText(line, &rcStatus, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
	}
}

void CPdfImageViewerDlg::OnSize(UINT nType, int cx, int cy)
{
	CDialogEx::OnSize(nType, cx, cy);
	if (nType != SIZE_MINIMIZED && m_hWnd)
	{
		ClampPanOffsets();
		ClampThumbnailScroll();
		Invalidate(FALSE);
	}
}

BOOL CPdfImageViewerDlg::OnMouseWheel(UINT nFlags, short zDelta, CPoint pt)
{
	const bool ctrlDown =
		((nFlags & MK_CONTROL) != 0) || ((::GetKeyState(VK_CONTROL) & 0x8000) != 0);
	if (ctrlDown && m_pdf.IsOpened() && m_nPageCount > 0)
	{
		const int steps = zDelta / WHEEL_DELTA;
		if (steps > 0)
		{
			for (int i = 0; i < steps; ++i)
				ApplyZoomFactor(kZoomStep);
		}
		else if (steps < 0)
		{
			for (int i = 0; i < -steps; ++i)
				ApplyZoomFactor(1.0 / kZoomStep);
		}
		return TRUE;
	}

	CPoint cursor;
	::GetCursorPos(&cursor);
	ScreenToClient(&cursor);

	const CRect rcThumb = GetThumbnailPanelRect();
	if (m_bShowThumbnail && m_pdf.IsOpened() && m_nPageCount > 0 && !rcThumb.IsRectEmpty()
		&& rcThumb.PtInRect(cursor))
	{
		m_nThumbnailScrollY -= ::MulDiv(zDelta, kThumbWheelScrollPixels, WHEEL_DELTA);
		ClampThumbnailScroll();
		Invalidate(FALSE);
		return TRUE;
	}

	if (!m_bFitPageMode && m_pdf.IsOpened() && m_nPageCount > 0)
	{
		const CRect rcViewer = GetViewerPaintRect();
		if (rcViewer.PtInRect(cursor))
		{
			const int delta = ::MulDiv(zDelta, kWheelScrollPixels, WHEEL_DELTA);
			const bool shiftDown =
				((nFlags & MK_SHIFT) != 0) || ((::GetKeyState(VK_SHIFT) & 0x8000) != 0);
			if (shiftDown)
				m_nPanOffsetX += delta;
			else
				m_nPanOffsetY += delta;
			ClampPanOffsets();
			Invalidate(FALSE);
			return TRUE;
		}
	}

	return CDialogEx::OnMouseWheel(nFlags, zDelta, pt);
}

void CPdfImageViewerDlg::OnLButtonDown(UINT nFlags, CPoint point)
{
	if (m_bShowThumbnail && m_pdf.IsOpened() && m_nPageCount > 0 && IsPointInThumbnailPanel(point))
	{
		const CRect rcThumb = GetThumbnailPanelRect();
		const int stride = ThumbnailRowStride();
		const int relY = point.y - rcThumb.top + m_nThumbnailScrollY - m_nThumbnailGap;
		if (relY >= 0)
		{
			const int idx = relY / stride;
			if (idx >= 0 && idx < m_nPageCount)
			{
				ShowPage(idx);
				ClampThumbnailScroll();
				Invalidate(FALSE);
				return;
			}
		}
		return;
	}

	if (!m_bFitPageMode && m_pdf.IsOpened() && m_nPageCount > 0 && IsPointInViewerArea(point))
	{
		m_bDragging = true;
		m_ptDragStart = point;
		m_ptPanStart = CPoint(m_nPanOffsetX, m_nPanOffsetY);
		SetCapture();
	}
	CDialogEx::OnLButtonDown(nFlags, point);
}

void CPdfImageViewerDlg::OnMouseMove(UINT nFlags, CPoint point)
{
	if (m_bDragging && GetCapture() == this)
	{
		m_nPanOffsetX = m_ptPanStart.x + (point.x - m_ptDragStart.x);
		m_nPanOffsetY = m_ptPanStart.y + (point.y - m_ptDragStart.y);
		ClampPanOffsets();
		Invalidate(FALSE);
	}
	CDialogEx::OnMouseMove(nFlags, point);
}

void CPdfImageViewerDlg::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (m_bDragging)
	{
		m_bDragging = false;
		if (GetCapture() == this)
			ReleaseCapture();
	}
	CDialogEx::OnLButtonUp(nFlags, point);
}

void CPdfImageViewerDlg::OnCancelMode()
{
	if (m_bDragging)
	{
		m_bDragging = false;
		if (GetCapture() == this)
			ReleaseCapture();
	}
	CDialogEx::OnCancelMode();
}

BOOL CPdfImageViewerDlg::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	if (nHitTest == HTCLIENT && pWnd == this)
	{
		CPoint pt;
		::GetCursorPos(&pt);
		ScreenToClient(&pt);
		CRect rcFull;
		GetClientRect(&rcFull);
		const int statusTop = rcFull.bottom - kStatusBarHeightPx;
		if (pt.y < statusTop && !m_bFitPageMode && m_pdf.IsOpened() && m_nPageCount > 0
			&& IsPointInViewerArea(pt))
		{
			::SetCursor(::LoadCursor(nullptr, IDC_SIZEALL));
			return TRUE;
		}
	}
	return CDialogEx::OnSetCursor(pWnd, nHitTest, message);
}

void CPdfImageViewerDlg::OnFileOpen()
{
	CFileDialog dlg(
		TRUE,
		_T("pdf"),
		nullptr,
		OFN_HIDEREADONLY | OFN_FILEMUSTEXIST,
		_T("PDF Files (*.pdf)|*.pdf|All Files (*.*)|*.*||"),
		this);
	if (dlg.DoModal() != IDOK)
		return;
	OpenPdfPath(dlg.GetPathName());
}

void CPdfImageViewerDlg::OnViewFirstPage()
{
	ShowPage(0);
}

void CPdfImageViewerDlg::OnViewPrevPage()
{
	ShowPage(m_nCurrentPage - 1);
}

void CPdfImageViewerDlg::OnViewNextPage()
{
	ShowPage(m_nCurrentPage + 1);
}

void CPdfImageViewerDlg::OnViewLastPage()
{
	if (m_nPageCount > 0)
		ShowPage(m_nPageCount - 1);
}

void CPdfImageViewerDlg::OnViewZoomIn()
{
	ApplyZoomFactor(kZoomStep);
}

void CPdfImageViewerDlg::OnViewZoomOut()
{
	ApplyZoomFactor(1.0 / kZoomStep);
}

void CPdfImageViewerDlg::OnViewFitPage()
{
	m_bFitPageMode = true;
	m_nPanOffsetX = 0;
	m_nPanOffsetY = 0;
	Invalidate(FALSE);
}

void CPdfImageViewerDlg::OnViewActualSize()
{
	m_bFitPageMode = false;
	m_dZoomScale = 1.0;
	m_nPanOffsetX = 0;
	m_nPanOffsetY = 0;
	Invalidate(FALSE);
}

void CPdfImageViewerDlg::OnViewThumbnails()
{
	m_bShowThumbnail = !m_bShowThumbnail;
	ClampPanOffsets();
	ClampThumbnailScroll();
	Invalidate(FALSE);
}

void CPdfImageViewerDlg::OnUpdateViewNav(CCmdUI* pCmdUI)
{
	const BOOL enable = m_pdf.IsOpened() && m_nPageCount > 0;
	pCmdUI->Enable(enable);
}

void CPdfImageViewerDlg::OnUpdateViewZoom(CCmdUI* pCmdUI)
{
	const BOOL enable = m_pdf.IsOpened() && m_nPageCount > 0;
	pCmdUI->Enable(enable);
}

void CPdfImageViewerDlg::OnUpdateViewFit(CCmdUI* pCmdUI)
{
	const BOOL enable = m_pdf.IsOpened() && m_nPageCount > 0;
	pCmdUI->Enable(enable);
	pCmdUI->SetCheck(m_bFitPageMode ? TRUE : FALSE);
}

void CPdfImageViewerDlg::OnUpdateViewActualSize(CCmdUI* pCmdUI)
{
	const BOOL enable = m_pdf.IsOpened() && m_nPageCount > 0;
	pCmdUI->Enable(enable);
	const BOOL actual = !m_bFitPageMode && (std::fabs(m_dZoomScale - 1.0) < 1.0e-4);
	pCmdUI->SetCheck(actual ? TRUE : FALSE);
}

void CPdfImageViewerDlg::OnUpdateViewThumbnails(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(TRUE);
	pCmdUI->SetCheck(m_bShowThumbnail ? TRUE : FALSE);
}

CString CPdfImageViewerDlg::GetExeDirectory()
{
	CString path;
	const DWORD n = ::GetModuleFileName(nullptr, path.GetBuffer(MAX_PATH), MAX_PATH);
	path.ReleaseBuffer(static_cast<int>(n > 0 ? n : 0));
	const int p = path.ReverseFind(_T('\\'));
	if (p > 0)
		path.Truncate(p);
	return path;
}
