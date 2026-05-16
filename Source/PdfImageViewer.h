#pragma once

#include "pch.h"

class CPdfImageViewerApp : public CWinApp
{
public:
	CPdfImageViewerApp() noexcept;

	BOOL InitInstance() override;

	DECLARE_MESSAGE_MAP()
};

extern CPdfImageViewerApp theApp;
