#include "pch.h"
#include "PdfImageViewer.h"
#include "PdfImageViewerDlg.h"
#include "afxdialogex.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CPdfImageViewerApp, CWinApp)
END_MESSAGE_MAP()

CPdfImageViewerApp::CPdfImageViewerApp() noexcept
{
}

CPdfImageViewerApp theApp;

BOOL CPdfImageViewerApp::InitInstance()
{
	CWinApp::InitInstance();

	CPdfImageViewerDlg dlg;
	m_pMainWnd = &dlg;
	dlg.DoModal();
	return FALSE;
}
