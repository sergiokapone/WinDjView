//	WinDjView
//	Reading and writing of session files.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.


#include "stdafx.h"
#include "Session.h"
#include "Global.h"
#include "XMLParser.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


GUTF8String MakeSessionXML(const vector<CString>& files)
{
	string strXML;
	strXML.reserve(64 + files.size() * 80);
	strXML += "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<session>\n";
	for (size_t i = 0; i < files.size(); ++i)
	{
		GUTF8String escaped = EscapeXML(MakeUTF8String(files[i]));
		strXML += "<file path=\"";
		strXML.append((const char*) escaped, escaped.length());
		strXML += "\" />\n";
	}
	strXML += "</session>";
	return GUTF8String(strXML.c_str(), static_cast<unsigned int>(strXML.length()));
}

void ReadSessionFiles(const XMLNode& root, vector<CString>& files)
{
	if (root.tagName != L"session")
		return;
	list<XMLNode>::const_iterator it;
	for (it = root.childElements.begin(); it != root.childElements.end(); ++it)
	{
		const XMLNode& child = *it;
		wstring path;
		if (child.tagName == L"file" && child.GetAttribute(_T("path"), path) && !path.empty())
			files.push_back(MakeCString(path));
	}
}


// ClosedFiles

void ClosedFiles::Add(const CString& strPathName)
{
	if (strPathName.IsEmpty())
		return;

	Remove(strPathName);
	const size_t nMaxFiles = 100;
	if (m_files.size() >= nMaxFiles)
		m_files.erase(m_files.begin());
	m_files.push_back(strPathName);
}

void ClosedFiles::Remove(const CString& strPathName)
{
	for (size_t i = m_files.size(); i > 0; --i)
		if (AfxComparePath(m_files[i - 1], strPathName))
			m_files.erase(m_files.begin() + (i - 1));
}

CString ClosedFiles::TakeLast()
{
	while (!m_files.empty())
	{
		CString strPathName = m_files.back();
		m_files.pop_back();
		if (PathFileExists(strPathName))
			return strPathName;
	}
	return CString();
}
