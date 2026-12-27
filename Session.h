//	WinDjView
//	Reading and writing of session files.
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.


#pragma once

struct XMLNode;

// A session file is a list of paths of open documents
GUTF8String MakeSessionXML(const vector<CString>& files);
void ReadSessionFiles(const XMLNode& root, vector<CString>& files);
