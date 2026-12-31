//	WinDjView core tests: everything here runs without the GUI.
//
//	tests.exe                       run all tests (from the tests folder)
//	tests.exe --dump a.djvu ...     print what is decoded from the files
//	tests.exe --ppm a.djvu n o.ppm  render page n
//	tests.exe --fuzz a.djvu from to decode copies damaged with these seeds

#include "stdafx.h"
#include "DjVuSource.h"
#include "DocEdit.h"
#include "XMLParser.h"
#include "Session.h"
#include "Update.h"
#include "CommandList.h"
#include "resource.h"
#include "Scaling.h"
#include "MyGdiPlus.h"
#include "AppSettings.h"
#include "libdjvu/MMRDecoder.h"
#include "libdjvu/JB2Image.h"
#include "libdjvu/DjVuAnno.h"
#include "libdjvu/DjVmDoc.h"
#include <cstdio>
#include <fstream>

// The same version of common controls as in the program, image lists are different in the old one
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static int g_nChecks = 0, g_nFailed = 0;

#define CHECK(cond) do { ++g_nChecks; if (!(cond)) { ++g_nFailed; \
	printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

struct TestApp : public IApplication
{
	TestApp() : bCrop(false) {}
	virtual bool LoadDocSettings(const CString& strKey, DocSettings* pSettings)
	{
		map<CString, GUTF8String>::const_iterator it = stored.find(strKey);
		if (it == stored.end())
			return false;
		XMLParser parser;
		stringstream in((const char*) it->second);
		if (!parser.Parse(in))
			return false;
		pSettings->Load(*parser.GetRoot());
		return true;
	}
	virtual bool GetCropPages() { return bCrop; }
	virtual DictionaryInfo* GetDictionaryInfo(const CString&, bool) { return NULL; }
	virtual void ReportFatalError() { printf("  FATAL ERROR reported\n"); ++g_nFailed; }
	bool bCrop;
	map<CString, GUTF8String> stored;
};
static TestApp g_app;

static bool Parse(XMLParser& parser, const char* text)
{
	stringstream in(text);
	return parser.Parse(in);
}

static wstring Attr(const char* text)
{
	XMLParser parser;
	wstring value;
	if (!Parse(parser, text) || !parser.GetRoot()->GetAttribute(_T("a"), value))
		return L"<error>";
	return value;
}

static CString Md5(const void* data, size_t len) { return MD5(data, len).ToString(); }

static CString TempFile(const char* contents, size_t len)
{
	TCHAR dir[MAX_PATH], name[MAX_PATH];
	GetTempPath(MAX_PATH, dir);
	GetTempFileName(dir, _T("wdv"), 0, name);
	FILE* f = _tfopen(name, _T("wb"));
	fwrite(contents, 1, len, f);
	fclose(f);
	return name;
}

// ---------------------------------------------------------------- XML

static void TestXMLReferences()
{
	CHECK(Attr("<t a=\"&#xA0;&#xff;&#x1F;\"/>") == L"\xA0\xFF");	// 0x1F is not allowed and skipped
	CHECK(Attr("<t a=\"a&#11;b&#xFFFE;c&#0;\"/>") == L"abc");
	CHECK(Attr("<t a=\"&#x110000;\"/>") == L"<error>");
	CHECK(Attr("<t a=\"&#;\"/>") == L"<error>");
	CHECK(Attr("<t a=\"&#xA0;&#xff;&#x41;\"/>") == L"\xA0\xFF" L"A");
	CHECK(Attr("<t a=\"&#1078;\"/>") == L"\x436");
	CHECK(Attr("<t a=\"&#x1F600;\"/>") == L"\xD83D\xDE00");
	CHECK(Attr("<t a=\"&lt;&gt;&amp;&quot;&apos;\"/>") == L"<>&\"'");
	CHECK(Attr("<t a=\"&#zz;\"/>") == L"<error>");
}

static void TestXMLUnescapedAmpersand()
{
	// Written by the versions which did not escape paths
	CHECK(Attr("<t a=\"D:\\R&D\\a.djvu\"/>") == L"D:\\R&D\\a.djvu");
	CHECK(Attr("<t a=\"a & b\"/>") == L"a & b");
	CHECK(Attr("<t a=\"&\"/>") == L"&");
	CHECK(Attr("<t a=\"&am\"/>") == L"&am");
	CHECK(Attr("<t a=\"&l;\"/>") == L"&l;");
	CHECK(Attr("<t a=\"&\xD0\xB6\"/>") == L"&\x436");
}

static void TestXMLStructure()
{
	XMLParser p;
	CHECK(Parse(p, "<?xml version=\"1.0\"?>\r\n<!-- c --><r><x n=\"-5\"/>t&amp;<y><z/></y></r>\n<!-- e -->"));
	CHECK(p.GetRoot() != NULL && p.GetRoot()->tagName == L"r");
	CHECK(p.GetRoot()->childElements.size() == 3 && p.GetRoot()->text == L"t&");
	int n = 0;
	CHECK(p.GetRoot()->childElements.front().GetIntAttribute(_T("n"), n) && n == -5);

	const char* bad[] = { "", " ", "<", "<a", "<a>", "<a></b>", "<a b=c/>", "<a b=\"1\"c=\"2\"/>",
		"<a b=\"<\"/>", "<a/><b/>", "<a/>x", "<!-- a", "<a b=\"\xFF\"/>", "<a>&#x;</a>", "<a b=\"&", "<a b=\"x" };
	for (size_t i = 0; i < sizeof(bad)/sizeof(bad[0]); ++i)
	{
		XMLParser q;
		CHECK(!Parse(q, bad[i]));
		CHECK(q.GetRoot() == NULL);
	}
}

static void TestXMLFile()
{
	const char* xml = "<r a=\"1\"/>";
	CString strFile = TempFile(xml, strlen(xml)), strEmpty = TempFile("", 0);
	{
		CFile file(strFile, CFile::modeRead), empty(strEmpty, CFile::modeRead);
		XMLParser p, q;
		CHECK(p.Parse(file) && p.GetRoot()->tagName == L"r");
		CHECK(!q.Parse(empty));
	}
	DeleteFile(strFile);
	DeleteFile(strEmpty);
}

// ---------------------------------------------------------------- settings

static bool Reload(const DocSettings& from, DocSettings& to, bool bContentOnly = false)
{
	XMLParser p;
	if (!Parse(p, (const char*) from.GetXML(bContentOnly)))
		return false;
	to.Load(*p.GetRoot());
	return true;
}

static void TestSettingsPath()
{
	const wchar_t* paths[] = { L"D:\\R&D\\a.djvu", L"D:\\&lt;\\a.djvu", L"D:\\it's\\a.djvu",
		L"D:\\\x41A\x43D\x438\x433\x438\\\x457.djvu", L"D:\\100%d\\a.djvu", L"" };
	for (size_t i = 0; i < sizeof(paths)/sizeof(paths[0]); ++i)
	{
		DocSettings a, b;
		a.strLastKnownLocation = paths[i];
		a.nPage = 12;
		a.bookmarks.push_back(Bookmark());
		CHECK(Reload(a, b));
		CHECK(b.strAttrLastKnownLocation == paths[i]);
		CHECK(b.nPage == 12 && b.bookmarks.size() == 1);
	}
}

static void TestSettingsRoundTrip()
{
	DocSettings a, b;
	a.nPage = 3; a.ptOffset = CPoint(-4, 17); a.nZoomType = -1; a.fZoom = 133.25;
	a.nLayout = 2; a.bFirstPageAlone = true; a.bRightToLeft = true;
	a.nDisplayMode = 1; a.nRotate = 3; a.nOpenSidebarTab = 2;
	a.cropPages.push_back(make_pair(4, CRect(1, 2, 3, 4)));
	CHECK(Reload(a, b));
	CHECK(b.nPage == 3 && b.ptOffset == a.ptOffset && b.nZoomType == -1 && b.fZoom == 133.25);
	CHECK(b.nLayout == 2 && b.bFirstPageAlone && b.bRightToLeft);
	CHECK(b.nDisplayMode == 1 && b.nRotate == 3 && b.nOpenSidebarTab == 2);

	// Loading again must replace the contents, not add to them
	CHECK(Reload(a, b));
	CHECK(b.cropPages.size() == 1 && b.cropPages.front().first == 4
		&& b.cropPages.front().second == CRect(1, 2, 3, 4));

	DocSettings c;
	CHECK(Reload(a, c, true));
	CHECK(c.nPage == -1 && c.cropPages.size() == 1);	// no view settings in <content>
}

static void TestBookmarks()
{
	DocSettings a, b;
	Bookmark bm;
	bm.strTitle = "A & <B> \"q\" '\xD0\x96'";
	bm.nLinkType = Bookmark::View; bm.nPage = 7; bm.ptOffset = CPoint(5, -6); bm.bMargin = true;
	Bookmark child;
	child.strTitle = "text"; child.nLinkType = Bookmark::Text; child.nPage = 1; child.textStart = 20; child.textLen = 9;
	bm.children.push_back(child);
	child.nLinkType = Bookmark::URL; child.strURL = "http://a/?x=1&y=<2>";
	bm.children.push_back(child);
	a.bookmarks.push_back(bm);
	CHECK(Reload(a, b));
	CHECK(b.bookmarks.size() == 1);
	const Bookmark& r = b.bookmarks.front();
	CHECK(r.strTitle == bm.strTitle && r.nLinkType == Bookmark::View && r.nPage == 7);
	CHECK(r.ptOffset == bm.ptOffset && r.bMargin && r.children.size() == 2);
	CHECK(r.children.front().textStart == 20 && r.children.front().textLen == 9);
	CHECK(r.children.back().strURL == child.strURL);
	CHECK(a.GetXML() == b.GetXML());
}

static void TestAnnotations()
{
	DocSettings a, b;
	Annotation anno;
	anno.rects.push_back(GRect(10, 20, 30, 40));
	anno.rects.push_back(GRect(100, 5, 10, 10));
	anno.UpdateBounds();
	CHECK(anno.rectBounds.xmin == 10 && anno.rectBounds.ymin == 5
		&& anno.rectBounds.xmax == 110 && anno.rectBounds.ymax == 60);
	anno.strComment = "note & \"more\"";
	anno.crFill = RGB(1, 2, 3);
	anno.fTransparency = 0.33;
	Annotation* pAdded = a.AddAnnotation(anno, 2);
	CHECK(Reload(a, b));
	CHECK(b.pageSettings.size() == 1 && b.pageSettings[2].anno.size() == 1);
	const Annotation& r = b.pageSettings[2].anno.front();
	CHECK(r.strComment == anno.strComment && r.crFill == anno.crFill && r.rects.size() == 2);
	CHECK(r.rectBounds == anno.rectBounds);
	CHECK(a.DeleteAnnotation(pAdded, 2) && a.pageSettings.empty());
}

static void TestSession()
{
	vector<CString> files, result;
	files.push_back(L"D:\\R&D\\a.djvu");
	files.push_back(L"D:\\\x41A\x43D\x438\x433\x438\\b 'x'.djvu");
	XMLParser p, q;
	CHECK(Parse(p, (const char*) MakeSessionXML(files)));
	ReadSessionFiles(*p.GetRoot(), result);
	CHECK(result == files);

	result.clear();
	CHECK(Parse(q, "<session><file/><file x=\"1\" path=\"C:\\R&D\\1.djvu\"/><other path=\"2\"/></session>"));
	ReadSessionFiles(*q.GetRoot(), result);
	CHECK(result.size() == 1 && result[0] == _T("C:\\R&D\\1.djvu"));
}

// ---------------------------------------------------------------- utilities

static void TestGlobal()
{
	CHECK(Md5("", 0).CompareNoCase(_T("d41d8cd98f00b204e9800998ecf8427e")) == 0);
	CHECK(Md5("abc", 3).CompareNoCase(_T("900150983cd24fb0d6963f7d28e17f72")) == 0);

	for (int len = 0; len < 70; ++len)
	{
		string s, t;
		for (int i = 0; i < len; ++i)
			s += static_cast<char>(i*37 + len);
		t = s;
		CHECK(Base64Decode(Base64Encode(t)) == s);
	}
	string enc = "hello";
	CHECK(Base64Encode(enc) == "aGVsbG8=");

	CHECK(CompareVersions(_T("4.1"), _T("4.0.1")) > 0);
	CHECK(CompareVersions(_T("4.1"), _T("4.1.0")) == 0);
	CHECK(CompareVersions(_T("4.9"), _T("4.10")) < 0);

	CHECK(FormatDouble(12.5) == _T("12.5"));
	CHECK(FormatDouble(100.0) == _T("100"));
	CHECK(FormatDouble(0.0) == _T("0"));

	CString strText = L"\x41A\x438\x457\x432 \xD83D\xDE00";
	CHECK(MakeCString(MakeUTF8String(strText)) == strText);
}

// ---------------------------------------------------------------- documents

static DWORD WINAPI OpenThreadProc(void*)
{
	DjVuSource::FromFile(_T("no-such-file.djvu"));
	return 0;
}

static void TestFailedOpenReleasesLock()
{
	CString strBad = TempFile("AT&TFORM garbage", 16);
	CHECK(DjVuSource::FromFile(_T("no-such-file.djvu")) == NULL);
	DjVuSource* pBad = DjVuSource::FromFile(strBad);	// may open as a document with an empty page
	if (pBad != NULL)
		pBad->Release();

	HANDLE hThread = ::CreateThread(NULL, 0, OpenThreadProc, NULL, 0, NULL);
	bool bFinished = (::WaitForSingleObject(hThread, 5000) == WAIT_OBJECT_0);
	CHECK(bFinished);
	if (!bFinished)
	{
		printf("  the lock is still held, cannot continue\n");
		fflush(stdout);
		::ExitProcess(1);
	}
	::CloseHandle(hThread);
	DeleteFile(strBad);
}

static void TestSharedSource()
{
	DjVuSource* a = DjVuSource::FromFile(_T("data\\synthetic.djvu"));
	DjVuSource* b = DjVuSource::FromFile(_T("data\\..\\data\\synthetic.djvu"));
	CHECK(a != NULL && a == b);
	if (a == NULL)
		return;
	b->Release();
	CHECK(a->GetPageCount() == 4);
	CHECK(a->GetUrlToPagenum("#2") == 1);
	a->Release();
}

static void TestCropRotation()
{
	DjVuSource* p = DjVuSource::FromFile(_T("data\\synthetic.djvu"));
	CHECK(p != NULL);
	if (p == NULL)
		return;
	for (int nRotate = 0; nRotate < 4; ++nRotate)
	{
		CRect rect(1, 2, 3, 4);
		p->SetCropRect(0, nRotate, rect);
		PageInfo info = p->GetPageInfo(0);
		CHECK(info.GetCropRect(nRotate) == CRect(1, 2, 3, 4));
	}
	CRect rcEmpty(0, 0, 0, 0);
	p->SetCropRect(0, 0, rcEmpty);
	p->Release();
}

// CVE-2025-53367: zero-length runs do not advance the position in the line,
// but every one of them is stored
static void TestMMROverflow()
{
	string bits, data("MMR\0\0\x40\0\x10", 8);
	for (int i = 0; i < 400000; ++i)
		bits += "001" "00110101" "0000110111";	// horizontal mode, white 0, black 0
	for (size_t i = 0; i + 8 <= bits.length(); i += 8)
	{
		int c = 0;
		for (int j = 0; j < 8; ++j)
			c = c*2 + (bits[i + j] - '0');
		data += static_cast<char>(c);
	}

	bool bThrown = false;
	try
	{
		MMRDecoder::decode(ByteStream::create(data.data(), data.length()));
	}
	catch (GException&)
	{
		bThrown = true;
	}
	CHECK(bThrown);
}

// ---------------------------------------------------------------- dump

static string A(const CString& str)
{
	GUTF8String s = MakeUTF8String(str);
	return (const char*) s;
}

static string Hash(const GUTF8String& s)
{
	return s.length() == 0 ? "-" : A(Md5((const char*) s, s.length()).Left(8));
}

static string Hash(GP<GPixmap> pm)
{
	if (pm == NULL)
		return "-";
	MD5 md5;
	int size[] = { (int) pm->columns(), (int) pm->rows() };
	md5.Append(size, sizeof(size));
	for (int y = 0; y < (int) pm->rows(); ++y)
		md5.Append((*pm)[y], pm->columns()*3);
	md5.Finish();
	return A(md5.ToString().Left(8));
}

static string Hash(GP<GBitmap> bm)
{
	if (bm == NULL)
		return "-";
	MD5 md5;
	int size[] = { (int) bm->columns(), (int) bm->rows(), bm->get_grays() };
	md5.Append(size, sizeof(size));
	for (int y = 0; y < (int) bm->rows(); ++y)
		md5.Append((*bm)[y], bm->columns());
	md5.Finish();
	return A(md5.ToString().Left(8));
}

static void DumpZone(const DjVuTXT::Zone& zone, string& s)
{
	char buf[100];
	sprintf(buf, "(%d %d %d %d %d %d %d", zone.ztype, zone.rect.xmin, zone.rect.ymin,
		zone.rect.xmax, zone.rect.ymax, zone.text_start, zone.text_length);
	s += buf;
	for (GPosition pos = zone.children; pos; ++pos)
		DumpZone(zone.children[pos], s);
	s += ")";
}

static string DumpAnno(const list<Annotation>& annos)
{
	ostringstream out;
	for (list<Annotation>::const_iterator it = annos.begin(); it != annos.end(); ++it)
	{
		const Annotation& a = *it;
		out << "    anno line=" << a.bIsLine << " arrow=" << a.bHasArrow << " width=" << a.nLineWidth
			<< " oval=" << a.bOvalShape << " fg=" << hex << a.crForeground << dec << " points=";
		for (size_t i = 0; i < a.points.size(); ++i)
			out << a.points[i].first << "," << a.points[i].second << ";";
		string xml = (const char*) a.GetXML();
		for (size_t i = 0; i < xml.length(); ++i)
			if (xml[i] == '\n')
				xml[i] = ' ';
		out << " " << xml << "\n";
	}
	return out.str();
}

static string DumpFile(const CString& strFile, int nMaxPages = 100000)
{
	ostringstream out;
	int nSlash = strFile.ReverseFind('\\');
	out << "file " << A(strFile.Mid(nSlash + 1)) << "\n";
	DjVuSource* p = DjVuSource::FromFile(strFile);
	if (p == NULL)
	{
		out << "  cannot open\n";
		return out.str();
	}

	string meta = (const char*) p->GetDocMetaData();
	out << "  pages " << p->GetPageCount() << " metadata " << Hash(GUTF8String(meta.c_str())) << "\n";
	GP<DjVmNav> nav = p->GetContents();
	if (nav != NULL)
	{
		GP<DjVmNav::DjVuBookMark> bm;
		for (int i = 0; i < nav->getBookMarkCount(); ++i)
		{
			nav->getBookMark(bm, i);
			out << "  outline " << bm->count << " " << (const char*) bm->displayname
				<< " -> " << (const char*) bm->url << "\n";
		}
	}

	for (int n = 0; n < min(p->GetPageCount(), nMaxPages); ++n)
	{
		PageInfo info = p->GetPageInfo(n, true, true);
		string zones;
		if (info.pText != NULL)
			DumpZone(info.pText->page_zone, zones);
		out << "  page " << n + 1 << " " << info.szPage.cx << "x" << info.szPage.cy << " dpi=" << info.nDPI
			<< " rot=" << info.nInitialRotate << " title=" << A(info.strPageTitle)
			<< " text=" << (info.pText != NULL ? Hash(info.pText->textUTF8) : "-")
			<< " zones=" << Hash(GUTF8String(zones.c_str())) << " meta=" << Hash(p->GetPageMetaData(n)) << "\n";

		GP<DjVuImage> image = p->GetPage(n);
		if (image == NULL)
		{
			out << "    cannot decode\n";
			continue;
		}
		int w = image->get_width(), h = image->get_height();
		for (int nScale = 1; nScale <= 5; nScale += 2)
		{
			try
			{
				GRect rect(0, 0, max(w/nScale, 1), max(h/nScale, 1));
				out << "    1/" << nScale << " color=" << Hash(image->get_pixmap(rect, rect));
				out << " bw=" << Hash(image->get_bitmap(rect, rect, 4));
				out << " fg=" << Hash(image->get_fg_pixmap(rect, rect));
				out << " bg=" << Hash(image->get_bg_pixmap(rect, rect)) << "\n";
			}
			catch (GException& e)
			{
				out << " exception " << e.get_cause() << "\n";
			}
		}
		out << DumpAnno(info.anno);
	}
	p->Release();
	return out.str();
}

static string ReadAll(const char* name)
{
	ifstream in(name, ios::binary);
	stringstream s;
	s << in.rdbuf();
	string text = s.str();
	text.erase(remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

// ReadAll is for texts, it drops the line ends of Windows
static string ReadBinary(const CString& strFile)
{
	ifstream in(CT2A(strFile), ios::binary);
	stringstream s;
	s << in.rdbuf();
	return s.str();
}

// The first page with everything that it includes, as a file without a directory
static string SinglePageData(const TCHAR* pszFile)
{
	DjVuSource* p = DjVuSource::FromFile(pszFile);
	GP<ByteStream> page = p->GetDjVuDoc()->get_djvu_file(0)->get_djvu_bytestream(true);
	p->Release();
	string data;
	char buf[4096];
	for (size_t nRead; (nRead = page->read(buf, sizeof(buf))) > 0;)
		data.append(buf, nRead);
	return data.substr(0, 4) == "AT&T" ? data : "AT&T" + data;
}

// Pictures in JPEG are decoded by Windows, and its versions round colors differently.
// Such a page is checked in TestJPEG.
static const int s_nPageJPEG = 3;

static void HideJPEG(string& dump)
{
	size_t nPos = dump.find("\n  page 4 ", dump.find("file synthetic.djvu"));
	for (int i = 0; i < 3 && nPos != string::npos; ++i)
	{
		const char* names[] = { " color=", " bg=" };
		for (int j = 0; j < 2 && nPos != string::npos; ++j)
		{
			nPos = dump.find(names[j], nPos);
			if (nPos != string::npos)
				dump.replace(nPos + strlen(names[j]), 8, "jpeg");
		}
	}
}

static void TestDocuments()
{
	const TCHAR* files[] = { _T("synthetic"), _T("lizard2002"), _T("lizard2007"), _T("djvu2spec") };
	string actual;
	for (size_t i = 0; i < sizeof(files)/sizeof(files[0]); ++i)
		actual += DumpFile(FormatString(_T("data\\%s.djvu"), files[i]), 5);
	HideJPEG(actual);

	ofstream("out\\documents.actual.txt", ios::binary) << actual;
	bool bSame = (actual == ReadAll("data\\documents.expected.txt"));
	CHECK(bSame);
	if (!bSame)
		printf("  compare tests\\out\\documents.actual.txt with tests\\data\\documents.expected.txt\n");
}

// Average colors of a 4 x 4 grid: the picture is the right one, only rounding may differ
static void TestJPEG()
{
	static const int expected[4][4][3] =
	{
		{ { 41, 12, 191 }, { 26, 15, 229 }, { 53, 17, 222 }, { 41, 35, 211 } },
		{ { 88, 10, 162 }, { 101, 11, 156 }, { 108, 36, 159 }, { 93, 40, 154 } },
		{ { 153, 21, 85 }, { 167, 11, 80 }, { 138, 33, 120 }, { 133, 20, 76 } },
		{ { 216, 13, 18 }, { 200, 11, 47 }, { 190, 11, 36 }, { 187, 12, 19 } },
	};
	DjVuSource* p = DjVuSource::FromFile(_T("data\\synthetic.djvu"));
	GP<DjVuImage> image = p->GetPage(s_nPageJPEG);
	GRect rect(0, 0, 160, 200);
	GP<GPixmap> pm = image->get_bg_pixmap(rect, rect);
	CHECK(pm != NULL && pm->columns() == 160 && pm->rows() == 200);
	int nMaxDiff = 0;
	for (int y = 0; y < 4; ++y)
	{
		for (int x = 0; x < 4; ++x)
		{
			int sum[3] = { 0, 0, 0 };
			for (int j = 0; j < 50; ++j)
			{
				const GPixel* row = (*pm)[y*50 + j] + x*40;
				for (int i = 0; i < 40; ++i)
				{
					sum[0] += row[i].r;
					sum[1] += row[i].g;
					sum[2] += row[i].b;
				}
			}
			for (int c = 0; c < 3; ++c)
				nMaxDiff = max(nMaxDiff, abs(sum[c]/2000 - expected[y][x][c]));
		}
	}
	printf("  largest difference of average colors: %d\n", nMaxDiff);
	CHECK(nMaxDiff <= 2);
	p->Release();
}

// Damages some bytes of the file; decoding may fail but must not crash or hang
static void Fuzz(const string& original, int nSeed)
{
	string data = original;
	srand(nSeed);
	int nCount = 1 + rand() % 12;
	for (int i = 0; i < nCount; ++i)
		data[((rand() << 15) + rand()) % data.length()] = static_cast<char>(rand());
	if (nSeed % 5 == 0)
		data.resize(data.length()*(rand() % 100)/100 + 1);

	CString strFile = TempFile(data.data(), data.length());
	DumpFile(strFile, 6);
	DeleteFile(strFile);
}

static string PageNumbers(const wchar_t* text, int nPageCount = 40)
{
	set<int> pages;
	pages.insert(1000);
	if (!ParsePageNumbers(CString(text), nPageCount, pages))
		return pages.empty() ? "error" : "error, but has pages";
	ostringstream out;
	for (set<int>::iterator it = pages.begin(); it != pages.end(); ++it)
		out << *it << " ";
	return out.str();
}

static void TestPageNumbers()
{
	CHECK(PageNumbers(L"5") == "4 ");
	CHECK(PageNumbers(L" 5 , 12-14 ") == "4 11 12 13 ");
	CHECK(PageNumbers(L"3;1 2") == "0 1 2 ");
	CHECK(PageNumbers(L"7 - 5, 6") == "4 5 6 ");
	CHECK(PageNumbers(L"2\x2013" L"3, 9\x2014" L"10") == "1 2 8 9 ");
	CHECK(PageNumbers(L"38-") == "37 38 39 ");
	CHECK(PageNumbers(L"39-, 1") == "0 38 39 ");
	CHECK(PageNumbers(L"40,") == "39 ");
	const wchar_t* wrong[] = { L"", L"  ", L"0", L"41", L"0-3", L"1-41", L"-3", L"a", L"1,,2",
			L"1-2-3", L"1--2", L"99999999999999999999", L"4294967297", L"1.5", L"," };
	for (size_t i = 0; i < sizeof(wrong)/sizeof(wrong[0]); ++i)
		CHECK(PageNumbers(wrong[i]) == "error");
}

static void TestPageNumber()
{
	const wchar_t* wrong[] = { L"", L"  ", L"0", L"41", L"-1", L"+1", L"5-", L"5-6", L"5 6", L"5,", L"a", L"1.5",
			L"4294967297", L"99999999999999999999" };
	for (size_t i = 0; i < sizeof(wrong)/sizeof(wrong[0]); ++i)
	{
		int nPage = 77;
		CHECK(!ParsePageNumber(wrong[i], 40, nPage) && nPage == 77);
	}
	int nPage = -1;
	CHECK(ParsePageNumber(L"1", 40, nPage) && nPage == 0);
	CHECK(ParsePageNumber(L" 40 ", 40, nPage) && nPage == 39);
	CHECK(ParsePageNumber(L"007", 40, nPage) && nPage == 6);
}

static string FilterNames(const CString& strFilter)
{
	vector<CString> names = GetFilterNames(strFilter);
	string result;
	for (size_t i = 0; i < names.size(); ++i)
		result += A(names[i]) + ";";
	return result;
}

static void TestFilterNames()
{
	CHECK(FilterNames(_T("A (*.a)|*.a|B|*.b;*.c||")) == "A (*.a);B;");
	CHECK(FilterNames(_T("A|*.a")) == "A;");
	CHECK(FilterNames(_T("A")) == "");
	CHECK(FilterNames(_T("||")) == "");
	CHECK(FilterNames(_T("")) == "");
	CHECK(AddFileType(_T("A|*.a|B|*.b||"), _T("C (*.c)|*.c|D|*.d||")) == _T("A|*.a|B|*.b|C (*.c)|*.c||"));
	CHECK(AddFileType(_T("A|*.a||"), _T("C")) == _T("A|*.a||"));

	CHECK(FillFileTemplate(_T("C:\\a#b\\doc_####.djvu"), _T("1-3")) == _T("C:\\a#b\\doc_1-3.djvu"));
	CHECK(FillFileTemplate(_T("C:\\x\\doc_####.png"), _T("5")) == _T("C:\\x\\doc_5.djvu"));
	CHECK(FillFileTemplate(_T("C:\\x\\####"), _T("5")) == _T("C:\\x\\5.djvu"));
	CHECK(FillFileTemplate(_T("C:\\x.y\\Vol. 2"), _T("5")) == _T("C:\\x.y\\Vol. 2.djvu"));
	CHECK(FillFileTemplate(_T("my.DJVU"), _T("5")) == _T("my.DJVU"));

	// The list of formats in the "Save Pages" dialog relies on the order of
	// file types in the resources: DjVu first, images as in CDIB::ImageFormat
	static const char* files[] = { "..\\WinDjView.rc", "..\\Languages\\Russian\\WinDjViewRU.rc" };
	static const TCHAR* masks[] = { _T("(*.bmp)"), _T("(*.png)"), _T("(*.gif)"), _T("(*.tif;"), _T("(*.jpg;") };
	for (int i = 0; i < 2; ++i)
	{
		ifstream in(files[i], ios::binary);
		string line, image, djvu;
		while (getline(in, line))
		{
			size_t nStart = line.find('"'), nEnd = line.rfind('"');
			if (nStart == string::npos || nEnd <= nStart)
				continue;
			string value = line.substr(nStart + 1, nEnd - nStart - 1);
			if (line.find("    IDS_IMAGE_FILTER ") == 0)
				image = value;
			else if (line.find("    IDS_DJVU_FILTER ") == 0)
				djvu = value;
		}
		vector<CString> names = GetFilterNames(CString(image.c_str()));
		CHECK(names.size() == 5);
		for (size_t j = 0; j < names.size() && j < 5; ++j)
			CHECK(names[j].Find(masks[j]) != -1);
		names = GetFilterNames(CString(djvu.c_str()));
		CHECK(!names.empty() && names[0].Find(_T("(*.djvu)")) != -1);
	}
}

// Lines of the dump which describe one page, without its number and title
static string PageDump(const string& dump, int nPage)
{
	ostringstream header;
	header << "\n  page " << nPage << " ";
	size_t nStart = dump.find(header.str());
	if (nStart == string::npos)
		return "";
	nStart += header.str().length();
	size_t nEnd = dump.find("\n  page ", nStart);
	string page = dump.substr(nStart, nEnd == string::npos ? nEnd : nEnd - nStart);
	size_t nTitle = page.find(" title="), nText = page.find(" text=");
	if (nTitle != string::npos && nText != string::npos)
		page.erase(nTitle, nText - nTitle);
	while (!page.empty() && page[page.length() - 1] == '\n')
		page.erase(page.length() - 1);
	return page;
}

static void TestSavePages()
{
	static const struct { const TCHAR* name; int pages[4]; } docs[] = {
		{ _T("data\\synthetic.djvu"), { 1, 3, 4, 0 } },
		{ _T("data\\djvu2spec.djvu"), { 2, 7, 39, 0 } },
		{ _T("data\\lizard2002.djvu"), { 2, 0, 0, 0 } },
		{ _T("data\\lizard2007.djvu"), { 1, 2, 0, 0 } },
	};

	for (int i = 0; i < 4; ++i)
	{
		set<int> pages;
		for (int j = 0; docs[i].pages[j] != 0; ++j)
			pages.insert(docs[i].pages[j] - 1);

		string original = DumpFile(docs[i].name);
		CString strFile = TempFile("old contents", 12), strAgain = TempFile("", 0);

		DjVuSource* p = DjVuSource::FromFile(docs[i].name);
		CHECK(p->SavePagesAs(strFile, pages));
		CHECK(!p->SavePagesAs(p->GetFileName(), pages));
		set<int> wrong;
		wrong.insert(p->GetPageCount());
		CHECK(!p->SavePagesAs(strAgain, wrong));
		CHECK(!p->SavePagesAs(_T("no such folder\\a.djvu"), pages));
		CHECK(p->GetPage(0) != NULL);
		p->Release();

		string saved = DumpFile(strFile);
		int nPage = 1;
		for (set<int>::iterator it = pages.begin(); it != pages.end(); ++it, ++nPage)
		{
			CHECK(PageDump(original, *it + 1).length() > 50);
			CHECK(PageDump(original, *it + 1) == PageDump(saved, nPage));
		}
		CHECK(PageDump(saved, nPage).empty());
		CHECK(DumpFile(docs[i].name) == original);

		// Pages can be taken from the result as well
		p = DjVuSource::FromFile(strFile);
		CHECK(p != NULL && p->GetPageCount() == static_cast<int>(pages.size()));
		set<int> first;
		first.insert(0);
		CHECK(p->SavePagesAs(strAgain, first));
		p->Release();
		CHECK(PageDump(DumpFile(strAgain), 1) == PageDump(saved, 1));

		DeleteFile(strFile);
		DeleteFile(strAgain);
	}
}

static GP<DjVuTXT> RawText(const TCHAR* strFile, int nPage)
{
	DjVuSource* p = DjVuSource::FromFile(strFile);
	GP<DjVuTXT> pText = p->GetPageInfo(nPage, true).pText;
	p->Release();
	return pText;
}

static string TextDump(const GP<DjVuTXT>& pText)
{
	string zones;
	DumpZone(pText->page_zone, zones);
	return string((const char*) pText->textUTF8) + zones;
}

static TextPath Path(int a = -1, int b = -1, int c = -1)
{
	TextPath path;
	if (a >= 0) path.push_back(a);
	if (b >= 0) path.push_back(b);
	if (c >= 0) path.push_back(c);
	return path;
}

static TextZone Zone(int nType, int x1, int y1, int x2, int y2, const char* text = "", const char* tail = "")
{
	TextZone zone(nType);
	zone.rect = GRect(x1, y1, x2 - x1, y2 - y1);
	zone.strText = text;
	zone.strTail = tail;
	return zone;
}

// Page with one paragraph: "Tech ed" / "Mamu lova" (the second line has characters in the last word)
static TextZone SampleText()
{
	TextZone page = Zone(DjVuTXT::PAGE, 0, 0, 1000, 1000);
	TextZone para = Zone(DjVuTXT::PARAGRAPH, 100, 100, 500, 200, "", "\037");
	TextZone line = Zone(DjVuTXT::LINE, 100, 160, 300, 200, "", "\n");
	line.children.push_back(Zone(DjVuTXT::WORD, 100, 160, 180, 200, "Tech", " "));
	line.children.push_back(Zone(DjVuTXT::WORD, 200, 160, 300, 200, "ed", " "));
	para.children.push_back(line);
	line = Zone(DjVuTXT::LINE, 100, 100, 500, 140, "", "\n");
	line.children.push_back(Zone(DjVuTXT::WORD, 100, 100, 300, 140, "Mamu", " "));
	TextZone word = Zone(DjVuTXT::WORD, 320, 100, 500, 140, "", " ");
	word.children.push_back(Zone(DjVuTXT::CHARACTER, 320, 100, 400, 140, "l"));
	word.children.push_back(Zone(DjVuTXT::CHARACTER, 400, 100, 500, 140, "o"));
	line.children.push_back(word);
	para.children.push_back(line);
	page.children.push_back(para);
	return page;
}

static string Raw(const TextZone& root) { return (const char*) BuildText(root)->textUTF8; }

static void TestTextZones()
{
	// Nothing changes without editing
	static const TCHAR* files[] = { _T("data\\synthetic.djvu"), _T("data\\djvu2spec.djvu"),
			_T("data\\lizard2002.djvu"), _T("data\\lizard2007.djvu") };
	int nWithText = 0;
	for (int i = 0; i < 4; ++i)
		for (int nPage = 0; nPage < 4; ++nPage)
		{
			if (i > 1 && nPage > 1)
				break;
			GP<DjVuTXT> pText = RawText(files[i], nPage);
			if (pText == NULL)
				continue;
			++nWithText;
			TextZone root;
			CHECK(LoadTextZones(pText, root));
			CHECK(TextDump(BuildText(root)) == TextDump(pText));
		}
	CHECK(nWithText >= 6);

	const TextZone sample = SampleText();
	CHECK(Raw(sample) == "Tech ed \nMamu lo \n\037");
	CHECK(sample.GetText() == GUTF8String("Tech ed Mamu lo"));

	// Search
	GP<DjVuTXT> pText = BuildText(sample);
	TextPath path;
	CHECK(FindTextPath(pText->page_zone, 210, 170, path) && path == Path(0, 0, 1));
	CHECK(FindTextPath(pText->page_zone, 190, 170, path) && path == Path(0, 0));
	CHECK(!FindTextPath(pText->page_zone, 900, 900, path) && path.empty());
	CHECK(FindTextPath(pText->page_zone, 5, path) && path == Path(0, 0, 1));
	CHECK(!FindTextPath(pText->page_zone, 1000, path));
	CHECK(FindTextZone(pText->page_zone, Path(0, 1, 0))->rect.xmax == 300);
	CHECK(FindTextZone(pText->page_zone, Path(0, 5)) == NULL);

	// One word
	TextZone root = sample;
	CHECK(SetTextZone(root, Path(0, 0, 0), GUTF8String("  \xD0\x98\xD0\xBC\xD1\x8F ")));
	CHECK(Raw(root) == "\xD0\x98\xD0\xBC\xD1\x8F ed \nMamu lo \n\037");
	CHECK(root.children[0].children[0].children[0].rect == sample.children[0].children[0].children[0].rect);
	CHECK(!SetTextZone(root, Path(0, 0, 0), GUTF8String(" ")));
	CHECK(!SetTextZone(root, Path(0, 0, 1), GUTF8String("ed")));
	CHECK(!SetTextZone(root, Path(0), GUTF8String("a")));
	CHECK(!SetTextZone(root, Path(), GUTF8String("a")));
	CHECK(!SetTextZone(root, Path(0, 0, 7), GUTF8String("a")));

	// Characters stay if their number is the same
	root = sample;
	CHECK(SetTextZone(root, Path(0, 1, 1), GUTF8String("\xD1\x8F" "a")));
	CHECK(FindTextZone(root, Path(0, 1, 1))->children.size() == 2);
	CHECK(SetTextZone(root, Path(0, 1, 1), GUTF8String("lova")));
	CHECK(FindTextZone(root, Path(0, 1, 1))->children.empty());
	CHECK(Raw(root) == "Tech ed \nMamu lova \n\037");

	// Words can be split and joined
	CHECK(MergeTextZone(root, path = Path(0, 1, 0)) && path == Path(0, 1, 0));
	CHECK(Raw(root) == "Tech ed \nMamulova \n\037");
	CHECK(FindTextZone(root, path)->rect == GRect(100, 100, 400, 40));
	CHECK(!MergeTextZone(root, path));
	CHECK(SetTextZone(root, path, GUTF8String("Mam u")));
	CHECK(Raw(root) == "Tech ed \nMam u \n\037");
	CHECK(FindTextZone(root, Path(0, 1, 0))->rect == GRect(100, 100, 240, 40));
	CHECK(FindTextZone(root, Path(0, 1, 1))->rect == GRect(420, 100, 80, 40));

	// A whole line
	root = sample;
	CHECK(SetTextZone(root, Path(0, 0), GUTF8String("Tech. ed")));
	CHECK(FindTextZone(root, Path(0, 0, 1))->rect == GRect(200, 160, 100, 40));
	CHECK(SetTextZone(root, Path(0, 0), GUTF8String("Tech. of ed")));
	CHECK(Raw(root) == "Tech. of ed \nMamu lo \n\037");
	CHECK(FindTextZone(root, Path(0, 0, 2))->rect == GRect(200, 160, 100, 40));
	CHECK(FindTextZone(root, Path(0, 0, 1))->rect.xmax == 180);
	CHECK(SetTextZone(root, Path(0, 0), GUTF8String("ed")));
	CHECK(FindTextZone(root, Path(0, 0))->children.size() == 1);
	CHECK(SetTextZone(root, Path(0, 0), GUTF8String("the ed")));
	CHECK(FindTextZone(root, Path(0, 0))->children.size() == 2);

	// Lines
	root = sample;
	CHECK(MergeTextZone(root, path = Path(0, 1)) && path == Path(0, 0));
	CHECK(Raw(root) == "Tech ed Mamu lo \n\037");
	CHECK(FindTextZone(root, path)->rect == GRect(100, 100, 400, 100));

	// Position
	root = sample;
	CHECK(SetTextZoneRect(root, Path(0, 0, 1), GRect(210, 165, 400, 40)));
	CHECK(FindTextZone(root, Path(0, 0, 1))->rect == GRect(210, 165, 400, 40));
	CHECK(FindTextZone(root, Path(0, 0))->rect == GRect(100, 160, 510, 45));
	CHECK(FindTextZone(root, Path(0))->rect == GRect(100, 100, 510, 105));
	CHECK(FindTextZone(root, Path(0, 0, 0))->rect == GRect(100, 160, 80, 40));
	CHECK(root.rect == sample.rect && Raw(root) == Raw(sample));

	root = sample;
	CHECK(SetTextZoneRect(root, Path(0, 1), GRect(200, 50, 800, 80)));
	CHECK(FindTextZone(root, Path(0, 1, 0))->rect == GRect(200, 50, 400, 80));
	CHECK(FindTextZone(root, Path(0, 1, 1))->children[1].rect == GRect(800, 50, 200, 80));
	CHECK(!SetTextZoneRect(root, Path(0, 1), GRect(200, 50, 800, 80)));
	CHECK(!SetTextZoneRect(root, Path(0, 1), GRect(200, 50, 0, 80)));
	CHECK(!SetTextZoneRect(root, Path(0, 1), GRect(-1, 50, 10, 80)));
	CHECK(!SetTextZoneRect(root, Path(), GRect(1, 50, 10, 80)));
	CHECK(!SetTextZoneRect(root, Path(4), GRect(1, 50, 10, 80)));

	ZoneSpan span(10, 30);
	span.Set(ZoneSpan::First, 15, false);
	CHECK(span.nFirst == 15 && span.nLast == 30);
	span.Set(ZoneSpan::First, 20, true);
	CHECK(span.nFirst == 20 && span.nLast == 35);
	span.Set(ZoneSpan::Last, 40, true);
	CHECK(span.nFirst == 25 && span.nLast == 40);
	span.Set(ZoneSpan::Size, 5, true);
	CHECK(span.nFirst == 25 && span.nLast == 30 && span.IsValid());
	span.Set(ZoneSpan::Last, 25, false);
	CHECK(!span.IsValid());

	// Deleting
	root = sample;
	CHECK(DeleteTextZone(root, path = Path(0, 1, 1)) && path == Path(0, 1, 0));
	CHECK(FindTextZone(root, Path(0))->rect == GRect(100, 100, 200, 100));
	CHECK(DeleteTextZone(root, path) && path == Path(0, 0));
	CHECK(Raw(root) == "Tech ed \n\037");
	CHECK(DeleteTextZone(root, path) && path.empty());
	CHECK(Raw(root).empty() && root.children.empty());
	CHECK(!DeleteTextZone(root, path = Path(3)));
}

static OutlineItem Item(const char* title, const char* url)
{
	OutlineItem item;
	item.strTitle = title;
	item.strURL = url;
	return item;
}

// Everything except for the outline
static string WithoutOutline(const string& dump)
{
	stringstream in(dump);
	string line, result;
	getline(in, line);
	while (getline(in, line))
		if (line.find("  outline ") != 0)
			result += line + "\n";
	return result;
}

static void TestWriteEdited()
{
	static const TCHAR* files[] = { _T("data\\synthetic.djvu"), _T("data\\djvu2spec.djvu"),
			_T("data\\lizard2002.djvu"), _T("data\\lizard2007.djvu") };
	for (int i = 0; i < 4; ++i)
	{
		string original = DumpFile(files[i]);
		CString strFile = TempFile("", 0);
		DocumentEdits edits;

		// No changes
		CHECK(WriteEditedDocument(files[i], strFile, edits));
		string saved = DumpFile(strFile);
		CHECK(saved.substr(saved.find('\n')) == original.substr(original.find('\n')));

		// Text of one page and a new outline
		int nPage = (i == 1 ? 6 : 0);
		TextZone root = SampleText();
		edits.text[nPage] = root;
		edits.bOutline = true;
		edits.outline.push_back(Item("\xD0\x93\xD0\xBB\xD0\xB0\xD0\xB2\xD0\xB0 1", "#1"));
		edits.outline[0].children.push_back(Item("1.1", "#2"));
		edits.outline.push_back(Item("End", ""));
		CHECK(WriteEditedDocument(files[i], strFile, edits));
		saved = DumpFile(strFile);
		CHECK(TextDump(RawText(strFile, nPage)) == TextDump(BuildText(root)));
		CHECK(saved.find("outline 1 \xD0\x93") != string::npos && saved.find("outline 0 1.1 -> #2") != string::npos);
		for (int n = 1; !PageDump(original, n).empty(); ++n)
			CHECK((PageDump(original, n) == PageDump(saved, n)) == (n != nPage + 1));

		// Remove both
		CString strAgain = TempFile("", 0);
		edits.text[nPage] = TextZone();
		edits.outline.clear();
		CHECK(WriteEditedDocument(strFile, strAgain, edits));
		saved = DumpFile(strAgain);
		CHECK(saved.find("  outline ") == string::npos);
		CHECK(PageDump(saved, nPage + 1).find("text=- ") != string::npos);

		// And return the original text
		edits.text.clear();
		edits.bOutline = false;
		LoadTextZones(RawText(files[i], nPage), root);
		if (BuildText(root)->textUTF8.length() > 0)
		{
			edits.text[nPage] = root;
			CHECK(WriteEditedDocument(strAgain, strFile, edits));
			CHECK(WithoutOutline(DumpFile(strFile)) == WithoutOutline(original));
		}

		edits.text[1000] = root;
		CHECK(!WriteEditedDocument(files[i], strFile, edits));
		DeleteFile(strFile);
		DeleteFile(strAgain);
	}

	DocumentEdits edits;
	edits.bOutline = true;
	edits.outline.push_back(Item("a", "#1"));
	CString strFile = TempFile("", 0), strBad = TempFile("AT&TFORM garbage", 16);
	CHECK(!WriteEditedDocument(strBad, strFile, edits));
	CHECK(!WriteEditedDocument(_T("no such file.djvu"), strFile, edits));
	CHECK(!WriteEditedDocument(files[0], _T("no such folder\\a.djvu"), edits));
	edits.outline[0].children.resize(256);
	CHECK(!WriteEditedDocument(files[0], strFile, edits));
	edits.outline[0].children.resize(255);
	CHECK(WriteEditedDocument(files[0], strFile, edits));

	// A single page file
	edits.outline[0].children.clear();
	string data = SinglePageData(files[2]);
	CString strSingle = TempFile(data.data(), data.length());
	CHECK(data.substr(0, 4) == "AT&T" && data.substr(12, 4) == "DJVU");
	edits.bOutline = false;
	edits.text[0] = SampleText();
	CHECK(WriteEditedDocument(strSingle, strFile, edits));
	CHECK(ReadAll(CT2A(strFile)).substr(12, 4) == "DJVU");
	CHECK(TextDump(RawText(strFile, 0)) == TextDump(BuildText(SampleText())));
	edits.bOutline = true;
	CHECK(WriteEditedDocument(strSingle, strFile, edits));
	CHECK(ReadAll(CT2A(strFile)).substr(12, 4) == "DJVM");
	CHECK(DumpFile(strFile).find("outline 0 a -> #1") != string::npos);

	DeleteFile(strFile);
	DeleteFile(strBad);
	DeleteFile(strSingle);
}

static string OutlineText(const vector<OutlineItem>& items)
{
	string result;
	for (size_t i = 0; i < items.size(); ++i)
	{
		result += string(i > 0 ? " " : "") + (const char*) items[i].strTitle;
		if (!items[i].children.empty())
			result += "(" + OutlineText(items[i].children) + ")";
	}
	return result;
}

static void TestOutlineEditing()
{
	vector<OutlineItem> sample, items;
	sample.push_back(Item("a", "#1"));
	sample[0].children.push_back(Item("b", "#2"));
	sample[0].children.push_back(Item("c", "#3"));
	sample.push_back(Item("d", "#5"));

	TextPath path;
	items = sample;
	CHECK(OutlineText(items) == "a(b c) d");
	CHECK(MoveOutlineItem(items, path = Path(0, 1), MoveUp) && path == Path(0, 0));
	CHECK(OutlineText(items) == "a(c b) d");
	CHECK(!MoveOutlineItem(items, path, MoveUp) && !MoveOutlineItem(items, path, MoveIn));
	CHECK(MoveOutlineItem(items, path, MoveDown) && OutlineText(items) == "a(b c) d");
	CHECK(MoveOutlineItem(items, path, MoveOut) && path == Path(1));
	CHECK(OutlineText(items) == "a(b) c d");
	CHECK(!MoveOutlineItem(items, path, MoveOut));
	CHECK(MoveOutlineItem(items, path, MoveIn) && path == Path(0, 1));
	CHECK(MoveOutlineItem(items, path = Path(0), MoveDown) && OutlineText(items) == "d a(b c)");
	CHECK(MoveOutlineItem(items, path = Path(1), MoveIn) && OutlineText(items) == "d(a(b c))");
	CHECK(!MoveOutlineItem(items, path = Path(5), MoveUp) && !MoveOutlineItem(items, path = Path(), MoveUp));

	items = sample;
	CHECK(InsertOutlineItem(items, path = Path(0, 0), Item("x", "#2")) && path == Path(0, 1));
	CHECK(InsertOutlineItem(items, path = Path(), Item("y", "#1")) && path == Path(0));
	CHECK(OutlineText(items) == "y a(b x c) d");
	CHECK(!InsertOutlineItem(items, path = Path(7), Item("z", "#1")));
	CHECK(DeleteOutlineItem(items, path = Path(2)) && path == Path(1));
	CHECK(DeleteOutlineItem(items, path = Path(1, 2)) && path == Path(1, 1));
	CHECK(DeleteOutlineItem(items, path) && DeleteOutlineItem(items, path) && path == Path(1));
	CHECK(OutlineText(items) == "y a");
	CHECK(DeleteOutlineItem(items, path) && DeleteOutlineItem(items, path) && path.empty() && items.empty());

	// Exact places follow their items
	items = sample;
	items.push_back(Item("bookmarks_showposition", ""));
	const char* positions[] = { "10,20", "t5,6", "0", "7,8", "2*1;2;3;4" };
	for (int i = 0; i < 5; ++i)
		items.back().children.push_back(Item(positions[i], ""));
	const string before = OutlineText(items);
	CHECK(AttachPositions(items) && OutlineText(items) == "a(b c) d");
	vector<OutlineItem> same = items;
	DetachPositions(same);
	CHECK(OutlineText(same) == before);
	CHECK(MoveOutlineItem(items, path = Path(1), MoveUp));
	CHECK(InsertOutlineItem(items, path, Item("new", "#4")));
	DetachPositions(items);
	CHECK(OutlineText(items) == "d new a(b c) bookmarks_showposition(7,8 0 10,20 t5,6 0 4*1;2;3;4)");
	items = sample;
	CHECK(AttachPositions(items));
	DetachPositions(items);
	CHECK(OutlineText(items) == "a(b c) d");

	// Place for a new item
	DjVuSource* p = DjVuSource::FromFile(_T("data\\djvu2spec.djvu"));
	items = sample;
	p->FindOutlinePlace(items, 0, path);
	CHECK(path == Path(0));
	p->FindOutlinePlace(items, 1, path);
	CHECK(path == Path(0, 0));
	p->FindOutlinePlace(items, 3, path);
	CHECK(path == Path(0, 1));
	p->FindOutlinePlace(items, 30, path);
	CHECK(path == Path(1));
	items[0].strURL = "#2";
	p->FindOutlinePlace(items, 0, path);
	CHECK(path.empty());
	items.clear();
	p->FindOutlinePlace(items, 0, path);
	CHECK(path.empty());
	p->Release();
}

// Copies of one page with the given titles
static void WriteTitledDocument(const CString& strFile, const vector<string>& titles)
{
	GP<DjVmDoc> pSource = DjVmDoc::create();
	pSource->read(GURL::Filename::UTF8(MakeUTF8String(CString(_T("data\\djvu2spec.djvu")))));
	GP<DataPool> pData = pSource->get_data(pSource->get_djvm_dir()->page_to_file(0)->get_load_name());
	GP<DjVmDoc> pDoc = DjVmDoc::create();
	for (size_t i = 0; i < titles.size(); ++i)
	{
		GUTF8String id = GUTF8String("p") + GUTF8String(static_cast<int>(i) + 1) + ".djvu";
		GUTF8String title = (titles[i].empty() ? id : GUTF8String(titles[i].c_str()));
		pDoc->insert_file(DjVmDir::File::create(id, id, title, DjVmDir::File::PAGE), pData);
	}
	pDoc->write(ByteStream::create(GURL::Filename::UTF8(MakeUTF8String(strFile)), "wb"));
}

static void TestDestinations()
{
	// The number of one page is the title of another one
	CString strFile = TempFile("", 0);
	vector<string> titles(6);
	titles[0] = "i"; titles[1] = "ii"; titles[2] = "1"; titles[3] = "2"; titles[4] = "2";
	WriteTitledDocument(strFile, titles);
	DjVuSource* p = DjVuSource::FromFile(strFile);
	CHECK(p != NULL && p->GetPageCount() == 6);
	CHECK(p->GetPageTitle(0) == _T("i") && p->GetPageTitle(5).IsEmpty());

	// Does not depend on which pages were already decoded
	CHECK(p->GetUrlToPagenum("#1") == 2 && p->GetUrlToPagenum("#2") == 3 && p->GetUrlToPagenum("#ii") == 1);
	CHECK(p->GetUrlToPagenum("#3") == 2 && p->GetUrlToPagenum("#6") == 5 && p->GetUrlToPagenum("#p2.djvu") == 1);
	CHECK(p->GetUrlToPagenum("#+1") == -1 && p->GetUrlToPagenum("http://a/") == -2);
	for (int nPage = 0; nPage < 6; ++nPage)
		CHECK(p->GetUrlToPagenum(p->GetPageURL(nPage)) == nPage);
	CHECK(p->GetPageURL(0) == GUTF8String("#p1.djvu") && p->GetPageURL(5) == GUTF8String("#6"));
	CHECK(p->GetPage(4) != NULL && p->GetUrlToPagenum("#2") == 3);

	// The title and the page of an item are one change
	vector<OutlineItem> items, loaded;
	items.push_back(Item("a", "#3"));
	items.back().strPosition = "10,20";
	items.back().regions.push_back("1;2;3;4");
	items.push_back(Item("b", "#4"));
	items.back().strPosition = "7,8";
	DetachPositions(items);
	CHECK(p->SetOutline(items));
	p->GetOutline(items);
	CHECK(AttachPositions(items) && items.size() == 2);
	items[0].strTitle = "new";
	SetOutlineItemURL(items[0], p->GetPageURL(1));
	DetachPositions(items);
	CHECK(OutlineText(items) == "new b bookmarks_showposition(0 7,8)");
	CHECK(p->SetOutline(items) && p->SaveAs(strFile + _T("2")));
	p->Undo();
	p->GetOutline(loaded);
	CHECK(OutlineText(loaded) == "a b bookmarks_showposition(10,20 7,8 1*1;2;3;4)" && loaded[0].strURL == GUTF8String("#3"));
	p->Release();
	CHECK(DumpFile(strFile + _T("2")).find("new -> #p2.djvu") != string::npos);
	DeleteFile(strFile);
	DeleteFile(strFile + _T("2"));

	// A document without titles, and with one page
	p = DjVuSource::FromFile(_T("data\\djvu2spec.djvu"));
	for (int nPage = 0; nPage < p->GetPageCount(); ++nPage)
		CHECK(p->GetUrlToPagenum(p->GetPageURL(nPage)) == nPage);
	p->Release();

	// Nothing is left from the old destination of a bookmark
	int types[] = { Bookmark::URL, Bookmark::View, Bookmark::Text };
	for (int i = 0; i < 3; ++i)
	{
		DocSettings a, b;
		a.bookmarks.push_back(Bookmark());
		Bookmark& bm = a.bookmarks.back();
		bm.strTitle = "x"; bm.nLinkType = types[i]; bm.strURL = "#2"; bm.nPage = 1; bm.ptOffset = CPoint(3, 4);
		bm.bMargin = bm.bZoom = true; bm.textStart = 5; bm.textLen = 6;
		bm.children.push_back(Bookmark());
		bm.SetPage(8);
		CHECK(bm.nLinkType == Bookmark::Page && bm.nPage == 8 && bm.strURL.length() == 0 && bm.HasLink());
		CHECK(bm.ptOffset == CPoint(0, 0) && !bm.bMargin && !bm.bZoom && bm.textStart == -1 && bm.children.size() == 1);
		CHECK(Reload(a, b) && b.bookmarks.front().nPage == 8 && b.bookmarks.front().nLinkType == Bookmark::Page);
		CHECK(b.bookmarks.front().strTitle == GUTF8String("x"));
	}
}

struct ChangeCounter : public Observer
{
	ChangeCounter() : nText(0), nOutline(0), nAnno(0) {}
	virtual void OnUpdate(const Observable*, const Message* message)
	{
		if (message->code == TEXT_CHANGED)
			++nText;
		else if (message->code == OUTLINE_CHANGED)
			++nOutline;
		else if (message->code == PAGE_ANNO_CHANGED)
			++nAnno;
	}
	int nText, nOutline, nAnno;
};

static void TestSourceEditing()
{
	CString strFolder = TempFile("", 0);
	DeleteFile(strFolder);
	CHECK(CreateDirectory(strFolder, NULL));
	CString strFile = strFolder + _T("\\book.djvu"), strCopy = strFolder + _T("\\copy.djvu"), strBackup = strFile + _T(".bak");
	CHECK(CopyFile(_T("data\\djvu2spec.djvu"), strFile, false));
	string original = DumpFile(strFile);
	string bytes = ReadAll(CT2A(strFile));

	DjVuSource* p = DjVuSource::FromFile(strFile);
	ChangeCounter counter;
	p->GetSettings()->AddObserver(&counter);
	CHECK(p->CanEdit() && !p->IsModified() && !p->CanUndo());
	p->GetPageInfo(6, true);

	TextZone root;
	CHECK(p->GetTextZones(6, root));
	TextPath path;
	GP<DjVuTXT> pText = BuildText(root);
	CHECK(FindTextPath(pText->page_zone, pText->textUTF8.length()/2, path));
	CHECK(SetTextZone(root, path, GUTF8String("Correction")));
	p->SetTextZones(6, root);
	CHECK(p->IsModified() && counter.nText == 1);

	// Everybody can see the change, also after the image is decoded
	CHECK(p->GetPage(6) != NULL);
	CHECK(p->GetPageInfo(6, true).pText->textUTF8.search("Correction") >= 0);

	vector<OutlineItem> outline;
	p->GetOutline(outline);
	size_t nItems = outline.size();
	CHECK(nItems > 3);
	outline.push_back(Item("Added", "#3"));
	CHECK(p->SetOutline(outline) && counter.nOutline == 1);
	CHECK(p->GetContents() != NULL && ReadAll(CT2A(strFile)) == bytes);

	// Undo
	p->Undo();
	p->GetOutline(outline);
	CHECK(outline.size() == nItems && p->IsModified());
	p->Undo();
	CHECK(!p->IsModified() && !p->CanUndo() && counter.nText == 2 && counter.nOutline == 2);
	CHECK(p->GetPageInfo(6, true).pText->textUTF8.search("Correction") < 0);
	CHECK(!PathFileExists(strBackup));

	// Save, the document is still open
	outline.push_back(Item("Added", "#3"));
	p->SetTextZones(6, root);
	CHECK(p->SetOutline(outline));

	// Copies have the changes, the original does not
	CHECK(p->SaveAs(strCopy) && p->IsModified());
	string copy = DumpFile(strCopy);
	CHECK(copy.find("Added -> #3") != string::npos);
	set<int> pages;
	pages.insert(6);
	CHECK(p->SavePagesAs(strCopy, pages));
	CHECK(RawText(strCopy, 0)->textUTF8.search("Correction") >= 0);
	CHECK(ReadAll(CT2A(strFile)) == bytes);

	CHECK(p->SaveChanges() && !p->IsModified());
	CHECK(ReadAll(CT2A(strBackup)) == bytes);
	string saved1 = ReadAll(CT2A(strFile));
	CHECK(saved1 != bytes);
	for (int nPage = 0; nPage < 39; nPage += 5)
		CHECK(p->GetPage(nPage) != NULL && p->GetPageInfo(nPage, true).pText != NULL);

	// Pages are taken from the new file
	CHECK(p->SavePagesAs(strCopy, pages));
	CHECK(RawText(strCopy, 0)->textUTF8.search("Correction") >= 0);

	// Undo after saving, and save again: the backup has the very first version
	p->Undo();
	p->Undo();
	CHECK(p->IsModified());
	CHECK(p->SaveChanges());
	CHECK(ReadAll(CT2A(strBackup)) == bytes);
	p->GetSettings()->RemoveObserver(&counter);
	p->Release();
	CHECK(DumpFile(strFile) == original);

	// The file cannot be replaced: nothing is lost
	p = DjVuSource::FromFile(strFile);
	p->SetTextZones(6, root);
	bytes = ReadAll(CT2A(strFile));
	HANDLE hFile = CreateFile(strFile, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	CHECK(!p->SaveChanges() && p->IsModified());
	CloseHandle(hFile);
	CHECK(ReadAll(CT2A(strFile)) == bytes);
	CHECK(p->SaveChanges() && !p->IsModified());
	p->Release();
	CHECK(RawText(strFile, 6)->textUTF8.search("Correction") >= 0);

	// No temporary files are left
	WIN32_FIND_DATA fd;
	int nFiles = 0;
	HANDLE hFind = FindFirstFile(strFolder + _T("\\*.*"), &fd);
	do
	{
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
			++nFiles;
	} while (FindNextFile(hFind, &fd));
	FindClose(hFind);
	CHECK(nFiles == 3);

	DeleteFile(strFile);
	DeleteFile(strCopy);
	DeleteFile(strBackup);
	CHECK(RemoveDirectory(strFolder));
}

static void TestDamagedDocuments()
{
	ifstream in("data\\synthetic.djvu", ios::binary);
	stringstream s;
	s << in.rdbuf();
	for (int nSeed = 0; nSeed < 60; ++nSeed)
		Fuzz(s.str(), nSeed);
	CHECK(true);
}

// A partly downloaded file. The last page has a JPEG background, which made
// the system JPEG decoder loop forever.
static void TestTruncatedDocuments()
{
	ifstream in("data\\synthetic.djvu", ios::binary);
	stringstream s;
	s << in.rdbuf();
	string data = s.str();
	for (size_t nPart = 1; nPart < 24; ++nPart)
	{
		CString strFile = TempFile(data.data(), data.length()*nPart/24);
		CHECK(DumpFile(strFile).length() > 0);
		DeleteFile(strFile);
	}
}

// ---------------------------------------------------------------- regression tests

static void TestScaling()
{
	// Case A: newrows == rows && newcols != cols (used to read uninitialized heap memory)
	GP<GPixmap> pm = GPixmap::create(60, 120);
	for (int y = 0; y < 60; ++y)
		for (int x = 0; x < 120; ++x)
		{
			(*pm)[y][x].r = 200;
			(*pm)[y][x].g = 150;
			(*pm)[y][x].b = 100;
		}
	GP<GPixmap> dstA = RescalePnm(pm, 60, 60);
	bool bOkA = (dstA->columns() == 60 && dstA->rows() == 60);
	for (int y = 0; y < 60 && bOkA; ++y)
		for (int x = 0; x < 60 && bOkA; ++x)
			if (abs((int)(*dstA)[y][x].r - 200) > 2 || abs((int)(*dstA)[y][x].g - 150) > 2 || abs((int)(*dstA)[y][x].b - 100) > 2)
				bOkA = false;
	CHECK(bOkA);

	// Case B: newrows != rows && newcols == cols (used to discard vertical scale & copy raw row)
	for (int y = 0; y < 60; ++y)
		for (int x = 0; x < 120; ++x)
		{
			BYTE v = (y % 2 == 0) ? 0 : 200;
			(*pm)[y][x].r = v; (*pm)[y][x].g = v; (*pm)[y][x].b = v;
		}
	GP<GPixmap> dstB = RescalePnm(pm, 120, 30);
	CHECK(abs((int)(*dstB)[0][0].r - 100) <= 2);

	// Case C: 2-gray GBitmap with newcols == cols (used to copy raw 0/1 into 256-gray bitmap)
	GP<GBitmap> bm = GBitmap::create(60, 120, 4);
	bm->change_grays(2);
	for (int y = 0; y < 60; ++y)
		for (int x = 0; x < 120; ++x)
			(*bm)[y][x] = 1; // black
	GP<GBitmap> bdstC = RescalePnm(bm, 120, 30);
	CHECK((*bdstC)[0][0] == 255);
	GP<GBitmap> bdstSameH = RescalePnm(bm, 60, 60);
	CHECK((*bdstSameH)[0][0] == 255);

	// Case D: subpix with newrows == rows
	GP<GPixmap> sp = RescalePnm_subpix(bm, 60, 60);
	CHECK(sp->columns() == 60 && sp->rows() == 60);
	CHECK((*sp)[30][30].r == 0 && (*sp)[30][30].g == 0 && (*sp)[30][30].b == 0);

	// Case E: extreme vertical downscale (rows > 4096 * newrows) must not infinite-loop
	GP<GBitmap> tall = GBitmap::create(5000, 4, 4);
	tall->change_grays(2);
	for (int y = 0; y < 5000; ++y)
		for (int x = 0; x < 4; ++x)
			(*tall)[y][x] = 1;
	GP<GBitmap> tiny = RescalePnm(tall, 4, 1);
	CHECK(tiny->rows() == 1 && tiny->columns() == 4);
}

static void TestGdiPlus()
{
	// On x64, ULONG token used to corrupt 4 bytes of adjacent globals during GdiplusStartup
	CHECK(Gdip::IsLoaded());
	CLSID clsid;
	CHECK(Gdip::GetEncoderClsid(L"image/png", &clsid));
	CHECK(!Gdip::GetEncoderClsid(L"image/nonexistent", &clsid));
}

static void TestMD5AndANSI()
{
	// Unfinished MD5 destroyed without leaking; assignment must not double-free
	{
		MD5 unfinished;
		unfinished.Append("abc", 3);
		MD5 finished("abc", 3);
		MD5 copy;
		copy = finished;
		CHECK(copy == finished);
		copy = copy;
		CHECK(copy == finished);
	}
	string ansi;
	MakeANSIString(wstring(L""), ansi);
	CHECK(ansi.empty());
	MakeANSIString(CString(_T("Hello 123")), ansi);
	CHECK(ansi == "Hello 123");
	MakeANSIString(wstring(L"Hello \x041F\x0440\x0438\x0432\x0435\x0442"), ansi);
	CHECK(!ansi.empty());
}

static void TestXMLAndSessionFixes()
{
	// XMLNode::operator= preserves nType and ToString() escapes TEXT
	XMLNode textNode(XMLNode::TEXT);
	textNode.text = L"a < b & c > d";
	XMLNode assigned;
	assigned = textNode;
	CHECK(assigned.nType == XMLNode::TEXT);
	CHECK(assigned.ToString() == GUTF8String("a &lt; b &amp; c &gt; d"));

	// Reusing parser after error clears pushed-back buffer
	XMLParser p;
	CHECK(!Parse(p, "<a b=\"&x"));
	CHECK(Parse(p, "<ok v=\"1\"/>") && p.GetRoot() != NULL && p.GetRoot()->tagName == L"ok");

	// UTF-8 BOM accepted
	CHECK(Parse(p, "\xEF\xBB\xBF<bom/>") && p.GetRoot() != NULL && p.GetRoot()->tagName == L"bom");

	// Surrogate UTF-8 rejected
	CHECK(!Parse(p, "<r a=\"\xED\xA0\x80\"/>"));

	// Duplicate attributes overwrite instead of concatenating
	CHECK(Attr("<t a=\"first\" a=\"second\"/>") == L"second");

	// Deep nesting rejected without stack overflow
	string deep;
	for (int i = 0; i < 300; ++i) deep += "<a>";
	for (int i = 0; i < 300; ++i) deep += "</a>";
	CHECK(!Parse(p, deep.c_str()));

	// ReadSessionFiles rejects non-<session> root tag
	vector<CString> files;
	CHECK(Parse(p, "<bookmarks><file path=\"C:\\a.djvu\"/></bookmarks>"));
	ReadSessionFiles(*p.GetRoot(), files);
	CHECK(files.empty());
}

static void TestBookmarksParentAndDelete()
{
	DocSettings a, b;
	Bookmark parent;
	parent.strTitle = "Parent";
	parent.nLinkType = Bookmark::Page;
	parent.nPage = 1;
	Bookmark child;
	child.strTitle = "Child";
	child.nLinkType = Bookmark::Page;
	child.nPage = 2;
	parent.children.push_back(child);
	a.bookmarks.push_back(parent);

	CHECK(Reload(a, b));
	CHECK(b.bookmarks.size() == 1 && b.bookmarks.front().children.size() == 1);
	Bookmark& loadedParent = b.bookmarks.front();
	Bookmark& loadedChild = loadedParent.children.front();
	CHECK(loadedChild.pParent == &loadedParent);
	CHECK(b.DeleteBookmark(&loadedChild));
	CHECK(loadedParent.children.empty());

	// Copy and swap must reparent children
	Bookmark copy = a.bookmarks.front();
	CHECK(copy.children.front().pParent == &copy);
	Bookmark other;
	other.swap(copy);
	CHECK(other.children.front().pParent == &other);
}

struct DummyObserver : public Observer
{
	virtual void OnUpdate(const Observable*, const Message*) {}
};

static void TestSourceCropAndCache()
{
	DjVuSource* p = DjVuSource::FromFile(_T("data\\djvu2spec.djvu"));
	CHECK(p != NULL);
	if (p == NULL)
		return;

	// Empty URL fragment must not crash or match page 0
	CHECK(p->GetUrlToPagenum("#") == -1);
	CHECK(p->GetUrlToPagenum("#   ") == -1);

	// Cache hit registers second observer
	DummyObserver obs1, obs2;
	CHECK(p->GetPage(0, &obs1) != NULL);
	CHECK(p->GetPage(0, &obs2) != NULL);
	CHECK(p->IsPageCached(0, &obs1) && p->IsPageCached(0, &obs2));
	p->RemoveFromCache(0, &obs1);
	CHECK(p->IsPageCached(0, &obs2));
	p->RemoveFromCache(0, &obs2);

	// Repeated GetPageInfo with cropping enabled must NOT shift DjVuTXT repeatedly
	// and must NOT insert empty entries into pageSettings
	g_app.bCrop = true;
	CRect rcCrop(20, 30, 10, 15);
	p->SetCropRect(0, 0, rcCrop);
	PageInfo info1 = p->GetPageInfo(0, true, true);
	GRect r1 = info1.pText->page_zone.rect;
	PageInfo info2 = p->GetPageInfo(0, true, true);
	GRect r2 = info2.pText->page_zone.rect;
	PageInfo info3 = p->GetPageInfo(0, true, true);
	GRect r3 = info3.pText->page_zone.rect;
	CHECK(r1 == r2 && r2 == r3);
	CHECK(p->GetSettings()->pageSettings.empty());

	// Clean up global app state
	g_app.bCrop = false;
	CRect rcEmpty(0, 0, 0, 0);
	p->SetCropRect(0, 0, rcEmpty);
	p->Release();
}

static void TestDocEditFixes()
{
	// 1. MergeTextZone preserves separator when child word has empty strTail
	TextZone page = Zone(DjVuTXT::PAGE, 0, 0, 1000, 1000);
	TextZone l1 = Zone(DjVuTXT::LINE, 100, 200, 300, 240, "", "\n");
	l1.children.push_back(Zone(DjVuTXT::WORD, 100, 200, 300, 240, "Hello", ""));
	TextZone l2 = Zone(DjVuTXT::LINE, 100, 140, 300, 180, "", "\n");
	l2.children.push_back(Zone(DjVuTXT::WORD, 100, 140, 300, 180, "World", ""));
	page.children.push_back(l1);
	page.children.push_back(l2);
	TextPath path = Path(0);
	CHECK(MergeTextZone(page, path) && page.GetText() == GUTF8String("Hello World"));

	// 2. SetLineText preserves last word's trailing newline
	TextZone page2 = Zone(DjVuTXT::PAGE, 0, 0, 1000, 1000);
	TextZone line = Zone(DjVuTXT::LINE, 100, 200, 400, 240, "", "");
	line.children.push_back(Zone(DjVuTXT::WORD, 100, 200, 200, 240, "One", " "));
	line.children.push_back(Zone(DjVuTXT::WORD, 220, 200, 400, 240, "Two", "\n"));
	page2.children.push_back(line);
	CHECK(SetTextZone(page2, Path(0), GUTF8String("One Two Three")));
	CHECK(Raw(page2) == "One Two Three\n");

	// 3. RescaleZone clamps child coordinates to [0, 32767]
	TextZone page3 = SampleText();
	page3.children[0].children[0].children[1].rect = GRect(200, 160, 500, 40); // extends past parent xmax=300
	CHECK(SetTextZoneRect(page3, Path(0, 0), GRect(30000, 160, 2767, 40)));
	CHECK(FindTextZone(page3, Path(0, 0, 1))->rect.xmax <= 32767);

	// 4. BuildText on >32KB page with HasOwnText parent + child encodes/decodes cleanly
	TextZone big = Zone(DjVuTXT::PAGE, 0, 0, 1000, 1000);
	string pad(34000, 'a');
	big.children.push_back(Zone(DjVuTXT::LINE, 0, 0, 500, 50, pad.c_str(), "\n"));
	TextZone own = Zone(DjVuTXT::LINE, 0, 60, 500, 100, "Own", "\n");
	own.children.push_back(Zone(DjVuTXT::WORD, 0, 60, 100, 100, "Child", ""));
	big.children.push_back(own);
	GP<DjVuTXT> bigTxt = BuildText(big);
	GP<ByteStream> bs = ByteStream::create();
	bigTxt->encode(bs);
	bs->seek(0);
	GP<DjVuTXT> decoded = DjVuTXT::create();
	bool bDecodedOk = true;
	try { decoded->decode(bs); } catch (GException&) { bDecodedOk = false; }
	CHECK(bDecodedOk && decoded->textUTF8 == bigTxt->textUTF8);

	// 5. Outline with bookmarks_showposition and >255 items is valid
	vector<OutlineItem> outline;
	for (int i = 0; i < 260; ++i)
		outline.push_back(Item("Item", "#1"));
	outline[0].strPosition = "10,20";
	outline[259].strPosition = "30,40";
	DetachPositions(outline);
	CHECK(outline.back().children.size() == 260);
	CHECK(IsValidOutline(outline));
	CHECK(BuildOutline(outline) != NULL);

	// 6. GetTempNameNear with relative & forward-slash paths
	CString strTmp;
	CHECK(GetTempNameNear(_T("relative.djvu"), strTmp));
	DeleteFile(strTmp);
	CHECK(GetTempNameNear(_T("data/synthetic.djvu"), strTmp));
	DeleteFile(strTmp);
}

static void TestLibDjVuFixes()
{
	// 1. GRectMapper negative coordinates (GRatio operator* / operator/)
	GRectMapper mapper;
	mapper.set_input(GRect(0, 0, 100, 100));
	mapper.set_output(GRect(0, 0, 200, 200));
	int x = -10, y = -20;
	mapper.map(x, y);
	CHECK(x == -20 && y == -40);
	mapper.unmap(x, y);
	CHECK(x == -10 && y == -20);

	// 2. Corrupt/empty JPEG stream in GPixmap::create throws GException instead of NULL crash
	bool bThrown = false;
	try
	{
		GP<ByteStream> empty = ByteStream::create("", 0);
		GPixmap::create(*empty);
	}
	catch (GException&) { bThrown = true; }
	CHECK(bThrown);

	bThrown = false;
	try
	{
		GP<ByteStream> junk = ByteStream::create("not a valid jpeg or ppm", 23);
		GPixmap::create(*junk);
	}
	catch (GException&) { bThrown = true; }
	CHECK(bThrown);

	// 3. Malformed empty custom tags in DjVuANT do not crash
	const char* badAnno = "(maparea \"#1\" \"\" (rect 0 0 10 10) (opacity) (width) (lineclr) (backclr) (textclr))";
	GP<DjVuANT> ant = DjVuANT::create();
	GP<ByteStream> abs = ByteStream::create(badAnno, strlen(badAnno));
	bool bAnnoOk = true;
	try { ant->decode(*abs); } catch (GException&) { bAnnoOk = false; }
	CHECK(bAnnoOk);
}

static void TestWarmPaperSettings()
{
	CDisplaySettings s;
	CHECK(!s.bWarmPaper);
	CHECK(s.nWarmPaperLevel == 100);
	CHECK(s.GetWarmColor() == RGB(255, 241, 214));

	s.nWarmPaperLevel = 0;
	CHECK(s.GetWarmColor() == RGB(255, 255, 255));

	s.nWarmPaperLevel = 50;
	CHECK(s.GetWarmGreen() == 248 && s.GetWarmBlue() == 234);

	// Monotonic interpolation across the whole slider range 0..100
	int nPrevG = 255, nPrevB = 255;
	bool bMonotonic = true;
	for (int level = 0; level <= 100; ++level)
	{
		s.nWarmPaperLevel = level;
		int g = s.GetWarmGreen();
		int b = s.GetWarmBlue();
		COLORREF c = s.GetWarmColor();
		if (GetRValue(c) != 255 || GetGValue(c) != g || GetBValue(c) != b
			|| g > nPrevG || b > nPrevB || g < 241 || b < 214)
		{
			bMonotonic = false;
			break;
		}
		nPrevG = g;
		nPrevB = b;
	}
	CHECK(bMonotonic && nPrevG == 241 && nPrevB == 214);

	s.nWarmPaperLevel = -10;
	s.Fix();
	CHECK(s.nWarmPaperLevel == 100);

	s.nWarmPaperLevel = 150;
	s.Fix();
	CHECK(s.nWarmPaperLevel == 100);

	CDisplaySettings a, b;
	a.bWarmPaper = false; a.nWarmPaperLevel = 20;
	b.bWarmPaper = false; b.nWarmPaperLevel = 80;
	CHECK(a == b);

	a.bWarmPaper = true;
	b.bWarmPaper = true;
	CHECK(a != b);
	b.nWarmPaperLevel = 20;
	CHECK(a == b);

	// Toggling bInvertColors while bWarmPaper is ON must not trigger re-render
	a.bInvertColors = false;
	b.bInvertColors = true;
	CHECK(!a.IsInverted() && !b.IsInverted());
	CHECK(a == b);

	// With bWarmPaper OFF, bInvertColors does change appearance
	a.bWarmPaper = false;
	b.bWarmPaper = false;
	CHECK(!a.IsInverted() && b.IsInverted());
	CHECK(a != b);

	// Verify both EN and RU resource files define the slider, label, and format string
	static const char* rcFiles[] = { "..\\WinDjView.rc", "..\\Languages\\Russian\\WinDjViewRU.rc" };
	for (size_t i = 0; i < sizeof(rcFiles) / sizeof(rcFiles[0]); ++i)
	{
		ifstream in(rcFiles[i]);
		string text((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
		CHECK(text.find("IDC_WARM_PAPER_LEVEL") != string::npos);
		CHECK(text.find("IDC_WARM_PAPER_TEXT") != string::npos);
		CHECK(text.find("IDS_WARM_PAPER_TEXT") != string::npos);
		CHECK(text.find("%d%%") != string::npos);
	}
}

static void TestSelectionHighlight()
{
	BYTE tabR[256], tabG[256], tabB[256];

	// 1. Standard light mode: white -> #b4cfec (180, 207, 236), black ink stays #000000
	CDisplaySettings s;
	s.BuildSelectionTables(tabR, tabG, tabB);
	CHECK(tabR[0] == 0 && tabG[0] == 0 && tabB[0] == 0);
	CHECK(tabR[255] == 180 && tabG[255] == 207 && tabB[255] == 236);
	bool bMonoLight = true;
	for (int i = 1; i < 256; ++i)
	{
		if (tabR[i] < tabR[i - 1] || tabG[i] < tabG[i - 1] || tabB[i] < tabB[i - 1])
		{
			bMonoLight = false;
			break;
		}
	}
	CHECK(bMonoLight);

	// 2. Warm paper mode (0..100%): black ink stays #000000, paper stays distinctly blue (B > G > R)
	s.bWarmPaper = true;
	s.nWarmPaperLevel = 0;
	s.BuildSelectionTables(tabR, tabG, tabB);
	CHECK(tabR[255] == 180 && tabG[255] == 207 && tabB[255] == 236);

	s.nWarmPaperLevel = 100;
	s.BuildSelectionTables(tabR, tabG, tabB);
	int nWarmG = s.GetWarmGreen();
	int nWarmB = s.GetWarmBlue();
	CHECK(tabR[0] == 0 && tabG[0] == 0 && tabB[0] == 0);
	CHECK(tabR[255] == 163 && tabG[nWarmG] == 188 && tabB[nWarmB] == 214);
	CHECK(tabB[nWarmB] > tabG[nWarmG] && tabG[nWarmG] > tabR[255]);

	bool bWarmAllValid = true;
	for (int level = 0; level <= 100; ++level)
	{
		s.nWarmPaperLevel = level;
		s.BuildSelectionTables(tabR, tabG, tabB);
		int wg = s.GetWarmGreen();
		int wb = s.GetWarmBlue();
		if (tabR[0] != 0 || tabG[0] != 0 || tabB[0] != 0 ||
			!(tabB[wb] > tabG[wg] && tabG[wg] > tabR[255]))
		{
			bWarmAllValid = false;
			break;
		}
	}
	CHECK(bWarmAllValid);

	// 3. Dark mode (inverted): black background -> #2a5686 (42, 86, 134), white text stays #ffffff
	CDisplaySettings dark;
	dark.bInvertColors = true;
	dark.bWarmPaper = false;
	dark.BuildSelectionTables(tabR, tabG, tabB);
	CHECK(tabR[0] == 42 && tabG[0] == 86 && tabB[0] == 134);
	CHECK(tabR[255] == 255 && tabG[255] == 255 && tabB[255] == 255);
	bool bMonoDark = true;
	for (int i = 1; i < 256; ++i)
	{
		if (tabR[i] < tabR[i - 1] || tabG[i] < tabG[i - 1] || tabB[i] < tabB[i - 1])
		{
			bMonoDark = false;
			break;
		}
	}
	CHECK(bMonoDark);

	// 4. Dark mode + Warm paper: Warm paper overrides inversion -> uses light/warm Multiply tables
	dark.bWarmPaper = true;
	dark.nWarmPaperLevel = 100;
	dark.BuildSelectionTables(tabR, tabG, tabB);
	CHECK(tabR[0] == 0 && tabG[0] == 0 && tabB[0] == 0);
	CHECK(tabR[255] == 163 && tabG[dark.GetWarmGreen()] == 188 && tabB[dark.GetWarmBlue()] == 214);
}

static void TestTextLayerTabSetting()
{
	CAppSettings app;
	CHECK(!app.bShowTextLayerTab);

	static const char* rcFiles[] = { "..\\WinDjView.rc", "..\\Languages\\Russian\\WinDjViewRU.rc" };
	for (size_t i = 0; i < sizeof(rcFiles) / sizeof(rcFiles[0]); ++i)
	{
		ifstream in(rcFiles[i]);
		string text((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
		CHECK(text.find("IDC_SHOW_TEXT_LAYER_TAB") != string::npos);
	}

	// Verify compiled EN & RU resource DLLs have matching dialog controls
	HMODULE hEn = ::LoadLibraryEx(_T("out\\ui_en.dll"), NULL, LOAD_LIBRARY_AS_DATAFILE);
	HMODULE hRu = ::LoadLibraryEx(_T("out\\ui_ru.dll"), NULL, LOAD_LIBRARY_AS_DATAFILE);
	CHECK(hEn != NULL && hRu != NULL);
	if (hEn != NULL && hRu != NULL)
	{
		CHECK(HasAllDialogControls(hEn, hRu));
		CHECK(HasAllDialogControls(hRu, hEn));
		// Negative test: a module without WinDjView dialogs must be rejected
		CHECK(!HasAllDialogControls(hEn, ::GetModuleHandle(NULL)));

		// Instantiate all 4 Settings property pages from both EN and RU DLLs
		// and verify every DDX control exists (prevents "Attempted an unsupported operation")
		static const UINT kGeneralIDs[] = {
			IDC_TOP_LEVEL_DOCUMENTS, IDC_WARN_CLOSE_MULTIPLE, IDC_HIDE_SINGLE_TAB,
			IDC_GEN_ALL_THUMBNAILS, IDC_INVERT_WHEEL_ZOOM, IDC_CLOSE_ON_ESC,
			IDC_WRAP_BOOKMARKS, IDC_PROGRAM_SETTINGS_INTO_REGISTRY, IDC_DOCS_SETTINGS_INTO_REGISTRY,
			IDC_FULLSCREEN_CLICKS, IDC_FULLSCREEN_HIDESCROLL, IDC_FULLSCREEN_CONTINUOUS
		};
		static const UINT kDisplayIDs[] = {
			IDC_ADJUST_DISPLAY, IDC_HQ_COLOR_SCALING, IDC_SUBPIXEL_SCALING,
			IDC_CHANGE_PAGES_COLOR, IDC_CROP_PAGES, IDC_INVERT_COLORS,
			IDC_ADJUST_PRINTING, IDC_BRIGHTNESS, IDC_CONTRAST, IDC_GAMMA,
			IDC_WARM_PAPER_LEVEL, IDC_COMBO_UNITS,
			IDC_BRIGHTNESS_TEXT, IDC_CONTRAST_TEXT, IDC_GAMMA_TEXT, IDC_WARM_PAPER_TEXT
		};
		static const UINT kAdvancedIDs[] = {
			IDC_WARN_NOT_DEFAULT_VIEWER, IDC_RESTORE_VIEW, IDC_OPEN_LAST_DOCUMENTS,
			IDC_FIND_CONTENT_TITLE, IDC_DISABLE_POSITIONING, IDC_SHOW_TEXT_LAYER_TAB,
			IDC_CUSTOM_ZOOM_LEVELS, ID_CUSTOM_ZOOM_LIST, IDC_MAKE_DEFAULT, IDC_DEFAULT_VIEWER_STATUS
		};
		static const UINT kDictIDs[] = { IDC_LIST, IDC_CUSTOM_LOCATION, IDC_UNINSTALL };

		struct { UINT nDlg; const UINT* pIDs; size_t nCount; } pages[] = {
			{ IDD_SETTINGS_GENERAL, kGeneralIDs, sizeof(kGeneralIDs) / sizeof(kGeneralIDs[0]) },
			{ IDD_SETTINGS_DISPLAY, kDisplayIDs, sizeof(kDisplayIDs) / sizeof(kDisplayIDs[0]) },
			{ IDD_SETTINGS_ADVANCED, kAdvancedIDs, sizeof(kAdvancedIDs) / sizeof(kAdvancedIDs[0]) },
			{ IDD_SETTINGS_DICT, kDictIDs, sizeof(kDictIDs) / sizeof(kDictIDs[0]) },
		};

		::InitCommonControls();
		HWND hOwner = ::CreateWindow(_T("STATIC"), _T(""), WS_POPUP, 0, 0, 100, 100, NULL, NULL, ::GetModuleHandle(NULL), NULL);
		CHECK(hOwner != NULL);

		HMODULE libs[2] = { hEn, hRu };
		for (int l = 0; l < 2 && hOwner != NULL; ++l)
		{
			for (size_t p = 0; p < sizeof(pages) / sizeof(pages[0]); ++p)
			{
				HWND hDlg = ::CreateDialog(libs[l], MAKEINTRESOURCE(pages[p].nDlg), hOwner, NULL);
				CHECK(hDlg != NULL);
				if (hDlg != NULL)
				{
					bool bAllPresent = true;
					for (size_t c = 0; c < pages[p].nCount; ++c)
					{
						if (::GetDlgItem(hDlg, pages[p].pIDs[c]) == NULL)
						{
							bAllPresent = false;
							break;
						}
					}
					CHECK(bAllPresent);
					::DestroyWindow(hDlg);
				}
			}
		}
		if (hOwner != NULL) ::DestroyWindow(hOwner);
	}
	if (hEn != NULL) ::FreeLibrary(hEn);
	if (hRu != NULL) ::FreeLibrary(hRu);

	// Verify the built WinDjView.exe embeds both EN (0409) and RU (0419) menus/dialogs/strings
#ifdef _WIN64
	LPCTSTR pszExe = _T("..\\Release_x64\\WinDjView.exe");
#else
	LPCTSTR pszExe = _T("..\\Release\\WinDjView.exe");
#endif
	HMODULE hExe = ::LoadLibraryEx(pszExe, NULL, LOAD_LIBRARY_AS_DATAFILE);
	if (hExe != NULL)
	{
		WORD wEN = MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);
		WORD wRU = MAKELANGID(LANG_RUSSIAN, SUBLANG_DEFAULT);
		CHECK(::FindResourceEx(hExe, RT_MENU, MAKEINTRESOURCE(IDR_DjVuTYPE), wEN) != NULL);
		CHECK(::FindResourceEx(hExe, RT_MENU, MAKEINTRESOURCE(IDR_DjVuTYPE), wRU) != NULL);
		CHECK(::FindResourceEx(hExe, RT_DIALOG, MAKEINTRESOURCE(IDD_SETTINGS_ADVANCED), wEN) != NULL);
		CHECK(::FindResourceEx(hExe, RT_DIALOG, MAKEINTRESOURCE(IDD_SETTINGS_ADVANCED), wRU) != NULL);
		CHECK(::FindResourceEx(hExe, RT_STRING, MAKEINTRESOURCE(IDS_TEXT_TAB / 16 + 1), wEN) != NULL);
		CHECK(::FindResourceEx(hExe, RT_STRING, MAKEINTRESOURCE(IDS_TEXT_TAB / 16 + 1), wRU) != NULL);
		::FreeLibrary(hExe);
	}
}

static void TestToolbarIconSizes()
{
	CAppSettings settings;
	CHECK(settings.nToolbarIconSize == 16);

	struct StripSpec { UINT nID; int nWidth; int nHeight; };
	static const StripSpec specs[] = {
		{ IDR_MAINFRAME,          28 * 16, 16 },
		{ IDR_TOOLBAR_GRAYED,     28 * 16, 16 },
		{ IDR_TOOLBAR_24,         28 * 24, 24 },
		{ IDR_TOOLBAR_24_GRAYED,  28 * 24, 24 },
		{ IDR_TOOLBAR_32,         28 * 32, 32 },
		{ IDR_TOOLBAR_32_GRAYED,  28 * 32, 32 },
		{ IDR_DICT_BAR,            4 * 16, 16 },
		{ IDR_DICT_BAR_GRAYED,     4 * 16, 16 },
		{ IDR_DICT_BAR_24,         4 * 24, 24 },
		{ IDR_DICT_BAR_24_GRAYED,  4 * 24, 24 },
		{ IDR_DICT_BAR_32,         4 * 32, 32 },
		{ IDR_DICT_BAR_32_GRAYED,  4 * 32, 32 },
	};

	LPCTSTR libs[] = { _T("out\\ui_en.dll"), _T("out\\ui_ru.dll") };
	for (size_t l = 0; l < sizeof(libs) / sizeof(libs[0]); ++l)
	{
		HMODULE hLib = ::LoadLibraryEx(libs[l], NULL, LOAD_LIBRARY_AS_DATAFILE);
		CHECK(hLib != NULL);
		if (hLib == NULL)
			continue;

		for (size_t s = 0; s < sizeof(specs) / sizeof(specs[0]); ++s)
		{
			HBITMAP hbm = (HBITMAP)::LoadImage(hLib, MAKEINTRESOURCE(specs[s].nID),
				IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
			CHECK(hbm != NULL);
			if (hbm != NULL)
			{
				BITMAP bm = { 0 };
				::GetObject(hbm, sizeof(bm), &bm);
				CHECK(bm.bmWidth == specs[s].nWidth);
				CHECK(abs(bm.bmHeight) == specs[s].nHeight);
				CHECK(bm.bmBitsPixel == 32);
				::DeleteObject(hbm);
			}
		}

		// Both document and app menus must expose all 3 icon size commands
		HMENU hDocMenu = ::LoadMenu(hLib, MAKEINTRESOURCE(IDR_DjVuTYPE));
		HMENU hAppMenu = ::LoadMenu(hLib, MAKEINTRESOURCE(IDR_MAINFRAME));
		CHECK(hDocMenu != NULL && hAppMenu != NULL);
		if (hDocMenu != NULL && hAppMenu != NULL)
		{
			UINT cmds[] = { ID_TOOLBAR_SIZE_SMALL, ID_TOOLBAR_SIZE_MEDIUM, ID_TOOLBAR_SIZE_LARGE };
			for (size_t c = 0; c < sizeof(cmds) / sizeof(cmds[0]); ++c)
			{
				MENUITEMINFO mii = { sizeof(mii), MIIM_ID };
				CHECK(::GetMenuItemInfo(hDocMenu, cmds[c], FALSE, &mii) != 0);
				CHECK(::GetMenuItemInfo(hAppMenu, cmds[c], FALSE, &mii) != 0);
			}
		}
		if (hDocMenu != NULL) ::DestroyMenu(hDocMenu);
		if (hAppMenu != NULL) ::DestroyMenu(hAppMenu);
		::FreeLibrary(hLib);
	}
}

static GP<DjVuTXT> MakeTwoLineText(const char* szLine1Word1, const char* szLine1Word2,
	const char* szLine2Word1, const char* szLine2Word2, bool bSeparateParagraphs = false)
{
	TextZone page = Zone(DjVuTXT::PAGE, 0, 0, 1000, 1000);
	TextZone l1 = Zone(DjVuTXT::LINE, 50, 200, 950, 240, "", "\n");
	l1.children.push_back(Zone(DjVuTXT::WORD, 50, 200, 400, 240, szLine1Word1, " "));
	l1.children.push_back(Zone(DjVuTXT::WORD, 800, 200, 950, 240, szLine1Word2, ""));

	TextZone l2 = Zone(DjVuTXT::LINE, 50, 140, 950, 180, "", "\n");
	l2.children.push_back(Zone(DjVuTXT::WORD, 50, 140, 250, 180, szLine2Word1, " "));
	l2.children.push_back(Zone(DjVuTXT::WORD, 270, 140, 700, 180, szLine2Word2, ""));

	if (bSeparateParagraphs)
	{
		TextZone p1 = Zone(DjVuTXT::PARAGRAPH, 50, 200, 950, 240, "", "\037");
		p1.children.push_back(l1);
		TextZone p2 = Zone(DjVuTXT::PARAGRAPH, 50, 140, 950, 180, "", "\037");
		p2.children.push_back(l2);
		page.children.push_back(p1);
		page.children.push_back(p2);
	}
	else
	{
		page.children.push_back(l1);
		page.children.push_back(l2);
	}
	return BuildText(page);
}

static void TestHyphenSelection()
{
	// 1. Cyrillic duplicated-prefix OCR: "два ли-" / "линейно независимых"
	const char* szDva = "\xD0\xB4\xD0\xB2\xD0\xB0";
	const char* szLiHyphen = "\xD0\xBB\xD0\xB8-";
	const char* szLiUpperHyphen = "\xD0\x9B\xD0\xB8-";
	const char* szLineino = "\xD0\xBB\xD0\xB8\xD0\xBD\xD0\xB5\xD0\xB9\xD0\xBD\xD0\xBE";
	const char* szNezav = "\xD0\xBD\xD0\xB5\xD0\xB7\xD0\xB0\xD0\xB2\xD0\xB8\xD1\x81\xD0\xB8\xD0\xBC\xD1\x8B\xD1\x85";

	GP<DjVuTXT> pTxt = MakeTwoLineText(szDva, szLiHyphen, szLineino, szNezav);
	const DjVuTXT::Zone* pPrevWord = FindTextZone(pTxt->page_zone, Path(0, 1));
	const DjVuTXT::Zone* pWord = FindTextZone(pTxt->page_zone, Path(1, 0));
	const DjVuTXT::Zone* pWord2 = FindTextZone(pTxt->page_zone, Path(1, 1));
	const DjVuTXT::Zone* pLine2 = FindTextZone(pTxt->page_zone, Path(1));
	CHECK(pPrevWord != NULL && pWord != NULL && pWord2 != NULL && pLine2 != NULL);

	// Searching "линейно" (starts at 'л', offset 0) includes "ли-"
	CHECK(FindPrevHyphenWord(*pTxt, pWord, pWord->text_start) == pPrevWord);
	// Searching "инейно" (starts at 'и', offset +2 inside 4-byte "ли") includes "ли-"
	CHECK(FindPrevHyphenWord(*pTxt, pWord, pWord->text_start + 2) == pPrevWord);
	// Searching "нейно" (starts at 'н', offset +4 after "ли") does NOT include "ли-"
	CHECK(FindPrevHyphenWord(*pTxt, pWord, pWord->text_start + 4) == NULL);
	// Passing the whole LINE zone descends to its first word
	CHECK(FindPrevHyphenWord(*pTxt, pLine2, pWord->text_start) == pPrevWord);
	// Second word on line 2 never prepends line 1's last word
	CHECK(FindPrevHyphenWord(*pTxt, pWord2, pWord2->text_start) == NULL);
	// First word on line 1 has no previous line
	CHECK(FindPrevHyphenWord(*pTxt, FindTextZone(pTxt->page_zone, Path(0, 0)), 0) == NULL);

	// 2. Case-insensitive Cyrillic match ("Ли-" / "линейно")
	GP<DjVuTXT> pCase = MakeTwoLineText(szDva, szLiUpperHyphen, szLineino, szNezav);
	CHECK(FindPrevHyphenWord(*pCase, FindTextZone(pCase->page_zone, Path(1, 0)),
		FindTextZone(pCase->page_zone, Path(1, 0))->text_start) == FindTextZone(pCase->page_zone, Path(0, 1)));

	// 3. Alternative hyphens (U+00AC NOT SIGN, U+00AD SOFT HYPHEN, U+2010 HYPHEN) and opening punct
	const char* prefixes[] = {
		"\xD0\xBB\xD0\xB8\xC2\xAC",
		"\xD0\xBB\xD0\xB8\xC2\xAD",
		"\xD0\xBB\xD0\xB8\xE2\x80\x90",
		"(\xD0\xBB\xD0\xB8-"
	};
	for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i)
	{
		GP<DjVuTXT> pAlt = MakeTwoLineText(szDva, prefixes[i], szLineino, szNezav);
		const DjVuTXT::Zone* pW = FindTextZone(pAlt->page_zone, Path(1, 0));
		CHECK(FindPrevHyphenWord(*pAlt, pW, pW->text_start) == FindTextZone(pAlt->page_zone, Path(0, 1)));
	}

	// 4. Cross-paragraph break still finds the previous line's last word
	GP<DjVuTXT> pPara = MakeTwoLineText(szDva, szLiHyphen, szLineino, szNezav, true);
	const DjVuTXT::Zone* pParaWord = FindTextZone(pPara->page_zone, Path(1, 0, 0));
	const DjVuTXT::Zone* pParaPrev = FindTextZone(pPara->page_zone, Path(0, 0, 1));
	CHECK(FindPrevHyphenWord(*pPara, pParaWord, pParaWord->text_start) == pParaPrev);

	// 5. Empty placeholder word at end of previous line (legacy FineReader format)
	GP<DjVuTXT> pEmpty = MakeTwoLineText("two", "", "linear", "waves");
	const DjVuTXT::Zone* pEmptyWord = FindTextZone(pEmpty->page_zone, Path(1, 0));
	CHECK(FindPrevHyphenWord(*pEmpty, pEmptyWord, pEmptyWord->text_start) == FindTextZone(pEmpty->page_zone, Path(0, 1)));

	// 6. Negative cases: non-matching compound, standalone dash, no hyphen, equal length / punctuation only
	const char* negPrev[] = { "north-", "-", "two", "lin-", "lin-" };
	const char* negNext[] = { "eastern", "word", "twofold", "lin", "lin," };
	for (size_t i = 0; i < sizeof(negPrev) / sizeof(negPrev[0]); ++i)
	{
		GP<DjVuTXT> pNeg = MakeTwoLineText("a", negPrev[i], negNext[i], "b");
		const DjVuTXT::Zone* pW = FindTextZone(pNeg->page_zone, Path(1, 0));
		CHECK(FindPrevHyphenWord(*pNeg, pW, pW->text_start) == NULL);
	}
}

static TextZone MakeTwoLineZone(const char* szL1W1, const char* szL1W2,
	const char* szL2W1, const char* szL2W2, bool bSeparateParagraphs = false)
{
	TextZone page = Zone(DjVuTXT::PAGE, 0, 0, 1000, 1000);
	TextZone l1 = Zone(DjVuTXT::LINE, 50, 200, 950, 240, "", "\n");
	l1.children.push_back(Zone(DjVuTXT::WORD, 50, 200, 400, 240, szL1W1, " "));
	l1.children.push_back(Zone(DjVuTXT::WORD, 800, 200, 950, 240, szL1W2, ""));

	TextZone l2 = Zone(DjVuTXT::LINE, 50, 140, 950, 180, "", "\n");
	l2.children.push_back(Zone(DjVuTXT::WORD, 50, 140, 250, 180, szL2W1, " "));
	l2.children.push_back(Zone(DjVuTXT::WORD, 270, 140, 700, 180, szL2W2, ""));

	if (bSeparateParagraphs)
	{
		TextZone p1 = Zone(DjVuTXT::PARAGRAPH, 50, 200, 950, 240, "", "\037");
		p1.children.push_back(l1);
		TextZone p2 = Zone(DjVuTXT::PARAGRAPH, 50, 140, 950, 180, "", "\037");
		p2.children.push_back(l2);
		page.children.push_back(p1);
		page.children.push_back(p2);
	}
	else
	{
		page.children.push_back(l1);
		page.children.push_back(l2);
	}
	return page;
}

static void TestHyphenSync()
{
	const char* szS = "\xD1\x81";                                                        // "с"
	const char* szEaH = "\xD1\x8D\xD0\xB0-";                                             // "эа-"
	const char* szZaH = "\xD0\xB7\xD0\xB0-";                                             // "за-"
	const char* szZa = "\xD0\xB7\xD0\xB0";                                               // "за"
	const char* szRzH = "\xD1\x80\xD0\xB7-";                                             // "рз-"
	const char* szRazH = "\xD1\x80\xD0\xB0\xD0\xB7-";                                    // "раз-"
	const char* szEaDannymi = "\xD1\x8D\xD0\xB0\xD0\xB4\xD0\xB0\xD0\xBD\xD0\xBD\xD1\x8B\xD0\xBC\xD0\xB8";     // "эаданными"
	const char* szEaDainymi = "\xD1\x8D\xD0\xB0\xD0\xB4\xD0\xB0\xD0\xB8\xD0\xBD\xD1\x8B\xD0\xBC\xD0\xB8";     // "эадаиными"
	const char* szZaDannymi = "\xD0\xB7\xD0\xB0\xD0\xB4\xD0\xB0\xD0\xBD\xD0\xBD\xD1\x8B\xD0\xBC\xD0\xB8";     // "заданными"
	const char* szZaDannogo = "\xD0\xB7\xD0\xB0\xD0\xB4\xD0\xB0\xD0\xBD\xD0\xBD\xD0\xBE\xD0\xB3\xD0\xBE";     // "заданного"
	const char* szDannymi = "\xD0\xB4\xD0\xB0\xD0\xBD\xD0\xBD\xD1\x8B\xD0\xBC\xD0\xB8";                       // "данными"
	const char* szRzDannymi = "\xD1\x80\xD0\xB7\xD0\xB4\xD0\xB0\xD0\xBD\xD0\xBD\xD1\x8B\xD0\xBC\xD0\xB8";     // "рзданными"
	const char* szRazDannymi = "\xD1\x80\xD0\xB0\xD0\xB7\xD0\xB4\xD0\xB0\xD0\xBD\xD0\xBD\xD1\x8B\xD0\xBC\xD0\xB8"; // "разданными"
	const char* szSvoistv = "\xD1\x81\xD0\xB2\xD0\xBE\xD0\xB9\xD1\x81\xD1\x82\xD0\xB2\xD0\xB0\xD0\xBC\xD0\xB8"; // "свойствами"
	const char* szVolnami = "\xD0\xB2\xD0\xBE\xD0\xBB\xD0\xBD\xD0\xB0\xD0\xBC\xD0\xB8";                       // "волнами"

	// 1. Editing prev word ("эа-" -> "за-") syncs next word ("эаданными" -> "заданными") & keeps rect
	{
		TextZone root = MakeTwoLineZone(szS, szEaH, szEaDannymi, szSvoistv);
		GRect rcNext = FindTextZone(root, Path(1, 0))->rect;
		CHECK(SetTextZone(root, Path(0, 1), GUTF8String(szZaH)));
		CHECK(FindTextZone(root, Path(0, 1))->GetText() == GUTF8String(szZaH));
		CHECK(FindTextZone(root, Path(1, 0))->GetText() == GUTF8String(szZaDannymi));
		CHECK(FindTextZone(root, Path(1, 0))->rect == rcNext);
	}

	// 2. Editing prev word with length change ("рз-" -> "раз-") syncs next word ("рзданными" -> "разданными")
	{
		TextZone root = MakeTwoLineZone(szS, szRzH, szRzDannymi, szSvoistv);
		CHECK(SetTextZone(root, Path(0, 1), GUTF8String(szRazH)));
		CHECK(FindTextZone(root, Path(1, 0))->GetText() == GUTF8String(szRazDannymi));
	}

	// 3. Editing whole line 1 ("с эа-" -> "с за-") syncs line 2's first word
	{
		TextZone root = MakeTwoLineZone(szS, szEaH, szEaDannymi, szSvoistv);
		CHECK(SetTextZone(root, Path(0), GUTF8String((string(szS) + " " + szZaH).c_str())));
		CHECK(FindTextZone(root, Path(1, 0))->GetText() == GUTF8String(szZaDannymi));
	}

	// 4. Removing hyphen from prev word ("за-" -> "за") leaves next word untouched
	{
		TextZone root = MakeTwoLineZone(szS, szZaH, szZaDannymi, szSvoistv);
		CHECK(SetTextZone(root, Path(0, 1), GUTF8String(szZa)));
		CHECK(FindTextZone(root, Path(1, 0))->GetText() == GUTF8String(szZaDannymi));
	}

	// 5. Editing next word prefix ("эаданными" -> "заданными") syncs prev word ("эа-" -> "за-") & keeps rect
	{
		TextZone root = MakeTwoLineZone(szS, szEaH, szEaDannymi, szSvoistv);
		GRect rcPrev = FindTextZone(root, Path(0, 1))->rect;
		CHECK(SetTextZone(root, Path(1, 0), GUTF8String(szZaDannymi)));
		CHECK(FindTextZone(root, Path(0, 1))->GetText() == GUTF8String(szZaH));
		CHECK(FindTextZone(root, Path(0, 1))->rect == rcPrev);
	}

	// 6. Editing next word with prefix length change ("рзданными" -> "разданными") syncs prev word ("рз-" -> "раз-")
	{
		TextZone root = MakeTwoLineZone(szS, szRzH, szRzDannymi, szSvoistv);
		CHECK(SetTextZone(root, Path(1, 0), GUTF8String(szRazDannymi)));
		CHECK(FindTextZone(root, Path(0, 1))->GetText() == GUTF8String(szRazH));
	}

	// 7. Editing next word fixing both prefix and suffix typo ("эадаиными" -> "заданными") syncs prev word ("эа-" -> "за-")
	{
		TextZone root = MakeTwoLineZone(szS, szEaH, szEaDainymi, szSvoistv);
		CHECK(SetTextZone(root, Path(1, 0), GUTF8String(szZaDannymi)));
		CHECK(FindTextZone(root, Path(0, 1))->GetText() == GUTF8String(szZaH));
	}

	// 8. Editing whole line 2 ("эаданными свойствами" -> "заданными свойствами") syncs line 1's last word
	{
		TextZone root = MakeTwoLineZone(szS, szEaH, szEaDannymi, szSvoistv);
		CHECK(SetTextZone(root, Path(1), GUTF8String((string(szZaDannymi) + " " + szSvoistv).c_str())));
		CHECK(FindTextZone(root, Path(0, 1))->GetText() == GUTF8String(szZaH));
	}

	// 9. Editing only suffix ("заданными" -> "заданного") leaves prev word ("за-") unchanged
	{
		TextZone root = MakeTwoLineZone(szS, szZaH, szZaDannymi, szSvoistv);
		CHECK(SetTextZone(root, Path(1, 0), GUTF8String(szZaDannogo)));
		CHECK(FindTextZone(root, Path(0, 1))->GetText() == GUTF8String(szZaH));
	}

	// 10. Explicitly removing duplicate prefix ("заданными" -> "данными") leaves prev word ("за-") intact
	{
		TextZone root = MakeTwoLineZone(szS, szZaH, szZaDannymi, szSvoistv);
		CHECK(SetTextZone(root, Path(1, 0), GUTF8String(szDannymi)));
		CHECK(FindTextZone(root, Path(0, 1))->GetText() == GUTF8String(szZaH));
	}

	// 11. Replacing next word with an unrelated word ("заданными" -> "волнами") leaves prev word ("за-") intact
	{
		TextZone root = MakeTwoLineZone(szS, szZaH, szZaDannymi, szSvoistv);
		CHECK(SetTextZone(root, Path(1, 0), GUTF8String(szVolnami)));
		CHECK(FindTextZone(root, Path(0, 1))->GetText() == GUTF8String(szZaH));
	}

	// 12. Opening punctuation preserved on prev word: "(эа-" + "эаданными"
	{
		TextZone root = MakeTwoLineZone(szS, (string("(") + szEaH).c_str(), szEaDannymi, szSvoistv);
		CHECK(SetTextZone(root, Path(1, 0), GUTF8String(szZaDannymi)));
		CHECK(FindTextZone(root, Path(0, 1))->GetText() == GUTF8String((string("(") + szZaH).c_str()));

		CHECK(SetTextZone(root, Path(0, 1), GUTF8String((string("(") + szRazH).c_str())));
		CHECK(FindTextZone(root, Path(1, 0))->GetText() == GUTF8String(szRazDannymi));
	}

	// 13. Cross-paragraph sync works in both directions
	{
		TextZone root = MakeTwoLineZone(szS, szEaH, szEaDannymi, szSvoistv, true);
		CHECK(SetTextZone(root, Path(1, 0, 0), GUTF8String(szZaDannymi)));
		CHECK(FindTextZone(root, Path(0, 0, 1))->GetText() == GUTF8String(szZaH));

		CHECK(SetTextZone(root, Path(0, 0, 1), GUTF8String(szRazH)));
		CHECK(FindTextZone(root, Path(1, 0, 0))->GetText() == GUTF8String(szRazDannymi));
	}
}

// Menus and keys of the program, test.cmd builds them as separate libraries
struct Interface
{
	Interface(LPCTSTR pszLibrary)
	{
		hInstance = ::LoadLibraryEx(pszLibrary, NULL, LOAD_LIBRARY_AS_DATAFILE);
		hMenu = ::LoadMenu(hInstance, MAKEINTRESOURCE(IDR_DjVuTYPE));
		hAppMenu = ::LoadMenu(hInstance, MAKEINTRESOURCE(IDR_MAINFRAME));
		hAccel = ::LoadAccelerators(hInstance, MAKEINTRESOURCE(IDR_MAINFRAME));
		LoadCommands(hInstance, hMenu, hAccel, items);
	}
	~Interface() { ::DestroyMenu(hMenu); ::DestroyMenu(hAppMenu); ::FreeLibrary(hInstance); }

	const CommandItem* Find(UINT nID) const
	{
		for (size_t i = 0; i < items.size(); ++i)
			if (items[i].nID == nID)
				return &items[i];
		return NULL;
	}

	HINSTANCE hInstance;
	HMENU hMenu, hAppMenu;
	HACCEL hAccel;
	vector<CommandItem> items;
};

// Keys in the texts of the menu are the same as in the table of accelerators
static void CheckMenuKeys(const Interface& ui, HMENU hMenu)
{
	static const wchar_t* names[][2] = {
		{ L"\x0421\x0442\x0440\x0435\x043B\x043A\x0430 \x0432\x043B\x0435\x0432\x043E", L"\x2190" },
		{ L"\x0421\x0442\x0440\x0435\x043B\x043A\x0430 \x0432\x043F\x0440\x0430\x0432\x043E", L"\x2192" },
		{ L"\x0421\x0442\x0440\x0435\x043B\x043A\x0430 \x0432\x0432\x0435\x0440\x0445", L"\x2191" },
		{ L"\x0421\x0442\x0440\x0435\x043B\x043A\x0430 \x0432\x043D\x0438\x0437", L"\x2193" },
		{ L"\x041F\x043B\x044E\x0441", L"=" }, { L"\x041C\x0438\x043D\x0443\x0441", L"-" },
		{ L"Left Arrow", L"\x2190" }, { L"Right Arrow", L"\x2192" }, { L"Up Arrow", L"\x2191" }, { L"Down Arrow", L"\x2193" },
		{ L"Left", L"\x2190" }, { L"Right", L"\x2192" }, { L"+Up", L"+\x2191" }, { L"Down", L"\x2193" },
		{ L"Plus", L"=" }, { L"Minus", L"-" } };
	for (int i = 0; i < ::GetMenuItemCount(hMenu); ++i)
	{
		if (::GetSubMenu(hMenu, i) != NULL)
		{
			CheckMenuKeys(ui, ::GetSubMenu(hMenu, i));
			continue;
		}
		wchar_t text[300] = { 0 };
		::GetMenuString(hMenu, i, text, 300, MF_BYPOSITION);
		CString strText = text;
		int nTab = strText.Find('\t');
		if (nTab == -1)
			continue;
		CString strKey = strText.Mid(nTab + 1);
		for (size_t j = 0; j < sizeof(names)/sizeof(names[0]); ++j)
			strKey.Replace(names[j][0], names[j][1]);
		const CommandItem* pItem = ui.Find(::GetMenuItemID(hMenu, i));
		bool bFound = (pItem != NULL && (_T(", ") + pItem->strKeys + _T(", ")).Find(_T(", ") + strKey + _T(", ")) != -1);
		if (!bFound)
			printf("  menu key: %S (%S)\n", (LPCWSTR) strKey, pItem != NULL ? (LPCWSTR) pItem->strKeys : L"no item");
		CHECK(bFound);
	}
}

static CString Found(const Interface& ui, const wchar_t* query, size_t nIndex = 0)
{
	vector<int> found;
	FindCommands(ui.items, query, found);
	return nIndex < found.size() ? ui.items[found[nIndex]].strName : CString();
}

static void TestCommands()
{
	Interface en(_T("out\\ui_en.dll")), ru(_T("out\\ui_ru.dll"));
	const Interface* all[] = { &en, &ru };
	for (int i = 0; i < 2; ++i)
	{
		const Interface& ui = *all[i];
		CHECK(ui.hInstance != NULL && ui.hMenu != NULL && ui.hAccel != NULL && ui.items.size() > 100);
		set<UINT> ids;
		for (size_t j = 0; j < ui.items.size(); ++j)
		{
			const CommandItem& item = ui.items[j];
			bool bGood = !item.strName.IsEmpty() && !item.strSection.IsEmpty() && item.strName.FindOneOf(_T("\t\n")) == -1
					&& item.strHint.Find('\n') == -1 && (item.nID != 0 ? ids.insert(item.nID).second : !item.strKeys.IsEmpty());
			if (!bGood)
				printf("  command %u: %S\n", item.nID, (LPCWSTR) item.strName);
			CHECK(bGood);
		}
		CHECK(ids.count(ID_FILE_MRU_FILE1) == 0 && ids.count(ID_LANGUAGE_FIRST) == 0 && ids.count(ID_WINDOW_ACTIVATE_FIRST) == 0);
		CheckMenuKeys(ui, ui.hMenu);
		CheckMenuKeys(ui, ui.hAppMenu);
		CHECK(ui.Find(ID_SHOW_COMMANDS)->strKeys == _T("F1, Ctrl+Shift+P"));
		CHECK(ui.Find(ID_VIEW_NEXTPAGE)->strKeys == _T("Ctrl+PgDn") && ui.Find(ID_VIEW_WARM_PAPER)->strKeys == _T("C"));
		CHECK(ui.Find(ID_FIND_STRING)->strKeys == _T("F3") && ui.Find(ID_VIEW_BACK)->strKeys == L"Alt+\x2190");
	}

	// Both languages have the same commands and keys
	CHECK(en.items.size() == ru.items.size());
	for (size_t i = 0; i < min(en.items.size(), ru.items.size()); ++i)
		CHECK(en.items[i].nID == ru.items[i].nID && (en.items[i].nID == 0 || en.items[i].strKeys == ru.items[i].strKeys));

	// Search
	vector<int> found;
	FindCommands(en.items, _T("  "), found);
	CHECK(found.size() == en.items.size() && found[0] == 0 && found.back() == static_cast<int>(found.size()) - 1);
	FindCommands(en.items, _T("no such command"), found);
	CHECK(found.empty());
	CHECK(Found(en, L"fit WID") == en.Find(ID_ZOOM_FITWIDTH)->strName && Found(en, L"wid fit") == Found(en, L"fit wid"));
	CHECK(Found(en, L"ctrl+shift+s") == en.Find(ID_FILE_SAVE_COPY_AS)->strName);
	CHECK(Found(en, L"f11") == en.Find(ID_VIEW_FULLSCREEN)->strName);
	CHECK(Found(en, L"ctrl+shift+left") == en.Find(ID_ROTATE_LEFT)->strName);
	CHECK(Found(ru, L"alt+\x0432\x043F\x0440\x0430\x0432\x043E") == ru.Find(ID_VIEW_FORWARD)->strName);
	// Dark mode with ye instead of yo, and a word from the hint
	CHECK(Found(ru, L"\x0442\x0435\x043C\x043D") == ru.Find(ID_VIEW_DARK_MODE)->strName);
	CHECK(Found(ru, L"\x043C\x0430\x0441\x0448 \x0448\x0438\x0440") == ru.Find(ID_ZOOM_FITWIDTH)->strName);

	CHECK(GetKeyName(FVIRTKEY | FCONTROL | FALT, '1') == _T("Ctrl+Alt+1") && GetKeyName(FVIRTKEY | FSHIFT, VK_F3) == _T("Shift+F3"));
}

static double Seconds()
{
	LARGE_INTEGER time, frequency;
	::QueryPerformanceCounter(&time);
	::QueryPerformanceFrequency(&frequency);
	return static_cast<double>(time.QuadPart) / frequency.QuadPart;
}

// Changes of the contents in a big document: 3000 pages with titles, 10000 items
static void Profile(const TCHAR* pszSaveAs)
{
	double start = Seconds();
	Interface ui(_T("out\\ui_ru.dll"));
	printf("list of commands   %9.2f ms\n", 1000*(Seconds() - start));
	start = Seconds();
	vector<int> found;
	for (int i = 0; i < 1000; ++i)
		FindCommands(ui.items, _T("ctrl shift"), found);
	printf("search in commands %9.2f ms\n", Seconds() - start);

	CString strFile = TempFile("", 0);
	vector<string> titles(3000);
	for (size_t i = 0; i < titles.size(); ++i)
		titles[i] = "s" + string((const char*) GUTF8String(static_cast<int>(i)));
	WriteTitledDocument(strFile, titles);
	double t = Seconds();
	DjVuSource* p = DjVuSource::FromFile(strFile);
	printf("open               %9.2f ms\n", 1000*(Seconds() - t));

	vector<OutlineItem> items, copy;
	vector<GUTF8String> urls;
	for (int i = 0; i < 100; ++i)
	{
		items.push_back(Item("Chapter", "#1"));
		for (int j = 0; j < 99; ++j)
		{
			urls.push_back(GUTF8String("#") + GUTF8String((i*99 + j) % 3000 + 1));
			items.back().children.push_back(Item("Section with a title", urls.back()));
			items.back().children.back().strPosition = "10,20";
		}
	}
	t = Seconds();
	int nSum = 0;
	for (size_t i = 0; i < urls.size(); ++i)
		nSum += p->GetUrlToPagenum(urls[i]);
	printf("pages of 9900 links%9.2f ms (%d)\n", 1000*(Seconds() - t), nSum);

	DetachPositions(items);
	p->SetOutline(items);
	double steps[5] = { 0 };
	const int nRepeat = 20;
	for (int i = 0; i < nRepeat; ++i)
	{
		double t0 = Seconds();
		p->GetOutline(copy);
		double t1 = Seconds();
		AttachPositions(copy);
		double t2 = Seconds();
		DetachPositions(copy);
		double t3 = Seconds();
		p->SetOutline(copy);
		double t4 = Seconds();
		p->GetContents();
		double t5 = Seconds();
		steps[0] += t1 - t0; steps[1] += t2 - t1; steps[2] += t3 - t2; steps[3] += t4 - t3; steps[4] += t5 - t4;
	}
	const char* names[] = { "GetOutline", "AttachPositions", "DetachPositions", "SetOutline", "GetContents" };
	for (int i = 0; i < 5; ++i)
		printf("%-19s%9.2f ms\n", names[i], 1000*steps[i] / nRepeat);
	if (pszSaveAs != NULL)
		printf("%s\n", p->SaveAs(pszSaveAs) ? "saved" : "not saved");
	p->Release();
	DeleteFile(strFile);
}

static DWORD WINAPI WatchdogProc(void*)
{
#ifdef __SANITIZE_ADDRESS__
	::Sleep(400000);
#else
	::Sleep(90000);
#endif
	printf("  TIMEOUT: the last test does not finish\n");
	::ExitProcess(2);
	return 0;
}

// ---------------------------------------------------------------- fixes of 2026-12-31

static void TestControlCharacters()
{
	// These characters are not allowed in XML even as references. They come from
	// the clipboard or from the text of a document.
	DocSettings from, to;
	for (int c = 1; c < 0x20; ++c)
	{
		Bookmark bookmark;
		bookmark.SetPage(c);
		wstring title = L"a";
		title += static_cast<wchar_t>(c);
		title += L"b";
		bookmark.strTitle = MakeUTF8String(title);
		from.bookmarks.push_back(bookmark);
	}
	Bookmark bookmark;
	bookmark.strTitle = MakeUTF8String(wstring(L"\xFFFE\xFFFF\x7F~\xD83D\xDE00\x436"));
	from.bookmarks.push_back(bookmark);
	Annotation anno;
	anno.rects.push_back(GRect(1, 2, 3, 4));
	anno.strComment = GUTF8String("one\x0Btwo");
	anno.strURL = GUTF8String("http://a/\x1F");
	from.pageSettings[3].anno.push_back(anno);

	CHECK(Reload(from, to));
	CHECK(to.bookmarks.size() == 32 && to.pageSettings[3].anno.size() == 1);
	int c = 1;
	for (list<Bookmark>::iterator it = to.bookmarks.begin(); it != to.bookmarks.end() && c < 0x20; ++it, ++c)
	{
		wstring title, expected = L"a";
		if (c == 9 || c == 10 || c == 13)
			expected += static_cast<wchar_t>(c);
		MakeWString(it->strTitle, title);
		CHECK(title == expected + L"b" && it->nPage == c);
	}
	CHECK(to.bookmarks.back().strTitle == MakeUTF8String(wstring(L"\x7F~\xD83D\xDE00\x436")));
	CHECK(to.pageSettings[3].anno.front().strComment == GUTF8String("onetwo"));
	CHECK(to.pageSettings[3].anno.front().strURL == GUTF8String("http://a/"));

	// Settings which were written before are not lost too
	XMLParser p;
	CHECK(Parse(p, "<settings start-page=\"7\"><bookmarks><bookmark title=\"x&#11;y\" type=\"1\" page=\"2\" />"
			"<bookmark title=\"\xEF\xBF\xBE\" type=\"1\" page=\"3\" /></bookmarks></settings>"));
	DocSettings old;
	if (p.GetRoot() != NULL)
		old.Load(*p.GetRoot());
	CHECK(old.nPage == 7 && old.bookmarks.size() == 2);
	CHECK(old.bookmarks.size() == 2 && old.bookmarks.front().strTitle == GUTF8String("xy"));
	CHECK(Parse(p, "<a>1&#11;2</a>") && p.GetRoot()->text == L"12");
}

static void TestLinks()
{
	const wchar_t* safe[] = { L"http://a.b/c", L"HTTPS://a.b", L"mailto:a@b.c", L" www.a.b/c", L"\nhttp://a.b" };
	for (size_t i = 0; i < sizeof(safe)/sizeof(safe[0]); ++i)
		CHECK(IsWebLink(NormalizeLink(safe[i])));

	const wchar_t* unsafe[] = { L"calc.exe", L"C:\\Windows\\System32\\calc.exe", L"file:///C:/a.bat", L"file://server/a.exe",
		L"\\\\server\\share\\a.lnk", L"javascript:alert(1)", L"ms-settings:display", L"book.pdf", L"http:calc.exe",
		L"http:", L"http://", L"mailto:", L"www", L"", L"%windir%\\notepad.exe", L"ftp://a.b/c.exe", L"xhttp://a.b" };
	for (size_t i = 0; i < sizeof(unsafe)/sizeof(unsafe[0]); ++i)
		CHECK(!IsWebLink(NormalizeLink(unsafe[i])));

	// The address must stay one argument of the browser
	CHECK(NormalizeLink(L"http://a.b/\" --option \"\t\r\n") == L"http://a.b/%22 --option %22");
	CHECK(NormalizeLink(L"www.a.b") == L"http://www.a.b");
}

static void TestExportName()
{
	CHECK(MakePageFileName(_T("book.djvu"), 0, false) == _T("book.djvu_0001"));
	CHECK(MakePageFileName(_T("book"), 41, true) == _T("book_0042-sel"));
	CHECK(MakePageFileName(_T("100% book"), 4, false) == _T("100% book_0005"));
	CHECK(MakePageFileName(_T("Linear%20systems %s%n%d"), 4, true) == _T("Linear%20systems %s%n%d_0005-sel"));
}

static void TestReplacedSettings()
{
	CString strFolder = TempFile("", 0);
	DeleteFile(strFolder);
	CHECK(CreateDirectory(strFolder, NULL));
	CString strFile = strFolder + _T("\\Book.djvu"), strCopy = strFolder + _T("\\copy.djvu");
	const TCHAR* pszVersions[] = { _T("data\\synthetic.djvu"), _T("data\\lizard2002.djvu"), _T("data\\djvu2spec.djvu") };
	map<MD5, DocSettings>& all = DjVuSource::GetAllSettings();
	set<CString>& replaced = DjVuSource::GetReplacedSettings();
	replaced.clear();
	all.clear();  // Other tests used the same documents

	// The file changes twice while the program is running
	for (int i = 0; i < 4; ++i)
	{
		CHECK(CopyFile(pszVersions[i % 3], strFile, false));
		DjVuSource* p = DjVuSource::FromFile(i % 2 == 0 ? strFile : strFolder + _T("\\bOOK.djvu"));
		CHECK(p != NULL);
		if (p == NULL)
			return;
		DocSettings* pSettings = p->GetSettings();
		CHECK(pSettings->nPage == (i == 0 ? -1 : i - 1));
		CHECK(pSettings->bookmarks.size() == static_cast<size_t>(i));
		CHECK(AfxComparePath(pSettings->strLastKnownLocation, strFile));
		Bookmark bookmark;
		bookmark.SetPage(0);
		bookmark.strTitle = GUTF8String(i);
		pSettings->bookmarks.push_back(bookmark);
		pSettings->nPage = i;
		p->Release();

		size_t nRecords = 0;
		for (map<MD5, DocSettings>::iterator it = all.begin(); it != all.end(); ++it)
			if (AfxComparePath(it->second.strLastKnownLocation, strFile))
				++nRecords;
		CHECK(nRecords == 1);
	}
	CHECK(replaced.size() == 3);

	// A record that is used by another open file with the same contents stays
	CHECK(CopyFile(pszVersions[0], strCopy, false));
	DjVuSource* pOther = DjVuSource::FromFile(strCopy);
	DjVuSource* pSource = DjVuSource::FromFile(strFile);
	CHECK(pOther != NULL && pSource != NULL && pOther->GetSettings() == pSource->GetSettings());
	pSource->Release();
	CHECK(CopyFile(pszVersions[1], strFile, false));
	pSource = DjVuSource::FromFile(strFile);
	CHECK(pSource != NULL && pOther->GetSettings() != pSource->GetSettings());
	CHECK(pSource->GetSettings()->bookmarks.size() == 4 && pOther->GetSettings()->bookmarks.size() == 4);
	CHECK(AfxComparePath(pOther->GetSettings()->strLastKnownLocation, strCopy));
	pSource->Release();
	pOther->Release();

	// Stored settings are used only when there is nothing newer in memory
	CString strNew = strFolder + _T("\\new.djvu");
	CHECK(CopyFile(pszVersions[2], strNew, false));
	string bytes;
	{
		CFile file(strNew, CFile::modeRead);
		bytes.resize(static_cast<size_t>(file.GetLength()));
		file.Read(&bytes[0], static_cast<UINT>(bytes.length()));
	}
	bytes += "changed";
	string head = bytes.substr(0, 0x40000);
	DocSettings stored;
	stored.nPage = 5;
	stored.strLastKnownLocation = _T("X:\\elsewhere.djvu");
	stored.pageSettings[1000].anno.push_back(Annotation());
	stored.pageSettings[1000].anno.back().rects.push_back(GRect(1, 2, 3, 4));
	g_app.stored[MD5(head.data(), head.length()).ToString()] = stored.GetXML();
	{
		CFile file(strNew, CFile::modeWrite);
		file.Write(bytes.data(), static_cast<UINT>(bytes.length()));
	}
	pSource = DjVuSource::FromFile(strNew);
	CHECK(pSource != NULL && pSource->GetSettings()->nPage == 5);
	CHECK(pSource->GetSettings()->pageSettings.empty());
	CHECK(AfxComparePath(pSource->GetSettings()->strLastKnownLocation, strNew));
	pSource->Release();
	g_app.stored.clear();
	replaced.clear();

	DeleteFile(strFile);
	DeleteFile(strCopy);
	DeleteFile(strNew);
	CHECK(RemoveDirectory(strFolder));
}

static void TestNumbersInLinks()
{
	const char* locales[] = { "C", "English_United States.1252", "Ukrainian_Ukraine.1251", "Russian_Russia.1251" };
	string previous = setlocale(LC_ALL, NULL);
	for (size_t i = 0; i < sizeof(locales)/sizeof(locales[0]); ++i)
	{
		CHECK(setlocale(LC_ALL, locales[i]) != NULL);
		double x, y;
		ParsePosition("0.25", x, y);
		CHECK(x == 0.0 && y == 0.25);
		ParsePosition("0.125,0.75", x, y);
		CHECK(x == 0.125 && y == 0.75);
		ParsePosition("0.125;.5", x, y);
		CHECK(x == 0.125 && y == 0.5);
		ParsePosition(" 120, 34", x, y);  // "t120, 34"
		CHECK(x == 120.0 && y == 34.0);
		ParsePosition("-10.5,-20", x, y);
		CHECK(x == -10.5 && y == -20.0);
		ParsePosition("", x, y);
		CHECK(x == 0.0 && y == 0.0);
		ParsePosition("nan,1e300", x, y);
		CHECK(x == 0.0 && y == 1e9);

		double f = 0.0;
		CHECK(ParseNumber(_T("87,50%"), f) && f == 87.5);
		CHECK(ParseNumber(_T("87.50%"), f) && f == 87.5);
		CHECK(!ParseNumber(_T("abc"), f) && !ParseNumber(_T(""), f) && f == 87.5);

		// The zoom can be read after the regional settings are changed
		DocSettings from, to;
		from.fZoom = 87.5;
		GUTF8String xml = from.GetXML();
		CHECK(xml.search("zoom=\"87.50%\"") >= 0);
		setlocale(LC_ALL, locales[(i + 2) % 4]);
		CHECK(Reload(from, to) && to.fZoom == 87.5);
	}
	setlocale(LC_ALL, previous.c_str());
}

static void TestSafeWriting()
{
	string text;
	MakeUTF8File(L"\x41F\x440\x438 \xD83D\xDE00\r\n", text);
	CHECK(text == "\xEF\xBB\xBF\xD0\x9F\xD1\x80\xD0\xB8 \xF0\x9F\x98\x80\r\n");
	MakeUTF8File(L"", text);
	CHECK(text == "\xEF\xBB\xBF");
	MakeUTF8File(wstring(L"a\0b", 3), text);
	CHECK(text.length() == 6);

	CString strFolder = TempFile("", 0);
	DeleteFile(strFolder);
	CHECK(CreateDirectory(strFolder, NULL));
	CString strFile = strFolder + _T("\\settings");
	CHECK(WriteFileSafely(strFile, "first", 5) && ReadAll(CT2A(strFile)) == "first");
	CHECK(WriteFileSafely(strFile, "2", 1) && ReadAll(CT2A(strFile)) == "2");
	CHECK(WriteFileSafely(strFile, "", 0) && ReadAll(CT2A(strFile)).empty());

	// If the file can not be replaced, it stays as it was, without leftovers
	CHECK(WriteFileSafely(strFile, "old", 3));
	SetFileAttributes(strFile, FILE_ATTRIBUTE_READONLY);
	CHECK(!WriteFileSafely(strFile, "new", 3) && ReadAll(CT2A(strFile)) == "old");
	SetFileAttributes(strFile, FILE_ATTRIBUTE_NORMAL);
	{
		CFile locked(strFile, CFile::modeRead | CFile::shareDenyWrite);
		CHECK(!WriteFileSafely(strFile, "new", 3));
	}
	CHECK(ReadAll(CT2A(strFile)) == "old");
	CHECK(!WriteFileSafely(strFolder + _T("\\no\\such"), "x", 1));
	DeleteFile(strFile);
	CHECK(RemoveDirectory(strFolder));  // It is empty
}

static void TestClosedFiles()
{
	CString a = TempFile("", 0), b = TempFile("", 0), c = TempFile("", 0);
	ClosedFiles files;
	CHECK(files.IsEmpty() && files.TakeLast().IsEmpty());

	files.Add(a);
	files.Add(b);
	files.Add(c);
	files.Add(a);  // Closed again
	files.Add(_T(""));
	CHECK(files.TakeLast() == a);
	files.Remove(CString(c).MakeUpper());  // Opened in another way
	CHECK(files.TakeLast() == b);
	CHECK(files.IsEmpty());

	// Files which were deleted are skipped
	files.Add(a);
	files.Add(b);
	DeleteFile(b);
	CHECK(files.TakeLast() == a);
	files.Add(b);
	CHECK(!files.IsEmpty() && files.TakeLast().IsEmpty() && files.IsEmpty());

	for (int i = 0; i < 1000; ++i)
		files.Add(FormatString(_T("X:\\none\\%d"), i));
	files.Add(a);
	CHECK(files.TakeLast() == a && files.TakeLast().IsEmpty());
	DeleteFile(a);
	DeleteFile(c);
}

static void TestScreenDPI()
{
	// Sizes
	CHECK(GetScreenDPI() >= c_nDefaultDPI && ScalePixels(0) == 0);
	CHECK(ScalePixels(96) == GetScreenDPI() && ScalePixels(-96) == -GetScreenDPI());
	CHECK(ConvertPixels(100, 96, 96) == 100 && ConvertPixels(100, 96, 144) == 150);
	CHECK(ConvertPixels(100, 96, 120) == 125 && ConvertPixels(100, 96, 192) == 200);
	CHECK(ConvertPixels(-13, 96, 144) == -20 && ConvertPixels(1, 192, 96) == 1 && ConvertPixels(-1, 480, 96) == -1);
	CHECK(ConvertPixels(150, 144, 96) == 100 && ConvertPixels(7, 0, 96) == 7 && ConvertPixels(7, 96, -1) == 7);

	// Two icons, 2 by 2: the first is red with one transparent pixel, the second is blue
	const COLORREF crMask = RGB(192, 64, 32);
	const DWORD red = 0xFF0000, blue = 0x0000FF, mask = 0xC04020;
	DWORD pixels[] = { mask, red, blue, blue, red, red, blue, blue };
	BITMAPINFO bmi = { { sizeof(BITMAPINFOHEADER), 4, -2, 1, 32, BI_RGB } };
	DWORD* pBits = NULL;
	HBITMAP hBitmap = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, (void**) &pBits, NULL, 0);
	memcpy(pBits, pixels, sizeof(pixels));
	::GdiFlush();

	for (int nSize = 1; nSize <= 7; ++nSize)
	{
		HBITMAP hScaled = ScaleIcons(hBitmap, 2, 2, nSize, nSize, crMask);
		DIBSECTION dib;
		CHECK(::GetObject(hScaled, sizeof(dib), &dib) == sizeof(dib));
		CHECK(dib.dsBm.bmWidth == 2*nSize && abs(dib.dsBm.bmHeight) == nSize && dib.dsBm.bmBitsPixel == 32);
		const DWORD* p = (const DWORD*) dib.dsBm.bmBits;

		// Colors of the icons do not mix with each other or with the mask
		bool bColors = true;
		int nAlpha = 0;
		for (int y = 0; y < nSize; ++y)
		{
			for (int x = 0; x < 2*nSize; ++x)
			{
				DWORD dwPixel = p[2*nSize*y + x];
				if (x < nSize)
					nAlpha += dwPixel >> 24;
				if (x >= nSize ? dwPixel != (0xFF000000 | blue) : (dwPixel >> 24) != 0 && (dwPixel & 0xFFFFFF) != red)
					bColors = false;
			}
		}
		CHECK(bColors);
		// One quarter of the first icon is transparent at every size
		CHECK(abs(nAlpha - 255*nSize*nSize*3/4) <= nSize*nSize);
		if (nSize >= 2)
			CHECK((p[0] >> 24) == 0 && (p[2*nSize*nSize - 2*nSize] >> 24) == 255);
		::DeleteObject(hScaled);
	}

	// Own transparency of the bitmap is used instead of the mask
	pBits[0] = 0xFF000000 | mask;
	pBits[1] = 0x80000000 | red;
	::GdiFlush();
	HBITMAP hScaled = ScaleIcons(hBitmap, 4, 2, 8, 4, crMask);
	DIBSECTION dib;
	CHECK(::GetObject(hScaled, sizeof(dib), &dib) == sizeof(dib));
	const DWORD* p = (const DWORD*) dib.dsBm.bmBits;
	CHECK(p[0] == (0xFF000000 | mask) && p[2] == (0x80000000 | red) && p[4] == 0);
	::DeleteObject(hScaled);

	// Wrong sizes
	CHECK(ScaleIcons(NULL, 2, 2, 4, 4, crMask) == NULL && ScaleIcons(hBitmap, 0, 2, 4, 4, crMask) == NULL);
	CHECK(ScaleIcons(hBitmap, 5, 2, 4, 4, crMask) == NULL && ScaleIcons(hBitmap, 2, 3, 4, 4, crMask) == NULL);
	CHECK(ScaleIcons(hBitmap, 2, 2, 0, 4, crMask) == NULL);
	::DeleteObject(hBitmap);
}

// The 32-bit image list of Windows makes some colors darker by one when it blends an icon
static bool IsSameColor(DWORD dwColor1, DWORD dwColor2)
{
	return abs(GetRValue(dwColor1) - GetRValue(dwColor2)) <= 1 && abs(GetGValue(dwColor1) - GetGValue(dwColor2)) <= 1
			&& abs(GetBValue(dwColor1) - GetBValue(dwColor2)) <= 1;
}

// All icons of the program: the mask color is never seen, everything else is as in the file
static void TestIcons()
{
	static const struct { const char* pszName; UINT nID; int cx, cy, nIcons; COLORREF crMask; } icons[] =
	{
		{ "bookmarks", IDB_BOOKMARKS, 16, 16, 3, RGB(192, 64, 32) },
		{ "hourglass", IDB_HOURGLASS, 15, 24, 2, RGB(192, 0, 32) },
		{ "close", IDB_CLOSE, 10, 10, 1, RGB(192, 192, 192) },
		{ "settings", IDB_SETTINGS, 10, 10, 1, RGB(255, 255, 255) },
		{ "close tab", IDB_CLOSE_TAB, 14, 14, 4, RGB(0, 0, 255) },
	};
	const DWORD dwPaper = 0xFFF1D6;
	HMODULE hLib = ::LoadLibraryEx(_T("out\\ui_en.dll"), NULL, LOAD_LIBRARY_AS_DATAFILE);
	HDC hScreen = ::GetDC(NULL);
	CDC dc;
	dc.Attach(::CreateCompatibleDC(hScreen));

	for (int i = 0; i < sizeof(icons)/sizeof(icons[0]); ++i)
	{
		int cx = icons[i].cx, cy = icons[i].cy, nWidth = cx*icons[i].nIcons;
		HBITMAP hBitmap = (HBITMAP) ::LoadImage(hLib, MAKEINTRESOURCE(icons[i].nID), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
		BITMAP bm = { 0 };
		CHECK(::GetObject(hBitmap, sizeof(bm), &bm) != 0 && bm.bmWidth == nWidth && bm.bmHeight == cy);
		BITMAPINFO bmi = { { sizeof(BITMAPINFOHEADER), nWidth, -cy, 1, 32, BI_RGB } };
		vector<DWORD> source(nWidth*cy);
		CHECK(::GetDIBits(hScreen, hBitmap, 0, cy, &source[0], &bmi, DIB_RGB_COLORS) == cy);
		::DeleteObject(hBitmap);
		DWORD dwMask = RGB(GetBValue(icons[i].crMask), GetGValue(icons[i].crMask), GetRValue(icons[i].crMask));

		for (int nScale = 1; nScale <= 2; ++nScale)
		{
			CImageList list;
			CHECK(CreateIconList(list, (HBITMAP) ::LoadImage(hLib, MAKEINTRESOURCE(icons[i].nID), IMAGE_BITMAP, 0, 0,
					LR_CREATEDIBSECTION), cx, cy, icons[i].crMask, 96*nScale));
			CHECK(list.GetImageCount() == icons[i].nIcons);

			bmi.bmiHeader.biWidth = nWidth*nScale;
			bmi.bmiHeader.biHeight = -cy*nScale;
			DWORD* pBits = NULL;
			HBITMAP hResult = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, (void**) &pBits, NULL, 0);
			fill(pBits, pBits + nWidth*cy*nScale*nScale, dwPaper);
			HGDIOBJ hOld = ::SelectObject(dc.m_hDC, hResult);
			for (int k = 0; k < icons[i].nIcons; ++k)
				list.Draw(&dc, k, CPoint(k*cx*nScale, 0), ILD_NORMAL);
			::GdiFlush();

			int nMasked = 0, nMaskSeen = 0, nOther = 0;
			for (int y = 0; y < cy*nScale; ++y)
			{
				for (int x = 0; x < nWidth*nScale; ++x)
				{
					DWORD dwSource = source[(y/nScale)*nWidth + x/nScale] & 0xFFFFFF;
					DWORD dwResult = pBits[y*nWidth*nScale + x] & 0xFFFFFF;
					nMasked += (dwSource == dwMask);
					if (dwSource == dwMask)
						nMaskSeen += (dwResult != dwPaper);
					else
						nOther += !IsSameColor(dwResult, dwSource);
				}
			}
			if (nMaskSeen != 0 || nOther != 0)
				printf("  %s, %d%%: %d of %d transparent pixels are seen, %d others are wrong\n", icons[i].pszName, nScale*100, nMaskSeen, nMasked, nOther);
			CHECK(nMasked > 0 && nMaskSeen == 0 && nOther == 0);
			::SelectObject(dc.m_hDC, hOld);
			::DeleteObject(hResult);
		}
	}

	::ReleaseDC(NULL, hScreen);
	::FreeLibrary(hLib);
}

static AreaChange MakeLink(const char* pszURL, const char* pszComment, const GRect& rect)
{
	AreaChange change(AreaChange::All);
	change.strURL = pszURL;
	change.strComment = pszComment;
	change.rect = rect;
	return change;
}

static void TestLinkItems()
{
	// Everything is kept, also what is not known to the program
	string text = "(metadata (Author \"A (b) \\\"c\\\"\")) (unknown 1 2 (x \")\"))\n"
			"(maparea \"#3\" \"First\" (rect 10 20 30 40) (xor) (strange \"a\\\\\") )"
			"(maparea (url \"http://a.b/\" \"_blank\") \"\\320\\257\\nx\" (rect 1 2 3 4) (border #ff0000) (border_avis) (hilite #00FF00))\n"
			"(maparea \"\" \"poly\" (poly 1 1 100 1 100 100) (none)) (maparea \"\" \"note\" (text 5 6 70 80) (backclr #FFFFFF) (textclr #000000) (pushpin))"
			"(maparea \"\" \"bad\" (rect 1 2)) (background #FFFFFF)  \n";
	AnnoItems items;
	CHECK(ParseAnnotations(text, items) && items.size() == 8);
	string joined = JoinAnnotations(items);
	CHECK(joined.find("(unknown 1 2 (x \")\"))") != string::npos && joined.find("(maparea \"\" \"bad\" (rect 1 2))") != string::npos);
	CHECK(GetMapArea(items[0]) == NULL && GetMapArea(items[6]) == NULL && GetMapArea(items[2])->url == GUTF8String("#3"));
	CHECK(FindMapArea(items, GetMapArea(items[3])) == 3 && FindMapArea(items, NULL) == -1);
	items.push_back(items[3]);
	CHECK(FindMapArea(items, GetMapArea(items[3])) == 8);
	items.pop_back();

	// The target window, the unknown attribute and other areas stay
	AreaChange change = MakeLink("http://c.d/?a=\"\\", "One\ntwo \xD0\xAF", GRect(5, 6, 7, 8));
	change.nBorderType = GMapArea::SHADOW_EIN_BORDER;
	change.nBorderWidth = 5;
	AnnoItems changed = items;
	CHECK(ChangeMapArea(changed[3], change));
	GP<GMapArea> pArea = GetMapArea(changed[3]);
	CHECK(pArea->url == change.strURL && pArea->comment == change.strComment && pArea->target == GUTF8String("_blank"));
	CHECK(pArea->get_bound_rect() == change.rect && pArea->border_type == GMapArea::SHADOW_EIN_BORDER && pArea->border_width == 5);
	CHECK(!pArea->border_always_visible && pArea->hilite_color == 0xFFFFFFFF && changed[3].find("border_avis") == string::npos);
	CHECK(ChangeMapArea(changed[2], change) && changed[2].find("(strange \"a\\\\\")") != string::npos);
	CHECK(changed[2].find("(xor)") == string::npos && changed[2].find("(shadow_ein 5)") != string::npos);

	// The same values do not touch the text
	string old = changed[3];
	CHECK(ChangeMapArea(changed[3], change) && changed[3] == old);
	change = AreaChange(AreaChange::Border | AreaChange::BorderVisible);
	change.nBorderType = GMapArea::SOLID_BORDER;
	change.dwBorderColor = 0xFF0000;
	change.bBorderVisible = true;
	CHECK(ChangeMapArea(items[3], change) && items[3].find("#ff0000") != string::npos);

	// Fields without a meaning for a shape
	change = AreaChange(AreaChange::Look | AreaChange::Rect);
	change.rect = GRect(1, 1, 5, 5);
	change.bFill = true;
	change.dwFillColor = 0x123456;
	change.nOpacity = 30;
	change.nBorderType = GMapArea::SHADOW_IN_BORDER;
	old = changed[4];
	CHECK(ChangeMapArea(changed[4], change) && changed[4] == old);
	CHECK(ChangeMapArea(changed[5], change) && changed[5].find("(backclr #123456)") != string::npos && changed[5].find("hilite") == string::npos);
	CHECK(changed[5].find("(opacity 30)") != string::npos && changed[5].find("(textclr #000000) (pushpin)") != string::npos);
	CHECK(changed[5].find("(text 1 1 5 5)") != string::npos && changed[5].find("shadow") == string::npos);

	// Not possible
	old = changed[2];
	change.nBorderWidth = 2;
	CHECK(!ChangeMapArea(changed[2], change) && changed[2] == old);
	change.nBorderWidth = 3;
	change.rect = GRect(1, 1, 0, 5);
	CHECK(!ChangeMapArea(changed[2], change) && !ChangeMapArea(changed[0], change) && !ChangeMapArea(changed[6], change) && changed[2] == old);
	CHECK(CreateMapArea(change).empty());

	// Links and notes are different groups
	change = AreaChange(AreaChange::Look);
	change.nBorderType = GMapArea::SOLID_BORDER;
	change.dwBorderColor = 0x0000FF;
	changed = items;
	CHECK(ChangeSimilarAreas(changed, GetMapArea(items[2]), change) == 2 && changed[4] == items[4] && changed[5] == items[5]);
	CHECK(ChangeSimilarAreas(changed, GetMapArea(items[2]), change) == 0);
	CHECK(ChangeSimilarAreas(changed, GetMapArea(items[4]), change) == 1 && changed[5] == items[5]);
	CHECK(GetMapArea(changed[2])->border_color == 0x0000FF && GetMapArea(changed[2])->url == GUTF8String("#3"));

	// New areas
	string item = CreateMapArea(MakeLink("#5", "", GRect(100, 200, 30, 40)));
	pArea = GetMapArea(item);
	CHECK(pArea != NULL && pArea->url == GUTF8String("#5") && pArea->get_bound_rect() == GRect(100, 200, 30, 40));

	// Old programs do not double the backslash and write line ends as they are
	AnnoItems oldStyle;
	CHECK(ParseAnnotations(string("(maparea \"c:\\dir\\new\" \"a \\\"b\\\"\nc\" (rect 1 2 3 4) (xor))(mode color)\0garbage((", 78), oldStyle) && oldStyle.size() == 2);
	pArea = GetMapArea(oldStyle[0]);
	CHECK(pArea->url == GUTF8String("c:\\dir\\new") && pArea->comment == GUTF8String("a \"b\"\nc"));

	// Damaged text must not be changed
	const char* bad[] = { "(maparea \"\" \"\" (rect 1 2 3 4)", "(a))(b)", "(a \"b)", ")", "( a)", "(1 2)", "(\"a\" 2)" };
	for (int i = 0; i < sizeof(bad)/sizeof(bad[0]); ++i)
	{
		AnnoItems none;
		CHECK(!ParseAnnotations(bad[i], none) && none.empty());
	}
	AnnoItems none;
	CHECK(ParseAnnotations("", none) && ParseAnnotations(" \n", none) && none.empty() && JoinAnnotations(none).empty());

	// Random texts: never a crash, and the same meaning if they are accepted
	srand(12345);
	const char alphabet[] = "()\"\\ \n#1a-";
	const char* words[] = { "(maparea ", "\"#1\" ", "\"\" ", "(rect 1 2 3 4) ", "(xor) ", "(border #0000FF) ", ")", "(mode bw)", "(url \"a\" \"b\") ", "(hilite #FF00FF) " };
	int nAccepted = 0;
	for (int i = 0; i < 20000; ++i)
	{
		string random;
		for (int j = rand() % 12; j >= 0; --j)
			random += (rand() % 5 == 0 ? string(1, alphabet[rand() % (sizeof(alphabet) - 1)]) : string(words[rand() % (sizeof(words)/sizeof(words[0]))]));
		AnnoItems result;
		if (ParseAnnotations(random, result))
		{
			++nAccepted;
			AnnoItems again;
			if (!ParseAnnotations(JoinAnnotations(result), again) || again.size() != result.size())
				CHECK(false);
		}
	}
	CHECK(nAccepted > 500);

	// Words of a line
	vector<GRect> rects;
	rects.push_back(GRect(10, 100, 20, 10));
	rects.push_back(GRect(35, 98, 20, 14));
	rects.push_back(GRect(10, 80, 50, 10));
	rects.push_back(GRect(500, 80, 50, 10));
	rects.push_back(GRect(0, 0, 0, 0));
	JoinLineRects(rects);
	CHECK(rects.size() == 3 && rects[0].xmin == 10 && rects[0].xmax == 55 && rects[0].ymin == 98 && rects[0].ymax == 112);
}

// Everything that is shown is found in the text of the page, except for shared
// annotations, and writing the same items again changes nothing
static void TestLinkDocuments()
{
	const TCHAR* files[] = { _T("synthetic"), _T("lizard2002"), _T("lizard2007"), _T("djvu2spec") };
	int nAreas = 0, nShared = 0;
	for (int i = 0; i < sizeof(files)/sizeof(files[0]); ++i)
	{
		CString strFile = CString(_T("data\\")) + files[i] + _T(".djvu"), strCopy = TempFile("", 0);
		DocumentEdits edits;
		vector<string> shown;
		DjVuSource* p = DjVuSource::FromFile(strFile);
		CHECK(p != NULL);
		for (int nPage = 0; nPage < p->GetPageCount(); ++nPage)
		{
			AnnoItems items;
			CHECK(p->GetAnnoItems(nPage, items));
			PageInfo info = p->GetPageInfo(nPage, false, true);
			ostringstream out;
			int nFound = 0;
			for (list<Annotation>::iterator it = info.anno.begin(); it != info.anno.end(); ++it)
			{
				nFound += (FindMapArea(items, it->sourceArea) != -1);
				out << (const char*) it->strURL << '|' << (const char*) it->strComment << '|' << it->nBorderType << '|' << it->rects.size() << '\n';
			}
			int nOwn = 0;
			for (size_t j = 0; j < items.size(); ++j)
				nOwn += (GetMapArea(items[j]) != NULL);
			CHECK(nFound == nOwn);
			nAreas += nOwn;
			nShared += static_cast<int>(info.anno.size()) - nFound;
			shown.push_back(out.str());
			edits.anno[nPage] = items;
		}
		p->Release();

		CHECK(WriteEditedDocument(strFile, strCopy, edits));
		p = DjVuSource::FromFile(strCopy);
		CHECK(p != NULL);
		for (int nPage = 0; nPage < p->GetPageCount(); ++nPage)
		{
			PageInfo info = p->GetPageInfo(nPage, false, true);
			ostringstream out;
			for (list<Annotation>::iterator it = info.anno.begin(); it != info.anno.end(); ++it)
				out << (const char*) it->strURL << '|' << (const char*) it->strComment << '|' << it->nBorderType << '|' << it->rects.size() << '\n';
			CHECK(out.str() == shown[nPage]);
		}
		p->Release();
		DeleteFile(strCopy);
	}
	printf("  %d areas of pages, %d shared\n", nAreas, nShared);
	CHECK(nAreas > 0);
}

// Annotations which cannot be understood are shown as before, but never changed
static void TestDamagedLinks()
{
	CString strCopy = TempFile("", 0);

	// Add a chunk to the only page of the file
	string data = SinglePageData(_T("data\\djvu2spec.djvu")), anno = "(maparea \"#1\" \"Shown\" (rect 10 20 300 40) (xor)))(maparea \"#2\" \"\" (rect 1 2 3 4))";
	CHECK(data.substr(0, 8) == "AT&TFORM" && data.substr(12, 4) == "DJVU");
	data += string(data.length() % 2, '\0');
	anno += string(anno.length() % 2, ' ');
	string chunk = "ANTa";
	for (int i = 24; i >= 0; i -= 8)
		chunk += static_cast<char>(anno.length() >> i);
	data += chunk + anno;
	for (int i = 0; i < 4; ++i)
		data[8 + i] = static_cast<char>((data.length() - 12) >> (24 - 8*i));
	CString strPage = TempFile(data.data(), data.length());

	DjVuSource* p = DjVuSource::FromFile(strPage);
	CHECK(p != NULL && p->GetPageInfo(0, false, true).anno.size() == 1);
	AnnoItems items;
	CHECK(!p->GetAnnoItems(0, items));
	TextZone root;
	TextPath path;
	CHECK(p->GetTextZones(0, root));
	GP<DjVuTXT> pText = BuildText(root);
	CHECK(FindTextPath(pText->page_zone, pText->textUTF8.length()/2, path) && SetTextZone(root, path, "Correction"));
	p->SetTextZones(0, root);
	CHECK(p->SaveAs(strCopy) && ReadBinary(strCopy).find(anno) != string::npos);
	p->Release();
	DeleteFile(strPage);
	DeleteFile(strCopy);
}

static void TestLinkEditing()
{
	CString strFile = TempFile("", 0), strBackup = strFile + _T(".bak"), strOther = TempFile("", 0);
	CHECK(CopyFile(_T("data\\djvu2spec.djvu"), strFile, false));
	string original = DumpFile(strFile), bytes = ReadBinary(strFile);

	DjVuSource* p = DjVuSource::FromFile(strFile);
	ChangeCounter counter;
	p->GetSettings()->AddObserver(&counter);

	// New links on two pages in one step
	map<int, AnnoItems> changes, before;
	GRect rect(300, 400, 500, 60);
	for (int nPage = 2; nPage <= 5; nPage += 3)
	{
		AnnoItems items;
		CHECK(p->GetAnnoItems(nPage, items));
		before[nPage] = items;
		items.push_back(CreateMapArea(MakeLink("http://example.com/new", "Added", rect)));
		changes[nPage] = items;
	}
	size_t nOld = p->GetPageInfo(2, false, true).anno.size();
	p->SetAnnoItems(map<int, AnnoItems>());
	CHECK(!p->IsModified() && !p->CanUndo());
	p->SetAnnoItems(changes);
	CHECK(p->IsModified() && counter.nAnno == 2 && ReadBinary(strFile) == bytes);
	PageInfo info = p->GetPageInfo(2, false, true);
	CHECK(info.anno.size() == nOld + 1 && info.anno.back().strURL == GUTF8String("http://example.com/new") && info.anno.back().rects[0] == rect);
	// Also after the image is decoded
	CHECK(p->GetPage(2) != NULL && p->GetPageInfo(2, false, true).anno.size() == nOld + 1);

	p->Undo();
	CHECK(!p->IsModified() && counter.nAnno == 4 && p->GetPageInfo(2, false, true).anno.size() == nOld);

	// Copies and pages have the change
	p->SetAnnoItems(changes);
	CHECK(p->SaveAs(strOther) && DumpFile(strOther).find("http://example.com/new") != string::npos);
	set<int> pages;
	pages.insert(5);
	CHECK(p->SavePagesAs(strOther, pages) && DumpFile(strOther).find("http://example.com/new") != string::npos);

	// Text and links of one page, saved together
	TextZone root;
	TextPath path;
	CHECK(p->GetTextZones(2, root));
	GP<DjVuTXT> pText = BuildText(root);
	CHECK(FindTextPath(pText->page_zone, pText->textUTF8.length()/2, path) && SetTextZone(root, path, "Correction"));
	p->SetTextZones(2, root);
	CHECK(p->SaveChanges() && !p->IsModified() && PathFileExists(strBackup) && ReadBinary(strBackup) == bytes);
	p->Release();

	p = DjVuSource::FromFile(strFile);
	info = p->GetPageInfo(2, true, true);
	CHECK(info.anno.size() == nOld + 1 && info.anno.back().strComment == GUTF8String("Added") && info.pText->textUTF8.search("Correction") >= 0);

	// Delete all annotations of the page: they do not come back from the image
	changes.clear();
	changes[2] = AnnoItems();
	p->SetAnnoItems(changes);
	CHECK(p->GetPageInfo(2, false, true).anno.empty() && p->GetPage(2) != NULL && p->GetPageInfo(2, false, true).anno.empty());

	// Undo after saving writes the old state again
	CHECK(p->SaveChanges());
	p->Undo();
	CHECK(p->IsModified() && p->GetPageInfo(2, false, true).anno.size() == nOld + 1 && p->SaveChanges());
	p->Release();
	p = DjVuSource::FromFile(strFile);
	CHECK(p->GetPageInfo(2, false, true).anno.size() == nOld + 1);

	// Back to the original: only the text of page 2 is different
	p->SetAnnoItems(before);
	CHECK(p->SaveChanges());
	p->Release();
	CHECK(DumpFile(strFile).find("example.com/new") == string::npos);
	DeleteFile(strBackup);

	// A single page with each of the four rotations
	string data = SinglePageData(_T("data\\djvu2spec.djvu"));
	size_t nInfo = data.find("INFO");
	CHECK(nInfo != string::npos);
	const char flags[] = { 1, 6, 2, 5 };
	for (int i = 0; i < 4; ++i)
	{
		data[nInfo + 8 + 9] = flags[i];
		CString strRotated = TempFile(data.data(), data.length());
		p = DjVuSource::FromFile(strRotated);
		CSize szPage = p->GetPageInfo(0).szPage;
		CHECK(szPage.cx > 1000 && (szPage.cx > szPage.cy) == (i % 2 == 1));
		for (int nCrop = 0; nCrop < 2; ++nCrop)
		{
			AnnoItems items;
			CHECK(p->GetAnnoItems(0, items));
			// The place on the page as it is seen
			GRect shown(100, 200, 300, 40);
			items.push_back(CreateMapArea(MakeLink("#1", "", p->GetStoredRect(0, shown))));
			changes.clear();
			changes[0] = items;
			p->SetAnnoItems(changes);
			GRect result = p->GetPageInfo(0, false, true).anno.back().rects[0];
			if (result != shown)
				printf("  rotation %d: %d %d %d %d\n", i, result.xmin, result.ymin, result.xmax, result.ymax);
			CHECK(result == shown);
			p->Undo();
			if (nCrop == 0)
			{
				CRect rcCrop(30, 40, 50, 60);
				p->SetCropRect(0, 0, rcCrop);
				p->SetPageUndecoded(0);
				g_app.bCrop = true;
			}
		}
		g_app.bCrop = false;
		p->Release();
		DeleteFile(strRotated);
	}

	DeleteFile(strFile);
	DeleteFile(strOther);
}

static void TestDarkPages()
{
	CAppSettings app;
	CDisplaySettings display;
	CHECK(!app.bDarkMode && app.bDarkPages);

	ToggleDarkMode(app, display);
	CHECK(app.bDarkMode && display.IsInverted());

	// White pages are remembered
	ToggleDarkPages(app, display);
	CHECK(app.bDarkMode && !display.IsInverted());
	ToggleDarkMode(app, display);
	CHECK(!app.bDarkMode && !display.IsInverted());
	ToggleDarkMode(app, display);
	CHECK(app.bDarkMode && !display.IsInverted());

	// Dark pages without dark mode do not change that choice
	ToggleDarkMode(app, display);
	ToggleDarkPages(app, display);
	CHECK(!app.bDarkMode && display.IsInverted() && !app.bDarkPages);
	ToggleDarkMode(app, display);
	CHECK(!display.IsInverted());

	// Warm paper has priority, so it is switched off
	display.bWarmPaper = true;
	ToggleDarkPages(app, display);
	CHECK(display.IsInverted() && !display.bWarmPaper && app.bDarkPages);
}

// The same text file packed with dynamic and with fixed codes, in folder/WinDjView.exe
static const char* s_pszZipDynamic =
	"504b03041400000000000000215ce70d3574050000000500000009000000524541444d452e6d6441626f7574504b030414000000080000"
	"00215c0f95e29faf0000008706000014000000666f6c6465722f57696e446a566965772e6578659dd3b911c2301404d09c2a540292adc3"
	"3db80902730460c6a8ff6128402f20def9abbdb43e5e5b3887fd1afa7d0b7dfbf4f03ef6db71799ed61f14c7d03c861610963196f2189b"
	"7037e3bd02990dee26c804e55cc7584de08412a82cb85b9426ec55cd01ef65702e6a4f43d2fef41e3833fc35448d38135a6fe0cc909910"
	"75d3e0356a7888b86ba8afa85a789fe02faa07b48e453458af88b3ea4ebf48d89f5ae441de11999256436a568b182ce90b504b01021400"
	"1400000000000000215ce70d35740500000005000000090000000000000000000000800100000000524541444d452e6d64504b01021400"
	"1400000008000000215c0f95e29faf0000008706000014000000000000000000000080012c000000666f6c6465722f57696e446a566965"
	"772e657865504b05060000000002000200790000000d0100000000";
static const char* s_pszZipFixed =
	"504b03041400000008000000215c0f95e29fd00000008706000014000000666f6c6465722f57696e446a566965772e657865f3c9cc4b55"
	"3050c84f5328c9485528492d2e512828ca4f2f4acce5f2014919e29632c12d6589c74033dc7246a6b8e58cf1e833c1639f191e675ae0f1"
	"9d311e67e231d2c41cb79cb9111e33f1b8048f2bcdf0e8b3c4179a78bc678e2f39e0b1cf148f9996f8620f5f42c297fef0d987c74c533c"
	"feb3c013d47882d3084fac5be031d3148f338df004b505be048f2f51e3f183211e7d1678a2cf0c5fd4e2f1bb311eff19e28b073cb18e27"
	"4558e0f1ba399ee034c7a7cf984c3932dd82cf0ff8fc6e465e48e38b217c318b2f45e0484900504b010214001400000008000000215c0f"
	"95e29fd000000087060000140000000000000000000000800100000000666f6c6465722f57696e446a566965772e657865504b05060000"
	"00000100010042000000020100000000";

static string FromHex(const char* pszHex)
{
	string result;
	for (; pszHex[0] != 0; pszHex += 2)
	{
		int n = 0;
		sscanf(pszHex, "%2x", &n);
		result += static_cast<char>(n);
	}
	return result;
}

static void TestUpdates()
{
	CHECK(GetSHA256("") == _T("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
	CHECK(GetSHA256("abc") == _T("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));

	// Address of the last release
	CString strTag;
	CHECK(GetReleaseTag(_T("https://github.com/sergiokapone/WinDjView/releases/tag/v4.3"), strTag) && strTag == _T("v4.3"));
	CHECK(!GetReleaseTag(_T("https://github.com/sergiokapone/WinDjView/releases/latest"), strTag));
	CHECK(!GetReleaseTag(_T("https://github.com/sergiokapone/WinDjView/releases/tag/"), strTag));
	CHECK(!GetReleaseTag(_T("https://github.com/sergiokapone/WinDjView/releases/tag/v4/../x"), strTag));
	CHECK(!GetReleaseTag(_T("https://github.com/sergiokapone/WinDjView/releases/tag/beta"), strTag));
	CHECK(!GetReleaseTag(_T("https://github.com/login"), strTag) && strTag == _T("v4.3"));

	// List of checksums as it is in the releases
	ReleaseInfo release;
	release.strTag = _T("v4.2.1");
	const string strSums =
		"c6d77b36cb3bafd3938b0eb69e951befb0c624d2e04f6aece067050f27018940  WinDjView-Extended-4.2.1-x64.zip\r\n"
		"358691FAD24DF9321D78D8BA51E1EAF3F01360D8CAF2A3D3577CC4C2FA2D6691 *WinDjView-Extended-4.2.1-x86.zip\n";
	CHECK(FindReleaseArchive(strSums, true, release) && release.strFile == _T("WinDjView-Extended-4.2.1-x64.zip")
			&& release.strHash.Left(8) == _T("c6d77b36"));
	CHECK(FindReleaseArchive(strSums, false, release) && release.strFile == _T("WinDjView-Extended-4.2.1-x86.zip")
			&& release.strHash.Left(8) == _T("358691fa") && release.strHash.GetLength() == 64);
	CHECK(release.GetVersion() == _T("4.2.1"));
	ReleaseInfo other;
	CHECK(!FindReleaseArchive("", true, other) && !FindReleaseArchive(strSums.substr(0, 90), true, other));
	CHECK(!FindReleaseArchive("<html>Not found</html>", true, other) && !FindReleaseArchive(strSums.substr(5), true, other));
	string strBad = strSums;
	strBad.replace(strBad.find("WinDjView"), 9, "../../Win");
	CHECK(!FindReleaseArchive(strBad, true, other) && other.strFile.IsEmpty());

	// The settings
	other.Load(release.Save());
	CHECK(other.strTag == release.strTag && other.strFile == release.strFile && other.strHash == release.strHash);
	CHECK(ReleaseInfo().Save().IsEmpty() && ReleaseInfo().GetVersion().IsEmpty());
	const TCHAR* bad[] = { _T(""), _T("v4.3"), _T("v4.3|a.zip|123"), _T("|a.zip|"), _T("v4.3|..\\a.zip|") };
	for (int i = 0; i < 5; ++i)
	{
		CString strText = bad[i];
		if (i > 2)
			strText += release.strHash;
		other = release;
		other.Load(strText);
		CHECK(other.IsEmpty() && other.strFile.IsEmpty());
	}

	CHECK(IsUpdateCheckDue(0, 1700000000) && IsUpdateCheckDue(1700000000, 1700086400));
	CHECK(!IsUpdateCheckDue(1700000000, 1700086399) && !IsUpdateCheckDue(1700000000, 1700000000));
	CHECK(IsUpdateCheckDue(1800000000, 1700000000));  // The clock was wrong

	CHECK(GetSelfTestCode(_T("4.3")) == GetSelfTestCode(_T("4.3.0.0")) && GetSelfTestCode(_T("4.3")) != GetSelfTestCode(_T("4.2.1")));
	CHECK(GetSelfTestCode(_T("")) > 1 && GetSelfTestCode(_T("4.3")) > 1);
}

static void TestZipFiles()
{
	string strText;
	for (int i = 0; i < 60; ++i)
		strText += "Line " + string(CStringA(FormatString(_T("%d"), i*i % 97))) + " of the test program\n";

	const string zips[] = { FromHex(s_pszZipDynamic), FromHex(s_pszZipFixed) };
	string strData;
	for (int i = 0; i < 2; ++i)
	{
		CHECK(ReadZipFile(zips[i], "windjview.EXE", strData) && strData == strText);
		CHECK(!ReadZipFile(zips[i], "other.exe", strData) && strData.empty());

		// Every damaged archive is either refused or gives the same file
		bool bGood = true;
		for (size_t j = 0; j < zips[i].size(); ++j)
		{
			for (int nBit = 0; nBit < 8; ++nBit)
			{
				string strZip = zips[i];
				strZip[j] ^= 1 << nBit;
				if (ReadZipFile(strZip, "WinDjView.exe", strData) ? strData != strText : !strData.empty())
					bGood = false;
			}
			if (ReadZipFile(zips[i].substr(0, j), "WinDjView.exe", strData))
				bGood = false;
		}
		CHECK(bGood);
	}
	CHECK(!ReadZipFile("", "WinDjView.exe", strData) && !ReadZipFile("PK\x05\x06", "WinDjView.exe", strData));
}

static void TestInstallProgram()
{
	// Libraries with resources of the program have its version
	CString strVersion;
	bool b64Bit = true;
	CHECK(GetProgramVersion(_T("out\\ui_en.dll"), strVersion, b64Bit) && !b64Bit && strVersion.GetLength() >= 7);
	CHECK(!GetProgramVersion(_T("tests.cpp"), strVersion, b64Bit) && !GetProgramVersion(_T("none.exe"), strVersion, b64Bit));

	string strNew = ReadAll("out\\ui_en.dll");
	CString strProgram = TempFile("old program", 11);
	CString strNewPath = GetNewProgramPath(strProgram), strOldPath = strProgram + _T(".old");
	CopyFile(_T("out\\ui_en.dll"), strNewPath, FALSE);
	CString strHash;
	{
		CFile file(strNewPath, CFile::modeRead | CFile::shareDenyNone);
		string strData(static_cast<size_t>(file.GetLength()), 0);
		file.Read(&strData[0], static_cast<UINT>(strData.size()));
		strHash = GetSHA256(strData);
	}

	// Another file than the one which was tested
	CHECK(!InstallProgram(strProgram, GetSHA256("something")) && !InstallProgram(strProgram, _T("")));
	CHECK(ReadAll(CStringA(strProgram)) == "old program" && PathFileExists(strNewPath));

	CHECK(InstallProgram(strProgram, strHash));
	CHECK(ReadAll(CStringA(strProgram)) == strNew && ReadAll(CStringA(strOldPath)) == "old program" && !PathFileExists(strNewPath));
	CHECK(!InstallProgram(strProgram, strHash) && ReadAll(CStringA(strProgram)) == strNew);  // Nothing to install

	// Another copy of the program was first
	CopyFile(_T("out\\ui_en.dll"), strNewPath, FALSE);
	CHECK(InstallProgram(strProgram, strHash) && !PathFileExists(strNewPath) && ReadAll(CStringA(strOldPath)) == "old program");

	// The next start
	CopyFile(_T("out\\ui_en.dll"), strNewPath, FALSE);
	DeleteOldProgram(strProgram);
	CHECK(!PathFileExists(strOldPath) && PathFileExists(strNewPath) && ReadAll(CStringA(strProgram)) == strNew);
	HANDLE hFile = CreateFile(strNewPath, FILE_WRITE_ATTRIBUTES, 0, NULL, OPEN_EXISTING, 0, NULL);
	SYSTEMTIME st = { 2020, 1, 0, 1 };
	FILETIME ft;
	SystemTimeToFileTime(&st, &ft);
	SetFileTime(hFile, NULL, NULL, &ft);
	CloseHandle(hFile);
	DeleteOldProgram(strProgram);
	CHECK(!PathFileExists(strNewPath) && PathFileExists(strProgram));

	// The old program is the only one which is left: do not delete it
	MoveFile(strProgram, strOldPath);
	DeleteOldProgram(strProgram);
	CHECK(PathFileExists(strOldPath));
	DeleteFile(strOldPath);
}

int wmain(int argc, wchar_t** argv)
{
	AfxWinInit(::GetModuleHandle(NULL), NULL, ::GetCommandLine(), 0);
	::SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
	setvbuf(stdout, NULL, _IONBF, 0);
	DjVuSource::SetApplication(&g_app);

	if (argc > 2 && wcscmp(argv[1], L"--dump") == 0)
	{
		for (int i = 2; i < argc; ++i)
			printf("%s", DumpFile(argv[i]).c_str());
		return 0;
	}
	if (argc > 4 && wcscmp(argv[1], L"--ppm") == 0)
	{
		DjVuSource* p = DjVuSource::FromFile(argv[2]);
		int nPage = _wtoi(argv[3]) - 1;
		GP<DjVuImage> image = (p != NULL && nPage >= 0 && nPage < p->GetPageCount() ? p->GetPage(nPage) : GP<DjVuImage>());
		if (image == NULL)
			return 1;
		GRect rect(0, 0, image->get_width(), image->get_height());
		GP<GPixmap> pm = image->get_pixmap(rect, rect);
		if (pm == NULL)
			return 1;
		pm->save_ppm(*ByteStream::create(GURL::Filename::UTF8(MakeUTF8String(CString(argv[4]))), "wb"));
		return 0;
	}
	if (argc > 1 && wcscmp(argv[1], L"--profile") == 0)
	{
		// The document can be saved to try it in the program
		Profile(argc > 2 ? argv[2] : NULL);
		return 0;
	}
	if (argc > 4 && wcscmp(argv[1], L"--fuzz") == 0)
	{
		ifstream in(argv[2], ios::binary);
		stringstream s;
		s << in.rdbuf();
		for (int nSeed = _wtoi(argv[3]); nSeed < _wtoi(argv[4]); ++nSeed)
		{
			printf("%d\n", nSeed);
			Fuzz(s.str(), nSeed);
		}
		return 0;
	}

	::CloseHandle(::CreateThread(NULL, 0, WatchdogProc, NULL, 0, NULL));

	static const struct { const char* name; void (*func)(); } tests[] = {
		{ "XML references", TestXMLReferences },
		{ "XML unescaped ampersand", TestXMLUnescapedAmpersand },
		{ "XML structure", TestXMLStructure },
		{ "XML from a file", TestXMLFile },
		{ "Settings: file path", TestSettingsPath },
		{ "Settings: round trip", TestSettingsRoundTrip },
		{ "Settings: bookmarks", TestBookmarks },
		{ "Settings: annotations", TestAnnotations },
		{ "Session", TestSession },
		{ "Utilities", TestGlobal },
		{ "Failed open releases the lock", TestFailedOpenReleasesLock },
		{ "Shared source", TestSharedSource },
		{ "Crop rotation", TestCropRotation },
		{ "MMR overflow (CVE-2025-53367)", TestMMROverflow },
		{ "Documents", TestDocuments },
		{ "JPEG", TestJPEG },
		{ "Page numbers", TestPageNumbers },
		{ "Page number", TestPageNumber },
		{ "Destinations", TestDestinations },
		{ "Commands", TestCommands },
		{ "Filter names", TestFilterNames },
		{ "Save pages", TestSavePages },
		{ "Text zones", TestTextZones },
		{ "Write edited", TestWriteEdited },
		{ "Outline editing", TestOutlineEditing },
		{ "Source editing", TestSourceEditing },
		{ "Damaged documents", TestDamagedDocuments },
		{ "Truncated documents", TestTruncatedDocuments },
		{ "Scaling edge cases", TestScaling },
		{ "GDI+ x64 startup", TestGdiPlus },
		{ "MD5 and ANSI conversion", TestMD5AndANSI },
		{ "XML and Session fixes", TestXMLAndSessionFixes },
		{ "Bookmarks parent and delete", TestBookmarksParentAndDelete },
		{ "Source crop and cache", TestSourceCropAndCache },
		{ "DocEdit fixes", TestDocEditFixes },
		{ "libdjvu fixes", TestLibDjVuFixes },
		{ "Warm paper settings", TestWarmPaperSettings },
		{ "Selection highlight", TestSelectionHighlight },
		{ "Hyphenated word selection", TestHyphenSelection },
		{ "Hyphenated word sync", TestHyphenSync },
		{ "Text layer tab setting", TestTextLayerTabSetting },
		{ "Toolbar icon sizes", TestToolbarIconSizes },
		{ "Control characters in settings", TestControlCharacters },
		{ "Links to programs", TestLinks },
		{ "Names of exported pages", TestExportName },
		{ "Settings of a changed file", TestReplacedSettings },
		{ "Numbers in links", TestNumbersInLinks },
		{ "Safe writing", TestSafeWriting },
		{ "Closed files", TestClosedFiles },
		{ "Dark pages", TestDarkPages },
		{ "Scaled displays", TestScreenDPI },
		{ "Icons", TestIcons },
		{ "Text of annotations", TestLinkItems },
		{ "Links of all documents", TestLinkDocuments },
		{ "Damaged annotations", TestDamagedLinks },
		{ "Links in the document", TestLinkEditing },
		{ "Updates", TestUpdates },
		{ "Zip files", TestZipFiles },
		{ "Installation of updates", TestInstallProgram },
	};
	// "--part 0 3", "--part 1 3" and "--part 2 3" together run everything
	bool bPart = (argc > 3 && wcscmp(argv[1], L"--part") == 0 && _wtoi(argv[3]) > 0);
	for (size_t i = 0; i < sizeof(tests)/sizeof(tests[0]); ++i)
	{
		if (bPart && static_cast<int>(i % _wtoi(argv[3])) != _wtoi(argv[2]))
			continue;
		DWORD dwStart = ::GetTickCount();
		printf("%s\n", tests[i].name);
		tests[i].func();
		if (::GetTickCount() - dwStart > 5000)
			printf("  %u s\n", (::GetTickCount() - dwStart) / 1000);
	}
	printf("\n%d checks, %d failed\n", g_nChecks, g_nFailed);
	return g_nFailed == 0 ? 0 : 1;
}
