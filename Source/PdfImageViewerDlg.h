#pragma once

#include "pch.h"
#include "Resource.h"
#include "afxdialogex.h"
#include "CPdfImageViewer.h"

#include <vector>

class CPdfImageViewerDlg : public CDialogEx
{
public:
	CPdfImageViewerDlg(CWnd* pParent = nullptr);

	enum { IDD = IDD_PDFIMAGEVIEWER_DIALOG };

protected:
	virtual void DoDataExchange(CDataExchange* pDX) override;
	virtual BOOL OnInitDialog() override;
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnDestroy();
	afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnCancelMode();
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg void OnFileOpen();
	afx_msg void OnViewFirstPage();
	afx_msg void OnViewPrevPage();
	afx_msg void OnViewNextPage();
	afx_msg void OnViewLastPage();
	afx_msg void OnViewZoomIn();
	afx_msg void OnViewZoomOut();
	afx_msg void OnViewFitPage();
	afx_msg void OnViewActualSize();
	afx_msg void OnViewThumbnails();
	afx_msg void OnUpdateViewNav(CCmdUI* pCmdUI);
	afx_msg void OnUpdateViewZoom(CCmdUI* pCmdUI);
	afx_msg void OnUpdateViewFit(CCmdUI* pCmdUI);
	afx_msg void OnUpdateViewActualSize(CCmdUI* pCmdUI);
	afx_msg void OnUpdateViewThumbnails(CCmdUI* pCmdUI);
	DECLARE_MESSAGE_MAP()

	void ShowPage(int nPageIndex);
	void OpenPdfPath(const CString& path);
	CRect GetContentRect() const;
	CRect GetThumbnailPanelRect() const;
	CRect GetViewerPaintRect() const;
	CRect ComputePageDrawRect(const CRect& rcArea) const;
	void ApplyZoomFactor(double multiplier);
	void ClampPanOffsets();
	void ClampThumbnailScroll();
	bool IsPointInViewerArea(CPoint ptClient) const;
	bool IsPointInThumbnailPanel(CPoint ptClient) const;
	int ThumbnailRowStride() const;
	void ClearThumbnails();
	bool BuildThumbnails();
	void DrawThumbnailPanel(CDC* pDC, const CRect& rcPanel);

private:
	CPdfImageViewer m_pdf;
	CMenu m_menuMain;
	std::vector<HBITMAP> m_vecThumbnailBitmaps;
	int m_nCurrentPage = 0;
	int m_nPageCount = 0;
	double m_dZoomScale = 1.0;
	bool m_bFitPageMode = true;
	int m_nPanOffsetX = 0;
	int m_nPanOffsetY = 0;
	bool m_bDragging = false;
	CPoint m_ptDragStart{ 0, 0 };
	CPoint m_ptPanStart{ 0, 0 };
	bool m_bShowThumbnail = true;
	int m_nThumbnailPanelWidth = 180;
	int m_nThumbnailScrollY = 0;
	int m_nThumbnailWidth = 120;
	int m_nThumbnailHeight = 160;
	int m_nThumbnailGap = 15;
	HICON m_hIcon{ nullptr };

	static CString GetExeDirectory();
};
