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
	GUTF8String strXML = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<session>\n";
	for (size_t i = 0; i < files.size(); ++i)
		strXML += "<file path=\"" + MakeUTF8String(files[i]).toEscaped() + "\" />\n";
	strXML += "</session>";
	return strXML;
}

void ReadSessionFiles(const XMLNode& root, vector<CString>& files)
{
	list<XMLNode>::const_iterator it;
	for (it = root.childElements.begin(); it != root.childElements.end(); ++it)
	{
		const XMLNode& child = *it;
		wstring path;
		if (child.tagName == L"file" && child.GetAttribute(_T("path"), path) && !path.empty())
			files.push_back(MakeCString(path));
	}
}
