#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <propidl.h>
#include <commctrl.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <oleauto.h>
#include <string>
#include <vector>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <process.h>
#include "pdfium_import.h"
using namespace Gdiplus;
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"shlwapi.lib")
#pragma comment(lib,"ole32.lib")
namespace {
enum { ID_ADD=1001, ID_REMOVE, ID_UP, ID_DOWN, ID_LIST=1100, ID_PREVIEW, ID_STATUS, ID_EXPORT, ID_SCAN, ID_ROTATE_LEFT, ID_ROTATE_RIGHT, ID_CROP, ID_SCAN_COLOR=1201, ID_SCAN_GRAY, ID_SCAN_TEXT, ID_SCAN_DEFAULT, ID_UNDO, ID_REDO, ID_SAVE_IMAGES, ID_CLEAR, ID_CROP_RESET, ID_CROP_LEFT=1301, ID_CROP_RIGHT, ID_CROP_TOP, ID_CROP_BOTTOM, ID_CROP_ALL, ID_EDITOR_PREV=1306, ID_EDITOR_NEXT, ID_EDITOR_ZOOM_OUT, ID_EDITOR_ZOOM_IN, ID_EDITOR_FIT };
constexpr UINT WM_APP_IMPORT_DONE = WM_APP + 1;
constexpr UINT WM_APP_EXPORT_DONE = WM_APP + 2;
struct Page { std::wstring path,name,thumbnailPath; int thumbnailIndex=-1; ULONGLONG thumbnailSize=0; FILETIME thumbnailWriteTime{}; };
std::vector<Page> pages;std::vector<std::vector<Page>> undoHistory,redoHistory;LONG scanIntent=0,scanBias=131072;std::wstring outputFolder;
HWND wnd,listView,preview,statusBar,editorWnd=nullptr;
WNDPROC oldListProc=nullptr;
HWND toolbarSeparators[4]{};
HIMAGELIST images;
ULONG_PTR gdipToken;
HFONT fontHandle;
HANDLE importThread=nullptr;
bool importRunning=false,closeAfterImport=false;
HANDLE exportThread=nullptr;
bool exportRunning=false,closeAfterExport=false;
struct ExportResult { HWND owner=nullptr; std::vector<Page> pages; std::wstring outputPath,folder; ULONG quality=90; int imageFormat=0; bool separate=false,images=false,success=false; int saved=0,failed=0; };
struct ImportResult { HWND owner=nullptr; std::vector<std::wstring> paths; std::vector<Page> accepted; std::vector<std::wstring> failures; };
int selected=-1;bool pageDragging=false;int pageDragSource=-1,pageDropTarget=-1;HIMAGELIST pageDragImage=nullptr;
Bitmap* previewBitmap=nullptr;std::wstring previewBitmapPath;UINT previewOriginalWidth=0,previewOriginalHeight=0;ULONGLONG previewFileSize=0;FILETIME previewWriteTime{};
bool cropMode=false,cropHasSelection=false,draggingCrop=false,cropPending=false,cropCreatingSelection=false,cropSyncingControls=false; RECT cropRect{},cropStartRect{}; LONG cropStartX=0,cropStartY=0; int cropDragHandle=0; WNDPROC oldPreviewProc=nullptr;
REAL previewZoom=1.0f,previewPanX=0.0f,previewPanY=0.0f;bool previewPanning=false;POINT previewPanStart{};REAL previewPanOriginX=0,previewPanOriginY=0;
enum { CROP_NONE=0,CROP_LEFT=1,CROP_RIGHT=2,CROP_TOP=4,CROP_BOTTOM=8,CROP_MOVE=16 };
LRESULT CALLBACK ListViewProc(HWND h,UINT m,WPARAM w,LPARAM l);
void DrawPreview(HWND h,HDC dc);
void NavigateEditor(int delta);
void LayoutMain(int width,int height){
 const int ids[]={ID_ADD,ID_SCAN,ID_EXPORT,ID_SAVE_IMAGES,ID_UNDO,ID_REDO,ID_ROTATE_LEFT,ID_ROTATE_RIGHT,ID_CROP,ID_UP,ID_DOWN,ID_REMOVE,ID_CLEAR};
 const int widths[]={62,52,70,80,48,48,72,72,52,58,58,60,68};
 int x=12;int separator=0;
 for(int i=0;i<13;++i){HWND control=GetDlgItem(wnd,ids[i]);if(control)MoveWindow(control,x,8,widths[i],40,TRUE);x+=widths[i]+2;
  if(i==1||i==3||i==5||i==8){if(toolbarSeparators[separator])MoveWindow(toolbarSeparators[separator],x+3,12,2,30,TRUE);x+=18;++separator;}}
 const int top=58,bottom=36;
 if(listView)MoveWindow(listView,12,top,(std::max)(300,width-24),(std::max)(120,height-top-bottom),TRUE);
 if(statusBar)MoveWindow(statusBar,14,height-28,width-28,20,TRUE);
}
void StartImageExport(const std::vector<Page>& selectedPages,const std::wstring& folder,int format);
std::wstring BaseName(const std::wstring& p){const wchar_t* n=PathFindFileNameW(p.c_str());return n?n:p;}
void Rebuild(int wanted);
bool SaveSession();bool LoadSession();
void Status(){
 int count=0;for(int i=ListView_GetNextItem(listView,-1,LVNI_SELECTED);i>=0;i=ListView_GetNextItem(listView,i,LVNI_SELECTED))++count;
 wchar_t b[128];swprintf_s(b,L"%u page(s) | %u selected",(unsigned)pages.size(),(unsigned)count);SetWindowTextW(statusBar,b);
 if(wnd){EnableWindow(GetDlgItem(wnd,ID_UNDO),!undoHistory.empty());EnableWindow(GetDlgItem(wnd,ID_REDO),!redoHistory.empty());}
}
void PushUndo(){
 undoHistory.push_back(pages);if(undoHistory.size()>50)undoHistory.erase(undoHistory.begin());redoHistory.clear();
}
void Undo(){
 if(undoHistory.empty())return;redoHistory.push_back(pages);pages=std::move(undoHistory.back());undoHistory.pop_back();
 int keep=selected;if(keep>=(int)pages.size())keep=(int)pages.size()-1;Rebuild(keep);
}
void Redo(){
 if(redoHistory.empty())return;undoHistory.push_back(pages);pages=std::move(redoHistory.back());redoHistory.pop_back();
 int keep=selected;if(keep>=(int)pages.size())keep=(int)pages.size()-1;Rebuild(keep);
}
std::wstring SessionDirectory(){
 wchar_t base[MAX_PATH]={};if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,base)))return L"";
 std::wstring dir=base;dir+=L"\\ScanAndPdfArranger";CreateDirectoryW(dir.c_str(),nullptr);
 std::wstring assets=dir+L"\\assets";CreateDirectoryW(assets.c_str(),nullptr);return dir;
}
bool WriteExact(HANDLE h,const void* data,DWORD size){
 DWORD written=0;return WriteFile(h,data,size,&written,nullptr)&&written==size;
}
bool ReadExact(HANDLE h,void* data,DWORD size){
 DWORD read=0;return ReadFile(h,data,size,&read,nullptr)&&read==size;
}
bool SaveSession(){
 std::wstring dir=SessionDirectory();if(dir.empty())return false;
 if(pages.empty()){DeleteFileW((dir+L"\\session.dat").c_str());return true;}
 std::wstring assets=dir+L"\\assets";
 std::vector<std::wstring> stored;stored.reserve(pages.size());
 for(size_t i=0;i<pages.size();++i){
  const std::wstring& source=pages[i].path;std::wstring prefix=assets+L"\\";
  if(_wcsnicmp(source.c_str(),prefix.c_str(),prefix.size())==0){stored.push_back(source);continue;}
  const wchar_t* ext=PathFindExtensionW(source.c_str());if(!ext||!*ext)ext=L".jpg";
  unsigned long long hash=1469598103934665603ULL;
  for(wchar_t ch:source){hash^=(unsigned long long)ch;hash*=1099511628211ULL;}
  std::wostringstream key;key<<std::hex<<hash;
  std::wstring dest=assets+L"\\page_"+key.str()+ext;
  if(_wcsicmp(source.c_str(),dest.c_str())!=0&&!CopyFileW(source.c_str(),dest.c_str(),FALSE))return false;
  stored.push_back(dest);
 }
 std::wstring temp=dir+L"\\session.tmp",manifest=dir+L"\\session.dat";
 HANDLE h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);if(h==INVALID_HANDLE_VALUE)return false;
 const char magic[4]={'S','P','A','1'};DWORD count=(DWORD)stored.size(),active=selected>=0?(DWORD)selected:0;
 bool ok=WriteExact(h,magic,4)&&WriteExact(h,&count,sizeof(count))&&WriteExact(h,&active,sizeof(active));
 for(size_t i=0;ok&&i<stored.size();++i){
  DWORD pathChars=(DWORD)stored[i].size(),nameChars=(DWORD)pages[i].name.size();
  ok=WriteExact(h,&pathChars,sizeof(pathChars))&&WriteExact(h,stored[i].data(),pathChars*sizeof(wchar_t))&&
     WriteExact(h,&nameChars,sizeof(nameChars))&&WriteExact(h,pages[i].name.data(),nameChars*sizeof(wchar_t));
 }
 if(!CloseHandle(h))ok=false;
 if(!ok){DeleteFileW(temp.c_str());return false;}
 if(!MoveFileExW(temp.c_str(),manifest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){DeleteFileW(temp.c_str());return false;}
 for(size_t i=0;i<pages.size();++i){
  pages[i].path=stored[i];
  pages[i].thumbnailPath=stored[i];
  WIN32_FILE_ATTRIBUTE_DATA stamp{};
  if(GetFileAttributesExW(pages[i].path.c_str(),GetFileExInfoStandard,&stamp)){
   pages[i].thumbnailSize=((ULONGLONG)stamp.nFileSizeHigh<<32)|stamp.nFileSizeLow;
   pages[i].thumbnailWriteTime=stamp.ftLastWriteTime;
  }
 }
 return true;
}
void SaveScanProfile(){
 std::wstring dir=SessionDirectory();if(dir.empty())return;std::wstring file=dir+L"\\settings.ini";
 wchar_t value[32]={};_itow_s(scanIntent,value,10);WritePrivateProfileStringW(L"Scan",L"Intent",value,file.c_str());
 _itow_s(scanBias,value,10);WritePrivateProfileStringW(L"Scan",L"Bias",value,file.c_str());
}
void LoadScanProfile(){
 std::wstring dir=SessionDirectory();if(dir.empty())return;std::wstring file=dir+L"\\settings.ini";
 scanIntent=GetPrivateProfileIntW(L"Scan",L"Intent",0,file.c_str());
 scanBias=GetPrivateProfileIntW(L"Scan",L"Bias",131072,file.c_str());
}
void LoadOutputFolder(){
 std::wstring dir=SessionDirectory();if(dir.empty())return;std::wstring file=dir+L"\\settings.ini";
 wchar_t value[MAX_PATH]={};GetPrivateProfileStringW(L"Export",L"Folder",L"",value,MAX_PATH,file.c_str());
 if(GetFileAttributesW(value)!=INVALID_FILE_ATTRIBUTES)outputFolder=value;
}
void SaveOutputFolder(){
 std::wstring dir=SessionDirectory();if(dir.empty()||outputFolder.empty())return;std::wstring file=dir+L"\\settings.ini";
 WritePrivateProfileStringW(L"Export",L"Folder",outputFolder.c_str(),file.c_str());
}
int CALLBACK BrowseFolderCallback(HWND dialog,UINT message,LPARAM,LPARAM data){
 if(message==BFFM_INITIALIZED&&data)SendMessageW(dialog,BFFM_SETSELECTIONW,TRUE,data);
 return 0;
}
bool LoadSession(){
 std::wstring dir=SessionDirectory();if(dir.empty())return false;
 std::wstring manifest=dir+L"\\session.dat";
 HANDLE h=CreateFileW(manifest.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(h==INVALID_HANDLE_VALUE)return false;
 char magic[4]={};DWORD count=0,active=0;
 bool ok=ReadExact(h,magic,4)&&magic[0]=='S'&&magic[1]=='P'&&magic[2]=='A'&&magic[3]=='1'&&
  ReadExact(h,&count,sizeof(count))&&ReadExact(h,&active,sizeof(active))&&count<=10000;
 std::vector<Page> restored;
 for(DWORD i=0;ok&&i<count;++i){
  DWORD pathChars=0,nameChars=0;
  if(!ReadExact(h,&pathChars,sizeof(pathChars))||pathChars==0||pathChars>32768){ok=false;break;}
  std::wstring path(pathChars,L'\0');
  if(!ReadExact(h,&path[0],pathChars*sizeof(wchar_t))||!ReadExact(h,&nameChars,sizeof(nameChars))||nameChars>32768){ok=false;break;}
  std::wstring name(nameChars,L'\0');
  if(nameChars&&!ReadExact(h,&name[0],nameChars*sizeof(wchar_t))){ok=false;break;}
  if(GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES){Image im(path.c_str());if(im.GetLastStatus()==Ok)restored.push_back({path,name});}
 }
 CloseHandle(h);if(!ok||restored.empty())return false;
 pages=std::move(restored);int wanted=active<(DWORD)pages.size()?(int)active:0;Rebuild(wanted);return true;
}
void SelectOnly(int i){
 if(i<0||i>=(int)pages.size())return;
 ListView_SetItemState(listView,-1,0,LVIS_SELECTED|LVIS_FOCUSED);selected=i;
 ListView_SetItemState(listView,i,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
 if(preview)InvalidateRect(preview,nullptr,TRUE);Status();
}
void Select(int i){selected=(i>=0&&i<(int)pages.size())?i:-1;previewZoom=1.0f;previewPanX=previewPanY=0;if(selected>=0)ListView_SetItemState(listView,selected,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);if(preview)InvalidateRect(preview,nullptr,TRUE);Status();}
void Rebuild(int wanted){
 ListView_DeleteAllItems(listView);
 for(int i=0;i<(int)pages.size();++i){
  Page& page=pages[i];
  WIN32_FILE_ATTRIBUTE_DATA stamp{};
  if(!GetFileAttributesExW(page.path.c_str(),GetFileExInfoStandard,&stamp))continue;
  ULONGLONG fileSize=((ULONGLONG)stamp.nFileSizeHigh<<32)|stamp.nFileSizeLow;
  bool sameThumbnailSource=page.thumbnailIndex>=0&&_wcsicmp(page.thumbnailPath.c_str(),page.path.c_str())==0;
  bool thumbnailCurrent=sameThumbnailSource&&page.thumbnailSize==fileSize&&
   CompareFileTime(&page.thumbnailWriteTime,&stamp.ftLastWriteTime)==0;
  int ix=page.thumbnailIndex;
  if(!thumbnailCurrent){
   Bitmap src(page.path.c_str());if(src.GetLastStatus()!=Ok)continue;
   Bitmap thumb(112,142,PixelFormat32bppARGB);Graphics g(&thumb);g.Clear(Color(255,248,248,248));g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
   REAL scale=(std::min)((REAL)104/src.GetWidth(),(REAL)134/src.GetHeight());
   REAL w=src.GetWidth()*scale,h=src.GetHeight()*scale;
   g.DrawImage(&src,(112-w)/2,(142-h)/2,w,h);
   HBITMAP hb=nullptr;
   if(thumb.GetHBITMAP(Color(255,248,248,248),&hb)!=Ok||!hb)continue;
   if(sameThumbnailSource){
   if(!ImageList_Replace(images,ix,hb,nullptr))ix=ImageList_Add(images,hb,nullptr);
  }else ix=ImageList_Add(images,hb,nullptr);
  DeleteObject(hb);
   if(ix<0)continue;
   page.thumbnailIndex=ix;page.thumbnailPath=page.path;page.thumbnailSize=fileSize;page.thumbnailWriteTime=stamp.ftLastWriteTime;
  }
  LVITEMW it{};it.mask=LVIF_TEXT|LVIF_IMAGE;it.iItem=i;it.iImage=ix;it.pszText=const_cast<LPWSTR>(page.name.c_str());ListView_InsertItem(listView,&it);
 }
 Select(wanted);if(!SaveSession())SetWindowTextW(statusBar,L"Session autosave failed. Source files remain unchanged.");
}
unsigned __stdcall ImportWorker(void* parameter){
 ImportResult* result=(ImportResult*)parameter;
 const std::wstring assets=SessionDirectory()+L"\\assets";
 for(const auto& f:result->paths){
  const wchar_t* ext=PathFindExtensionW(f.c_str());
  if(ext&&_wcsicmp(ext,L".pdf")==0){
   std::vector<std::wstring> rendered;std::wstring error;
   if(PdfImport::RenderPdfToImages(f,assets,rendered,error)){
    std::wstring stem=BaseName(f);size_t dot=stem.find_last_of(L'.');if(dot!=std::wstring::npos)stem.resize(dot);
    for(size_t i=0;i<rendered.size();++i){
     std::wostringstream name;name<<stem<<L" - Page "<<std::setw(3)<<std::setfill(L'0')<<(i+1);
     result->accepted.push_back({rendered[i],name.str()});
    }
   }else result->failures.push_back(BaseName(f)+L": "+error);
  }else{
   Image im(f.c_str());
   if(im.GetLastStatus()==Ok)result->accepted.push_back({f,BaseName(f)});
   else result->failures.push_back(BaseName(f)+L": unsupported or unreadable file.");
  }
 }
 if(!PostMessageW(result->owner,WM_APP_IMPORT_DONE,0,(LPARAM)result))delete result;
 return 0;
}
void FinishImport(ImportResult* result){
 if(importThread){CloseHandle(importThread);importThread=nullptr;}
 importRunning=false;EnableWindow(GetDlgItem(wnd,ID_ADD),TRUE);
 if(!result->accepted.empty()){
  PushUndo();int before=(int)pages.size();pages.insert(pages.end(),result->accepted.begin(),result->accepted.end());Rebuild(before);
 }
 if(!result->failures.empty()){
  std::wstring message=L"Imported "+std::to_wstring(result->accepted.size())+L" page(s). Some files could not be imported:\n\n";
  for(size_t i=0;i<result->failures.size()&&i<5;++i)message+=L"- "+result->failures[i]+L"\n";
  if(result->failures.size()>5)message+=L"... and "+std::to_wstring(result->failures.size()-5)+L" more file(s).";
  MessageBoxW(wnd,message.c_str(),L"Import files",MB_OK|MB_ICONWARNING);
 }else if(result->accepted.empty()&&!result->paths.empty()){
  MessageBoxW(wnd,L"No supported PDF or image files could be imported.",L"Import files",MB_OK|MB_ICONINFORMATION);
 }else{
  SetWindowTextW(statusBar,L"Import complete.");
 }
 delete result;
 if(closeAfterImport){closeAfterImport=false;PostMessageW(wnd,WM_CLOSE,0,0);}
}
void AddFiles(const std::vector<std::wstring>& paths){
 if(paths.empty())return;
 if(importRunning){SetWindowTextW(statusBar,L"An import is already running.");return;}
 ImportResult* result=new(std::nothrow) ImportResult;
 if(!result){MessageBoxW(wnd,L"Not enough memory to start importing.",L"Import files",MB_OK|MB_ICONERROR);return;}
 result->owner=wnd;result->paths=paths;
 uintptr_t thread=_beginthreadex(nullptr,0,ImportWorker,result,0,nullptr);
 if(!thread){delete result;MessageBoxW(wnd,L"Could not start the import worker.",L"Import files",MB_OK|MB_ICONERROR);return;}
 importThread=(HANDLE)thread;importRunning=true;EnableWindow(GetDlgItem(wnd,ID_ADD),FALSE);
 SetWindowTextW(statusBar,L"Importing files in the background...");
}
void Add(){
 wchar_t b[32768]={};OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=wnd;
 o.lpstrFilter=L"Supported files (*.pdf;*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff)\0*.pdf;*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff\0PDF files (*.pdf)\0*.pdf\0Image files (*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff)\0*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff\0All files\0*.*\0";
 o.lpstrFile=b;o.nMaxFile=32768;o.lpstrTitle=L"Import files";o.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_ALLOWMULTISELECT|OFN_HIDEREADONLY;
 if(!GetOpenFileNameW(&o))return;
 std::wstring first=b;wchar_t* p=b+first.size()+1;std::vector<std::wstring> paths;
 if(!*p)paths.push_back(first);else while(*p){paths.push_back(first+L"\\"+p);p+=wcslen(p)+1;}
 AddFiles(paths);
}
std::vector<int> SelectedPageIndices(){
 std::vector<int> ids;for(int i=ListView_GetNextItem(listView,-1,LVNI_SELECTED);i>=0;i=ListView_GetNextItem(listView,i,LVNI_SELECTED))ids.push_back(i);
 return ids;
}
void Remove(){
 std::vector<int> ids=SelectedPageIndices();if(ids.empty())return;
 int first=ids.front();PushUndo();for(auto it=ids.rbegin();it!=ids.rend();++it)if(*it>=0&&*it<(int)pages.size())pages.erase(pages.begin()+*it);
 if(first>=(int)pages.size())first=(int)pages.size()-1;Rebuild(first);
}
void ClearAll(){
 if(pages.empty())return;
 if(MessageBoxW(wnd,L"Remove every page from the current workspace?",L"Clear all pages",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return;
 PushUndo();pages.clear();Rebuild(-1);
}
void Move(int d){if(selected<0)return;int n=selected+d;if(n<0||n>=(int)pages.size())return;PushUndo();std::swap(pages[selected],pages[n]);Rebuild(n);}

bool EncodeJpeg(const std::wstring& path,std::vector<BYTE>& data,REAL& widthPt,REAL& heightPt,ULONG quality){
 Image source(path.c_str());if(source.GetLastStatus()!=Ok||source.GetWidth()==0||source.GetHeight()==0)return false;
 REAL dx=source.GetHorizontalResolution(),dy=source.GetVerticalResolution();if(dx<10||dx>1200)dx=96;if(dy<10||dy>1200)dy=96;
 widthPt=source.GetWidth()*72.0f/dx;heightPt=source.GetHeight()*72.0f/dy;
 Bitmap rgb(source.GetWidth(),source.GetHeight(),PixelFormat24bppRGB);Graphics g(&rgb);g.Clear(Color(255,255,255));g.DrawImage(&source,0,0,source.GetWidth(),source.GetHeight());
 UINT count=0,size=0;GetImageEncodersSize(&count,&size);if(!size)return false;
 std::vector<BYTE> enc(size);ImageCodecInfo* codecs=(ImageCodecInfo*)enc.data();if(GetImageEncoders(count,size,codecs)!=Ok)return false;
 CLSID jpeg={};bool found=false;for(UINT i=0;i<count;++i)if(wcscmp(codecs[i].MimeType,L"image/jpeg")==0){jpeg=codecs[i].Clsid;found=true;break;}if(!found)return false;
 IStream* stream=nullptr;if(CreateStreamOnHGlobal(nullptr,TRUE,&stream)!=S_OK)return false;
 EncoderParameters params{};params.Count=1;params.Parameter[0].Guid=EncoderQuality;params.Parameter[0].Type=EncoderParameterValueTypeLong;params.Parameter[0].NumberOfValues=1;params.Parameter[0].Value=&quality;
 bool ok=rgb.Save(stream,&jpeg,&params)==Ok;
 STATSTG st{};if(ok&&stream->Stat(&st,STATFLAG_NONAME)==S_OK&&st.cbSize.QuadPart>0&&st.cbSize.QuadPart<0x7fffffff){
  data.resize((size_t)st.cbSize.QuadPart);LARGE_INTEGER zero{};stream->Seek(zero,STREAM_SEEK_SET,nullptr);ULONG got=0;ok=stream->Read(data.data(),(ULONG)data.size(),&got)==S_OK&&got==data.size();
 }else ok=false;
 stream->Release();return ok;
}
bool WritePdf(const std::wstring& filename,ULONG quality,const std::vector<Page>* sourcePages=nullptr){
 const std::vector<Page>& items=sourcePages?*sourcePages:pages;if(items.empty())return false;
 struct PdfPage{std::vector<BYTE> jpg;REAL pageW,pageH,drawX,drawY,drawW,drawH;UINT pixelW,pixelH;};std::vector<PdfPage> prepared;prepared.reserve(items.size());
 for(const auto& page:items){
   PdfPage p{};REAL sourceW=0,sourceH=0;
   if(!EncodeJpeg(page.path,p.jpg,sourceW,sourceH,quality))return false;
   Image dims(page.path.c_str());p.pixelW=dims.GetWidth();p.pixelH=dims.GetHeight();
   if(!p.pixelW||!p.pixelH)return false;
   const REAL a4PortraitW=595.276f,a4PortraitH=841.890f;
   if(p.pixelW>p.pixelH){p.pageW=a4PortraitH;p.pageH=a4PortraitW;}
   else{p.pageW=a4PortraitW;p.pageH=a4PortraitH;}
   REAL scale=(std::min)(p.pageW/(REAL)p.pixelW,p.pageH/(REAL)p.pixelH);
   p.drawW=p.pixelW*scale;p.drawH=p.pixelH*scale;
   p.drawX=(p.pageW-p.drawW)/2.0f;p.drawY=(p.pageH-p.drawH)/2.0f;
   prepared.push_back(std::move(p));
  }
 std::wstring tempPath=filename+L".tmp";std::ofstream out(tempPath,std::ios::binary|std::ios::trunc);if(!out)return false;
 std::vector<unsigned long long> offsets(3+prepared.size()*3,0);
 auto object=[&](int id,const std::string& body){offsets[id]=(unsigned long long)out.tellp();out<<id<<" 0 obj\n"<<body<<"\nendobj\n";};
 out<<"%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
 object(1,"<< /Type /Catalog /Pages 2 0 R >>");
 std::ostringstream kids;kids<<"<< /Type /Pages /Count "<<prepared.size()<<" /Kids [";
 for(size_t i=0;i<prepared.size();++i)kids<<(3+i*3)<<" 0 R ";
 kids<<"] >>";object(2,kids.str());
 for(size_t i=0;i<prepared.size();++i){
  int pageId=3+(int)i*3,imageId=pageId+1,contentId=pageId+2;const auto& p=prepared[i];
  std::ostringstream pageBody;pageBody<<"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 "<<std::fixed<<std::setprecision(3)<<p.pageW<<" "<<p.pageH<<"] /Resources << /XObject << /Im0 "<<imageId<<" 0 R >> >> /Contents "<<contentId<<" 0 R >>";
  object(pageId,pageBody.str());
  offsets[imageId]=(unsigned long long)out.tellp();
  out<<imageId<<" 0 obj\n<< /Type /XObject /Subtype /Image /Width "<<p.pixelW<<" /Height "<<p.pixelH<<" /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /DCTDecode /Length "<<p.jpg.size()<<" >>\nstream\n";
  out.write((const char*)p.jpg.data(),(std::streamsize)p.jpg.size());out<<"\nendstream\nendobj\n";
  std::ostringstream content;content<<std::fixed<<std::setprecision(3)<<"q\n"<<p.drawW<<" 0 0 "<<p.drawH<<" "<<p.drawX<<" "<<p.drawY<<" cm\n/Im0 Do\nQ\n";std::string stream=content.str();
  offsets[contentId]=(unsigned long long)out.tellp();out<<contentId<<" 0 obj\n<< /Length "<<stream.size()<<" >>\nstream\n"<<stream<<"endstream\nendobj\n";
 }
 unsigned long long xref=(unsigned long long)out.tellp();out<<"xref\n0 "<<offsets.size()<<"\n0000000000 65535 f \n";
 for(size_t i=1;i<offsets.size();++i)out<<std::setw(10)<<std::setfill('0')<<offsets[i]<<" 00000 n \n";
 out<<"trailer\n<< /Size "<<offsets.size()<<" /Root 1 0 R >>\nstartxref\n"<<xref<<"\n%%EOF\n";out.flush();bool ok=out.good();out.close();if(!ok){DeleteFileW(tempPath.c_str());return false;}if(!MoveFileExW(tempPath.c_str(),filename.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){DeleteFileW(tempPath.c_str());return false;}return true;
}

bool RotateSelected(bool clockwise){
 if(selected<0||selected>=(int)pages.size())return false;
 Bitmap source(pages[selected].path.c_str());if(source.GetLastStatus()!=Ok)return false;
 UINT beforeWidth=source.GetWidth(),beforeHeight=source.GetHeight();
 source.RotateFlip(clockwise?Rotate90FlipNone:Rotate270FlipNone);
 if(source.GetWidth()!=beforeHeight||source.GetHeight()!=beforeWidth)return false;
 wchar_t dir[MAX_PATH]={},name[MAX_PATH]={};GetTempPathW(MAX_PATH,dir);GetTempFileNameW(dir,L"SPA",0,name);
 std::wstring output=name;DeleteFileW(name);output+=L".jpg";
 UINT count=0,size=0;GetImageEncodersSize(&count,&size);if(!size)return false;
 std::vector<BYTE> buffer(size);ImageCodecInfo* codecs=(ImageCodecInfo*)buffer.data();
 if(GetImageEncoders(count,size,codecs)!=Ok){return false;}
 CLSID jpeg={};bool found=false;for(UINT i=0;i<count;++i)if(wcscmp(codecs[i].MimeType,L"image/jpeg")==0){jpeg=codecs[i].Clsid;found=true;break;}
 if(!found||source.Save(output.c_str(),&jpeg,nullptr)!=Ok){DeleteFileW(output.c_str());return false;}
 PushUndo();pages[selected].path=output;Rebuild(selected);return true;
}
void RotatePage(bool clockwise){
 if(selected<0)return;
 if(!RotateSelected(clockwise))MessageBoxW(wnd,L"Could not rotate the selected page.",L"Rotate page",MB_OK|MB_ICONERROR);
}


bool SaveJpeg(Bitmap& source,const std::wstring& output){
 UINT count=0,size=0;if(GetImageEncodersSize(&count,&size)!=Ok||!size)return false;
 std::vector<BYTE> buffer(size);ImageCodecInfo* codecs=(ImageCodecInfo*)buffer.data();if(GetImageEncoders(count,size,codecs)!=Ok)return false;
 CLSID jpeg={};bool found=false;for(UINT i=0;i<count;++i)if(wcscmp(codecs[i].MimeType,L"image/jpeg")==0){jpeg=codecs[i].Clsid;found=true;break;}
 return found&&source.Save(output.c_str(),&jpeg,nullptr)==Ok;
}
bool SavePng(Bitmap& source,const std::wstring& output){
 UINT count=0,size=0;if(GetImageEncodersSize(&count,&size)!=Ok||!size)return false;
 std::vector<BYTE> buffer(size);ImageCodecInfo* codecs=(ImageCodecInfo*)buffer.data();if(GetImageEncoders(count,size,codecs)!=Ok)return false;
 CLSID png={};bool found=false;for(UINT i=0;i<count;++i)if(wcscmp(codecs[i].MimeType,L"image/png")==0){png=codecs[i].Clsid;found=true;break;}
 return found&&source.Save(output.c_str(),&png,nullptr)==Ok;
}
std::wstring UniqueOutputPath(const std::wstring& folder,const std::wstring& stem,const wchar_t* ext){
 for(int n=1;n<10000;++n){
  std::wstring suffix=n==1?L"":L" ("+std::to_wstring(n)+L")";
  std::wstring path=folder+L"\\"+stem+suffix+ext;
  if(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES)return path;
 }
 return L"";
}
void ExportImages(){
 if(exportRunning||importRunning)return;
 if(pages.empty()){MessageBoxW(wnd,L"Add at least one page before saving images.",L"Save images",MB_OK|MB_ICONINFORMATION);return;}
 HMENU menu=CreatePopupMenu();if(!menu)return;
 AppendMenuW(menu,MF_STRING,1,L"JPEG images");
 AppendMenuW(menu,MF_STRING,2,L"PNG images");
 RECT r{};GetWindowRect(GetDlgItem(wnd,ID_SAVE_IMAGES),&r);
 int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,r.left,r.bottom,0,wnd,nullptr);DestroyMenu(menu);
 if(!choice)return;
 BROWSEINFOW bi{};bi.hwndOwner=wnd;bi.lpszTitle=L"Choose an output folder";bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
 if(!outputFolder.empty()){bi.lpfn=BrowseFolderCallback;bi.lParam=(LPARAM)outputFolder.c_str();}
 PIDLIST_ABSOLUTE pid=SHBrowseForFolderW(&bi);if(!pid)return;
 wchar_t folder[MAX_PATH]={};bool got=SHGetPathFromIDListW(pid,folder)!=FALSE;CoTaskMemFree(pid);if(!got)return;
 outputFolder=folder;SaveOutputFolder();
 std::vector<Page> exportPages;std::vector<int> ids=SelectedPageIndices();
 if(ids.empty())exportPages=pages;else for(int i:ids)if(i>=0&&i<(int)pages.size())exportPages.push_back(pages[i]);
 StartImageExport(exportPages,folder,choice);
}
bool EnsurePreviewBitmap(){
 if(selected<0||selected>=(int)pages.size()){
  delete previewBitmap;previewBitmap=nullptr;previewBitmapPath.clear();previewOriginalWidth=previewOriginalHeight=0;return false;
 }
 const std::wstring& path=pages[selected].path;WIN32_FILE_ATTRIBUTE_DATA stamp{};
 if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&stamp))return false;
 ULONGLONG size=((ULONGLONG)stamp.nFileSizeHigh<<32)|stamp.nFileSizeLow;
 if(previewBitmap&&_wcsicmp(previewBitmapPath.c_str(),path.c_str())==0&&previewFileSize==size&&
    CompareFileTime(&previewWriteTime,&stamp.ftLastWriteTime)==0)return true;
 Bitmap source(path.c_str());if(source.GetLastStatus()!=Ok)return false;
 UINT originalWidth=source.GetWidth(),originalHeight=source.GetHeight();
 if(!originalWidth||!originalHeight)return false;
 REAL factor=(std::min)(1.0f,2400.0f/(REAL)(std::max)(originalWidth,originalHeight));
 UINT cacheWidth=(UINT)(std::max)(1,(int)(originalWidth*factor));
 UINT cacheHeight=(UINT)(std::max)(1,(int)(originalHeight*factor));
 Bitmap* cached=new Bitmap(cacheWidth,cacheHeight,PixelFormat32bppARGB);
 if(cached->GetLastStatus()!=Ok){delete cached;return false;}
 Graphics graphics(cached);graphics.SetInterpolationMode(InterpolationModeHighQualityBicubic);
 if(graphics.DrawImage(&source,0,0,cacheWidth,cacheHeight)!=Ok){delete cached;return false;}
 delete previewBitmap;previewBitmap=cached;previewBitmapPath=path;
 previewOriginalWidth=originalWidth;previewOriginalHeight=originalHeight;
 previewFileSize=size;previewWriteTime=stamp.ftLastWriteTime;return true;
}
void PreviewImageBounds(RECT& rc,REAL& ox,REAL& oy,REAL& dw,REAL& dh,REAL& scale){
 GetClientRect(preview,&rc);if(!EnsurePreviewBitmap()){ox=oy=dw=dh=scale=0;return;}
 REAL aw=(REAL)(rc.right-rc.left-32),ah=(REAL)(rc.bottom-rc.top-32);
 scale=(std::min)(aw/(REAL)previewOriginalWidth,ah/(REAL)previewOriginalHeight)*previewZoom;
 dw=(REAL)previewOriginalWidth*scale;dh=(REAL)previewOriginalHeight*scale;
 ox=((REAL)(rc.right-rc.left)-dw)/2+previewPanX;oy=((REAL)(rc.bottom-rc.top)-dh)/2+previewPanY;
}
void SyncCropControlsFromRect(){if(!editorWnd||!preview||!cropHasSelection)return;RECT rc{};REAL ox=0,oy=0,dw=0,dh=0,scale=0;PreviewImageBounds(rc,ox,oy,dw,dh,scale);if(dw<=0||dh<=0)return;double v[4]={100.0*((double)cropRect.left-ox)/dw,100.0*(ox+dw-(double)cropRect.right)/dw,100.0*((double)cropRect.top-oy)/dh,100.0*(oy+dh-(double)cropRect.bottom)/dh};const int ids[]={ID_CROP_LEFT,ID_CROP_RIGHT,ID_CROP_TOP,ID_CROP_BOTTOM};cropSyncingControls=true;for(int i=0;i<4;++i){wchar_t t[24];swprintf_s(t,L"%.2f",v[i]);SetWindowTextW(GetDlgItem(editorWnd,ids[i]),t);}cropSyncingControls=false;}
void SyncCropRectFromControls(){if(cropSyncingControls||!cropMode||!preview)return;const int ids[]={ID_CROP_LEFT,ID_CROP_RIGHT,ID_CROP_TOP,ID_CROP_BOTTOM};double v[4]{};for(int i=0;i<4;++i){wchar_t t[32]{};GetWindowTextW(GetDlgItem(editorWnd,ids[i]),t,32);wchar_t* e=nullptr;v[i]=wcstod(t,&e);if(e==t||!_finite(v[i]))v[i]=0;v[i]=(std::max)(0.0,(std::min)(99.0,v[i]));}if(v[0]+v[1]>=99)v[1]=98-v[0];if(v[2]+v[3]>=99)v[3]=98-v[2];RECT rc{};REAL ox=0,oy=0,dw=0,dh=0,scale=0;PreviewImageBounds(rc,ox,oy,dw,dh,scale);if(dw<=0||dh<=0)return;cropRect.left=(LONG)(ox+dw*v[0]/100);cropRect.right=(LONG)(ox+dw*(1-v[1]/100));cropRect.top=(LONG)(oy+dh*v[2]/100);cropRect.bottom=(LONG)(oy+dh*(1-v[3]/100));cropHasSelection=(cropRect.right-cropRect.left>=8&&cropRect.bottom-cropRect.top>=8);InvalidateRect(preview,nullptr,FALSE);}
bool ApplyCrop(RECT r){if(selected<0||selected>=(int)pages.size())return false;RECT rc{};REAL ox=0,oy=0,dw=0,dh=0,scale=0;PreviewImageBounds(rc,ox,oy,dw,dh,scale);if(scale<=0)return false;double l=(r.left-ox)/dw,t=(r.top-oy)/dh,rr=(r.right-ox)/dw,bb=(r.bottom-oy)/dh;l=(std::max)(0.0,(std::min)(1.0,l));t=(std::max)(0.0,(std::min)(1.0,t));rr=(std::max)(0.0,(std::min)(1.0,rr));bb=(std::max)(0.0,(std::min)(1.0,bb));if(rr-l<.01||bb-t<.01)return false;std::vector<int> targets;if(IsDlgButtonChecked(editorWnd,ID_CROP_ALL)==BST_CHECKED)for(int i=ListView_GetNextItem(listView,-1,LVNI_SELECTED);i>=0;i=ListView_GetNextItem(listView,i,LVNI_SELECTED))if(i<(int)pages.size())targets.push_back(i);if(targets.empty())targets.push_back(selected);std::vector<std::pair<int,std::wstring>> outputs;for(int index:targets){Bitmap src(pages[index].path.c_str());if(src.GetLastStatus()!=Ok)goto crop_fail;UINT sw=src.GetWidth(),sh=src.GetHeight(),x1=(UINT)(l*sw),y1=(UINT)(t*sh),x2=(UINT)(rr*sw),y2=(UINT)(bb*sh);x1=(std::min)(x1,sw);y1=(std::min)(y1,sh);x2=(std::min)(x2,sw);y2=(std::min)(y2,sh);if(x2<=x1||y2<=y1||x2-x1<8||y2-y1<8)goto crop_fail;Bitmap* cut=src.Clone((INT)x1,(INT)y1,(INT)(x2-x1),(INT)(y2-y1),PixelFormat32bppARGB);if(!cut||cut->GetLastStatus()!=Ok){delete cut;goto crop_fail;}wchar_t d[MAX_PATH]{},n[MAX_PATH]{};GetTempPathW(MAX_PATH,d);GetTempFileNameW(d,L"DSE",0,n);std::wstring out=n;DeleteFileW(n);out+=L".jpg";bool ok=SaveJpeg(*cut,out);delete cut;if(!ok){DeleteFileW(out.c_str());goto crop_fail;}outputs.push_back({index,out});}PushUndo();for(const auto& p:outputs)pages[p.first].path=p.second;cropMode=false;draggingCrop=false;cropHasSelection=false;SetWindowTextW(GetDlgItem(editorWnd,ID_CROP),L"Crop");Rebuild(selected);return true;crop_fail:for(const auto& p:outputs)DeleteFileW(p.second.c_str());return false;}
int CropRulerHandleAt(int x,int y){if(!cropHasSelection)return CROP_NONE;RECT rc{};REAL ox=0,oy=0,dw=0,dh=0,scale=0;PreviewImageBounds(rc,ox,oy,dw,dh,scale);if(scale<=0)return CROP_NONE;if(y>=oy-18&&y<=oy+3){if(abs(x-cropRect.left)<=9)return CROP_LEFT;if(abs(x-cropRect.right)<=9)return CROP_RIGHT;}if(x>=ox-18&&x<=ox+3){if(abs(y-cropRect.top)<=9)return CROP_TOP;if(abs(y-cropRect.bottom)<=9)return CROP_BOTTOM;}return CROP_NONE;}
int CropHandleAt(int x,int y){
 const int t=12;
 if(abs(x-cropRect.left)<=t&&abs(y-cropRect.top)<=t)return CROP_LEFT|CROP_TOP;
 if(abs(x-cropRect.right)<=t&&abs(y-cropRect.top)<=t)return CROP_RIGHT|CROP_TOP;
 if(abs(x-cropRect.left)<=t&&abs(y-cropRect.bottom)<=t)return CROP_LEFT|CROP_BOTTOM;
 if(abs(x-cropRect.right)<=t&&abs(y-cropRect.bottom)<=t)return CROP_RIGHT|CROP_BOTTOM;
 if(x>cropRect.left+t&&x<cropRect.right-t&&y>cropRect.top+t&&y<cropRect.bottom-t)return CROP_MOVE;
 return CROP_NONE;
}
LPCWSTR CropCursorName(int hit){
 if(hit==CROP_MOVE)return IDC_SIZEALL;
 if((hit&CROP_LEFT||hit&CROP_RIGHT)&&(hit&CROP_TOP||hit&CROP_BOTTOM))
  return ((hit&CROP_LEFT)==(hit&CROP_TOP))?IDC_SIZENWSE:IDC_SIZENESW;
 if(hit&(CROP_LEFT|CROP_RIGHT))return IDC_SIZEWE;
 if(hit&(CROP_TOP|CROP_BOTTOM))return IDC_SIZENS;
 return IDC_ARROW;
}
void BeginCrop(){
 if(selected<0){MessageBoxW(editorWnd,L"Select a page first.",L"Crop",MB_OK|MB_ICONINFORMATION);return;}
 if(cropMode){
  if(!cropHasSelection){MessageBoxW(editorWnd,L"Drag on the page to create a crop area first.",L"Crop",MB_OK|MB_ICONINFORMATION);return;}
  if(!ApplyCrop(cropRect))MessageBoxW(editorWnd,L"Crop failed or the selected area is too small.",L"Crop",MB_OK|MB_ICONWARNING);
  else Status();
  return;
 }
 RECT rc{};REAL ox=0,oy=0,dw=0,dh=0,scale=0;PreviewImageBounds(rc,ox,oy,dw,dh,scale);if(scale<=0)return;
 cropHasSelection=false;cropMode=true;draggingCrop=false;cropPending=false;cropCreatingSelection=false;
 SetWindowTextW(statusBar,L"Drag anywhere on the page to create a crop area. Drag inside it to move, or outside it to draw a new area. Press Enter to apply or Esc to reset.");
 SetWindowTextW(GetDlgItem(editorWnd,ID_CROP),L"Apply Crop");SetFocus(preview);InvalidateRect(preview,nullptr,FALSE);
}
LRESULT CALLBACK PreviewProc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_PAINT){
  PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);RECT rc{};GetClientRect(h,&rc);
  HDC mem=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,rc.right,rc.bottom);HGDIOBJ old=SelectObject(mem,bmp);
  DrawPreview(h,mem);BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY);
  SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);EndPaint(h,&ps);return 0;
 }
 if(m==WM_RBUTTONDOWN&&!cropMode){
  SetFocus(h);previewPanning=true;previewPanStart.x=GET_X_LPARAM(l);previewPanStart.y=GET_Y_LPARAM(l);
  previewPanOriginX=previewPanX;previewPanOriginY=previewPanY;SetCapture(h);return 0;
 }
 if(m==WM_RBUTTONUP&&previewPanning){
  previewPanning=false;if(GetCapture()==h)ReleaseCapture();return 0;
 }
 if(m==WM_MOUSEMOVE&&previewPanning){
  previewPanX=previewPanOriginX+(REAL)(GET_X_LPARAM(l)-previewPanStart.x);
  previewPanY=previewPanOriginY+(REAL)(GET_Y_LPARAM(l)-previewPanStart.y);
  InvalidateRect(h,nullptr,FALSE);return 0;
 }
 if(m==WM_MOUSEWHEEL&&!cropMode){
  if(!(GET_KEYSTATE_WPARAM(w)&MK_CONTROL)){NavigateEditor(GET_WHEEL_DELTA_WPARAM(w)>0?-1:1);return 0;}
  RECT rc{};REAL ox=0,oy=0,dw=0,dh=0,scale=0;PreviewImageBounds(rc,ox,oy,dw,dh,scale);
  if(dw>0&&dh>0){
   POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&p);
   REAL fx=((REAL)p.x-ox)/dw,fy=((REAL)p.y-oy)/dh;
   REAL factor=GET_WHEEL_DELTA_WPARAM(w)>0?1.15f:(1.0f/1.15f);
   REAL next=(std::max)(0.25f,(std::min)(5.0f,previewZoom*factor));
   REAL ratio=next/previewZoom,newW=dw*ratio,newH=dh*ratio;
   previewPanX=(REAL)p.x-fx*newW-((REAL)(rc.right-rc.left)-newW)/2;
   previewPanY=(REAL)p.y-fy*newH-((REAL)(rc.bottom-rc.top)-newH)/2;
   previewZoom=next;InvalidateRect(h,nullptr,FALSE);
  }return 0;
 }
 if(m==WM_LBUTTONDBLCLK&&!cropMode){previewZoom=1.0f;previewPanX=previewPanY=0;InvalidateRect(h,nullptr,FALSE);return 0;}
 if(m==WM_CAPTURECHANGED){
  if(previewPanning)previewPanning=false;
  if(draggingCrop||cropPending){draggingCrop=false;cropPending=false;cropDragHandle=CROP_NONE;InvalidateRect(h,nullptr,FALSE);}
 }
 if(!cropMode&&m==WM_KEYDOWN&&(w==VK_LEFT||w==VK_RIGHT)){NavigateEditor(w==VK_LEFT?-1:1);return 0;}
 if(!cropMode&&m==WM_KEYDOWN&&(w==VK_HOME||w==VK_NUMPAD0)){previewZoom=1.0f;previewPanX=previewPanY=0;InvalidateRect(h,nullptr,FALSE);return 0;}
 if(cropMode&&m==WM_KEYDOWN&&w==VK_ESCAPE){
  if(GetCapture()==h)ReleaseCapture();draggingCrop=false;cropPending=false;cropCreatingSelection=false;cropDragHandle=CROP_NONE;cropHasSelection=false;
  SetWindowTextW(statusBar,L"Crop selection reset. Drag to create a new area.");InvalidateRect(h,nullptr,FALSE);return 0;
 }
 if(cropMode&&m==WM_KEYDOWN&&w==VK_RETURN){if(cropHasSelection){if(!ApplyCrop(cropRect))MessageBoxW(editorWnd,L"Crop failed or the selected area is too small.",L"Crop",MB_OK|MB_ICONWARNING);}return 0;}
 if(cropMode&&m==WM_SETCURSOR){
  POINT p{};GetCursorPos(&p);ScreenToClient(h,&p);
  LPCWSTR cursor=IDC_CROSS;
  if(draggingCrop)cursor=cropCreatingSelection?IDC_CROSS:(cropDragHandle==CROP_MOVE?IDC_SIZEALL:CropCursorName(cropDragHandle));
  else if(cropHasSelection){int hit=CropHandleAt(p.x,p.y);if(hit)cursor=CropCursorName(hit);}
  SetCursor(LoadCursorW(nullptr,cursor));return TRUE;
 }
 if(cropMode&&m==WM_LBUTTONDOWN){
  int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);RECT bounds{};REAL ox=0,oy=0,dw=0,dh=0,scale=0;PreviewImageBounds(bounds,ox,oy,dw,dh,scale);int rulerHit=CropRulerHandleAt(x,y);
  if(scale>0&&((x>=ox&&x<=ox+dw&&y>=oy&&y<=oy+dh)||rulerHit!=CROP_NONE)){
   int hit=rulerHit!=CROP_NONE?rulerHit:(cropHasSelection?CropHandleAt(x,y):CROP_NONE);cropCreatingSelection=(hit==CROP_NONE);
   cropDragHandle=cropCreatingSelection?CROP_NONE:hit;cropStartX=x;cropStartY=y;cropStartRect=cropRect;
   cropPending=true;draggingCrop=false;SetFocus(h);SetCapture(h);
  }return 0;
 }
 if(cropMode&&m==WM_MOUSEMOVE){
  int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
  if(cropPending&&!draggingCrop){
   if(abs(x-cropStartX)>=3||abs(y-cropStartY)>=3){draggingCrop=true;if(cropCreatingSelection){cropRect.left=cropStartX;cropRect.top=cropStartY;cropRect.right=x;cropRect.bottom=y;cropHasSelection=true;}}
  }
  if(draggingCrop){
   RECT rc{};REAL ox=0,oy=0,dw=0,dh=0,scale=0;PreviewImageBounds(rc,ox,oy,dw,dh,scale);
   LONG minX=(LONG)ox,minY=(LONG)oy,maxX=(LONG)(ox+dw),maxY=(LONG)(oy+dh);
   if(cropCreatingSelection){cropRect.left=(std::min)(cropStartX,(LONG)x);cropRect.right=(std::max)(cropStartX,(LONG)x);cropRect.top=(std::min)(cropStartY,(LONG)y);cropRect.bottom=(std::max)(cropStartY,(LONG)y);}
   else if(cropDragHandle&CROP_MOVE){
    LONG width=cropStartRect.right-cropStartRect.left,height=cropStartRect.bottom-cropStartRect.top;
    LONG left=cropStartRect.left+(LONG)x-cropStartX,top=cropStartRect.top+(LONG)y-cropStartY;
    left=(std::max)(minX,(std::min)(left,maxX-width));top=(std::max)(minY,(std::min)(top,maxY-height));
    cropRect.left=left;cropRect.right=left+width;cropRect.top=top;cropRect.bottom=top+height;
   }else{
    if(cropDragHandle&CROP_LEFT)cropRect.left=(std::max)(minX,(std::min)((LONG)x,cropRect.right-12));
    if(cropDragHandle&CROP_RIGHT)cropRect.right=(std::min)(maxX,(std::max)((LONG)x,cropRect.left+12));
    if(cropDragHandle&CROP_TOP)cropRect.top=(std::max)(minY,(std::min)((LONG)y,cropRect.bottom-12));
    if(cropDragHandle&CROP_BOTTOM)cropRect.bottom=(std::min)(maxY,(std::max)((LONG)y,cropRect.top+12));
   }
   InvalidateRect(h,nullptr,FALSE);
  }else if(cropHasSelection){int hit=CropRulerHandleAt(x,y);if(!hit)hit=CropHandleAt(x,y);SetCursor(LoadCursorW(nullptr,hit?CropCursorName(hit):IDC_CROSS));}else SetCursor(LoadCursorW(nullptr,IDC_CROSS));
  return 0;
 }
 if(cropMode&&m==WM_LBUTTONUP&&(draggingCrop||cropPending)){
  if(GetCapture()==h)ReleaseCapture();draggingCrop=false;cropPending=false;cropDragHandle=CROP_NONE;cropCreatingSelection=false;
  if(cropHasSelection&&(cropRect.right-cropRect.left<8||cropRect.bottom-cropRect.top<8))cropHasSelection=false;
  SyncCropControlsFromRect();InvalidateRect(h,nullptr,FALSE);return 0;
 }
 return CallWindowProcW(oldPreviewProc,h,m,w,l);
}


LRESULT CALLBACK ListViewProc(HWND h,UINT m,WPARAM w,LPARAM l){
 LRESULT result=CallWindowProcW(oldListProc,h,m,w,l);
 if(m==WM_PAINT&&pageDragging&&pageDropTarget>=0){
  HDC dc=GetDC(h);
  if(dc){
   HPEN pen=CreatePen(PS_SOLID,3,RGB(37,99,235));
   HGDIOBJ previous=SelectObject(dc,pen);
   RECT item{};int count=ListView_GetItemCount(h);int x=-1,top=4,bottom=0;
   if(pageDropTarget<count&&ListView_GetItemRect(h,pageDropTarget,&item,LVIR_BOUNDS)){
    x=item.left-3;top=(std::max<LONG>)(2,item.top-3);bottom=item.bottom+3;
   }else if(count>0&&ListView_GetItemRect(h,count-1,&item,LVIR_BOUNDS)){
    x=item.right+3;top=(std::max<LONG>)(2,item.top-3);bottom=item.bottom+3;
   }
   RECT client{};GetClientRect(h,&client);
   if(x>=0){if(x>=client.right)x=client.right-3;MoveToEx(dc,x,top,nullptr);LineTo(dc,x,bottom);MoveToEx(dc,x-4,top,nullptr);LineTo(dc,x+4,top);MoveToEx(dc,x-4,bottom,nullptr);LineTo(dc,x+4,bottom);}
   SelectObject(dc,previous);DeleteObject(pen);ReleaseDC(h,dc);
  }
 }
 return result;
}

unsigned __stdcall ExportWorker(void* parameter){
 ExportResult* result=(ExportResult*)parameter;
 try{
  if(result->images){
   for(const auto& page:result->pages){
    std::wstring stem=page.name;size_t dot=stem.find_last_of(L'.');if(dot!=std::wstring::npos)stem.resize(dot);if(stem.empty())stem=L"Page";
    const wchar_t* ext=result->imageFormat==1?L".jpg":L".png";
    std::wstring path=UniqueOutputPath(result->folder,stem,ext);
    if(path.empty()){++result->failed;continue;}
    Bitmap source(page.path.c_str());
    if(source.GetLastStatus()!=Ok){++result->failed;continue;}
    bool ok=result->imageFormat==1?SaveJpeg(source,path):SavePng(source,path);
    if(ok)++result->saved;else{++result->failed;DeleteFileW(path.c_str());}
   }
  }else if(result->separate){
   for(const auto& page:result->pages){
    std::wstring stem=page.name;size_t dot=stem.find_last_of(L'.');if(dot!=std::wstring::npos)stem.resize(dot);if(stem.empty())stem=L"Page";
    std::wstring path=UniqueOutputPath(result->folder,stem,L".pdf");std::vector<Page> onePage{page};
    if(path.empty()||!WritePdf(path,result->quality,&onePage)){++result->failed;if(!path.empty())DeleteFileW(path.c_str());}else ++result->saved;
   }
  }else result->success=WritePdf(result->outputPath,result->quality,&result->pages);
 }catch(...){result->success=false;if(result->separate||result->images)result->failed=(int)result->pages.size()-result->saved;}
 if(!PostMessageW(result->owner,WM_APP_EXPORT_DONE,0,(LPARAM)result))delete result;
 return 0;
}
void SetExportBusy(bool busy){
 const int ids[]={ID_UNDO,ID_REDO,ID_ADD,ID_REMOVE,ID_UP,ID_DOWN,ID_EXPORT,ID_SCAN,ID_ROTATE_LEFT,ID_ROTATE_RIGHT,ID_SAVE_IMAGES,ID_CROP,ID_CLEAR};
 for(int id:ids)EnableWindow(GetDlgItem(wnd,id),!busy);
 EnableWindow(listView,!busy);EnableWindow(preview,!busy);
}
void FinishExport(ExportResult* result){
 if(exportThread){CloseHandle(exportThread);exportThread=nullptr;}
 exportRunning=false;SetExportBusy(false);
 if(result->images||result->separate){
  wchar_t message[180];swprintf_s(message,L"Saved %d file(s). %d failed.",result->saved,result->failed);
  MessageBoxW(wnd,message,result->images?L"Save images":L"Export separate PDFs",MB_OK|(result->failed?MB_ICONWARNING:MB_ICONINFORMATION));
 }else if(result->success)MessageBoxW(wnd,L"PDF exported successfully.",L"Export PDF",MB_OK|MB_ICONINFORMATION);
 else MessageBoxW(wnd,L"PDF export failed. Check that all source images are accessible and try again.",L"Export PDF",MB_OK|MB_ICONERROR);
 delete result;Status();
 if(closeAfterExport){closeAfterExport=false;PostMessageW(wnd,WM_CLOSE,0,0);}
}
void StartPdfExport(const std::vector<Page>& selectedPages,const std::wstring& path,const std::wstring& folder,ULONG quality,bool separate){
 if(importRunning||exportRunning)return;
 ExportResult* result=new(std::nothrow) ExportResult;
 if(!result){MessageBoxW(wnd,L"Not enough memory to start PDF export.",L"Export PDF",MB_OK|MB_ICONERROR);return;}
 result->owner=wnd;result->pages=selectedPages;result->outputPath=path;result->folder=folder;result->quality=quality;result->separate=separate;
 uintptr_t thread=_beginthreadex(nullptr,0,ExportWorker,result,0,nullptr);
 if(!thread){delete result;MessageBoxW(wnd,L"Could not start the PDF export worker.",L"Export PDF",MB_OK|MB_ICONERROR);return;}
 exportThread=(HANDLE)thread;exportRunning=true;SetExportBusy(true);SetWindowTextW(statusBar,L"Exporting PDF in the background...");
}
void StartImageExport(const std::vector<Page>& selectedPages,const std::wstring& folder,int format){
 if(importRunning||exportRunning)return;
 ExportResult* result=new(std::nothrow) ExportResult;
 if(!result){MessageBoxW(wnd,L"Not enough memory to start image export.",L"Save images",MB_OK|MB_ICONERROR);return;}
 result->owner=wnd;result->pages=selectedPages;result->folder=folder;result->imageFormat=format;result->images=true;
 uintptr_t thread=_beginthreadex(nullptr,0,ExportWorker,result,0,nullptr);
 if(!thread){delete result;MessageBoxW(wnd,L"Could not start the image export worker.",L"Save images",MB_OK|MB_ICONERROR);return;}
 exportThread=(HANDLE)thread;exportRunning=true;SetExportBusy(true);SetWindowTextW(statusBar,L"Saving images in the background...");
}

void ExportPdf(){
 if(exportRunning||importRunning)return;
 if(pages.empty()){MessageBoxW(wnd,L"Add at least one image before exporting.",L"Export PDF",MB_OK|MB_ICONINFORMATION);return;}
 std::vector<Page> exportPages;std::vector<int> ids=SelectedPageIndices();
 if(ids.empty())exportPages=pages;else for(int i:ids)if(i>=0&&i<(int)pages.size())exportPages.push_back(pages[i]);
 HMENU menu=CreatePopupMenu();if(!menu)return;
 AppendMenuW(menu,MF_STRING,1,L"Merged PDF - High quality (90)");AppendMenuW(menu,MF_STRING,2,L"Merged PDF - Balanced (80)");AppendMenuW(menu,MF_STRING,3,L"Merged PDF - Smaller (65)");
 AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,4,L"Separate PDFs - High quality (90)");AppendMenuW(menu,MF_STRING,5,L"Separate PDFs - Balanced (80)");AppendMenuW(menu,MF_STRING,6,L"Separate PDFs - Smaller (65)");
 RECT r{};GetWindowRect(GetDlgItem(wnd,ID_EXPORT),&r);int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,r.left,r.bottom,0,wnd,nullptr);DestroyMenu(menu);
 if(!choice)return;ULONG quality=((choice-1)%3)==0?90:((choice-1)%3)==1?80:65;
 if(choice>=4){
  BROWSEINFOW bi{};bi.hwndOwner=wnd;bi.lpszTitle=L"Choose a folder for separate PDFs";bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
  if(!outputFolder.empty()){bi.lpfn=BrowseFolderCallback;bi.lParam=(LPARAM)outputFolder.c_str();}
  PIDLIST_ABSOLUTE pid=SHBrowseForFolderW(&bi);if(!pid)return;
  wchar_t folder[MAX_PATH]={};bool got=SHGetPathFromIDListW(pid,folder)!=FALSE;CoTaskMemFree(pid);if(!got)return;
  outputFolder=folder;SaveOutputFolder();StartPdfExport(exportPages,L"",outputFolder,quality,true);return;
 }
 wchar_t file[MAX_PATH]=L"ScannedDocument.pdf";OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=wnd;o.lpstrFilter=L"PDF files (*.pdf)\\0*.pdf\\0All files (*.*)\\0*.*\\0";o.lpstrFile=file;o.nMaxFile=MAX_PATH;o.lpstrDefExt=L"pdf";o.lpstrTitle=L"Export PDF";o.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
 if(!outputFolder.empty()&&GetFileAttributesW(outputFolder.c_str())!=INVALID_FILE_ATTRIBUTES)o.lpstrInitialDir=outputFolder.c_str();
 if(!GetSaveFileNameW(&o))return;
 wchar_t exportDir[MAX_PATH];wcscpy_s(exportDir,file);PathRemoveFileSpecW(exportDir);outputFolder=exportDir;SaveOutputFolder();StartPdfExport(exportPages,file,outputFolder,quality,false);
}


HRESULT GetDispId(IDispatch* d,const wchar_t* name,DISPID* id){LPOLESTR n=const_cast<LPOLESTR>(name);return d->GetIDsOfNames(IID_NULL,&n,1,LOCALE_USER_DEFAULT,id);}
bool InvokeDispatch(IDispatch* d,const wchar_t* name,WORD flags,VARIANT* result,VARIANT* args=nullptr,int count=0){
 DISPID id;if(FAILED(GetDispId(d,name,&id)))return false;DISPPARAMS dp{};dp.rgvarg=args;dp.cArgs=count;EXCEPINFO ex{};UINT err=0;
 HRESULT hr=d->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,flags,&dp,result,&ex,&err);if(ex.bstrDescription)SysFreeString(ex.bstrDescription);return SUCCEEDED(hr);
}
bool GetDispatchProperty(IDispatch* object,const wchar_t* name,VARIANT* value){
 VariantInit(value);return InvokeDispatch(object,name,DISPATCH_PROPERTYGET,value);
}
bool GetIndexedDispatch(IDispatch* collection,const wchar_t* member,VARIANT& index,IDispatch** value){
 VARIANT result;VariantInit(&result);bool ok=InvokeDispatch(collection,member,DISPATCH_PROPERTYGET,&result,&index,1);
 if(ok&&result.vt==VT_DISPATCH&&result.pdispVal){*value=result.pdispVal;result.vt=VT_EMPTY;result.pdispVal=nullptr;}else ok=false;
 VariantClear(&result);return ok;
}
bool SetDispatchValue(IDispatch* object,const wchar_t* name,VARIANT* value){
 DISPID id,putId=DISPID_PROPERTYPUT;if(FAILED(GetDispId(object,name,&id)))return false;
 DISPPARAMS dp{};dp.rgvarg=value;dp.cArgs=1;dp.rgdispidNamedArgs=&putId;dp.cNamedArgs=1;EXCEPINFO ex{};UINT err=0;
 HRESULT hr=object->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_PROPERTYPUT,&dp,nullptr,&ex,&err);
 if(ex.bstrDescription)SysFreeString(ex.bstrDescription);return SUCCEEDED(hr);
}
bool SetWiaProperty(IDispatch* item,const wchar_t* propertyName,LONG value){
 VARIANT properties;VariantInit(&properties);if(!GetDispatchProperty(item,L"Properties",&properties)||properties.vt!=VT_DISPATCH||!properties.pdispVal){VariantClear(&properties);return false;}
 VARIANT key;VariantInit(&key);key.vt=VT_BSTR;key.bstrVal=SysAllocString(propertyName);
 IDispatch* property=nullptr;bool ok=GetIndexedDispatch(properties.pdispVal,L"Item",key,&property);VariantClear(&key);
 if(ok&&property){VARIANT v;VariantInit(&v);v.vt=VT_I4;v.lVal=value;ok=SetDispatchValue(property,L"Value",&v);property->Release();}
 properties.pdispVal->Release();VariantClear(&properties);return ok;
}
bool ScanFromWia(){
 CLSID clsid;HRESULT hr=CLSIDFromProgID(L"WIA.CommonDialog",&clsid);
 if(FAILED(hr)){MessageBoxW(wnd,L"Windows Image Acquisition is not available on this computer.",L"Scan",MB_OK|MB_ICONWARNING);return false;}
 IDispatch* dialog=nullptr;hr=CoCreateInstance(clsid,nullptr,CLSCTX_LOCAL_SERVER|CLSCTX_INPROC_SERVER,IID_IDispatch,(void**)&dialog);
 if(FAILED(hr)||!dialog){MessageBoxW(wnd,L"Could not start the Windows scanner service. Check that a scanner driver is installed.",L"Scan",MB_OK|MB_ICONWARNING);return false;}
 VARIANT args[7];for(auto& v:args)VariantInit(&v);
 args[6].vt=VT_I4;args[6].lVal=1; // Scanner device
 args[5].vt=VT_I4;args[5].lVal=scanIntent; // Color, grayscale, text, or driver default
 args[4].vt=VT_I4;args[4].lVal=scanBias; // WIA image bias preset
 args[3].vt=VT_BSTR;args[3].bstrVal=SysAllocString(L"{B96B3CAE-0728-11D3-9D7B-0000F81EF32E}"); // JPEG
 args[2].vt=VT_BOOL;args[2].boolVal=VARIANT_FALSE;
 args[1].vt=VT_BOOL;args[1].boolVal=VARIANT_TRUE;
 args[0].vt=VT_BOOL;args[0].boolVal=VARIANT_TRUE;
 VARIANT result;VariantInit(&result);
 bool invoked=InvokeDispatch(dialog,L"ShowAcquireImage",DISPATCH_METHOD,&result,args,7);
 for(auto& v:args)VariantClear(&v);dialog->Release();
 if(!invoked||result.vt!=VT_DISPATCH||!result.pdispVal){VariantClear(&result);return false;}
 wchar_t tempDir[MAX_PATH]={},tempName[MAX_PATH]={};GetTempPathW(MAX_PATH,tempDir);GetTempFileNameW(tempDir,L"SPA",0,tempName);
 std::wstring output=tempName;DeleteFileW(tempName);output+=L".jpg";
 VARIANT saveArg;VariantInit(&saveArg);saveArg.vt=VT_BSTR;saveArg.bstrVal=SysAllocString(output.c_str());
 bool saved=InvokeDispatch(result.pdispVal,L"SaveFile",DISPATCH_METHOD,nullptr,&saveArg,1);
 VariantClear(&saveArg);VariantClear(&result);
 if(!saved||GetFileAttributesW(output.c_str())==INVALID_FILE_ATTRIBUTES){DeleteFileW(output.c_str());MessageBoxW(wnd,L"The scanner did not return an image.",L"Scan",MB_OK|MB_ICONWARNING);return false;}
 PushUndo();pages.push_back({output,BaseName(output)});Rebuild((int)pages.size()-1);return true;
}
void ShowScanMenu(){
 HMENU menu=CreatePopupMenu();if(!menu)return;
 AppendMenuW(menu,MF_STRING,1,L"Color - maximize quality");
 AppendMenuW(menu,MF_STRING,2,L"Grayscale - maximize quality");
 AppendMenuW(menu,MF_STRING,3,L"Text - minimize file size");
 AppendMenuW(menu,MF_STRING,4,L"Driver default");
 RECT r{};GetWindowRect(GetDlgItem(wnd,ID_SCAN),&r);
 int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,r.left,r.bottom,0,wnd,nullptr);DestroyMenu(menu);
 if(!choice)return;
 if(choice==1){scanIntent=1;scanBias=131072;}
 else if(choice==2){scanIntent=2;scanBias=131072;}
 else if(choice==3){scanIntent=4;scanBias=65536;}
 else{scanIntent=0;scanBias=131072;}
 SaveScanProfile();ScanFromWia();
}

void DrawPreview(HWND h,HDC dc){
 RECT rc{};GetClientRect(h,&rc);Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.Clear(Color(255,238,240,243));
 if(selected<0||selected>=(int)pages.size()){SolidBrush br(Color(255,100,105,112));Font f(L"Segoe UI",11);RectF r(0,0,(REAL)(rc.right-rc.left),(REAL)(rc.bottom-rc.top));StringFormat sf;sf.SetAlignment(StringAlignmentCenter);sf.SetLineAlignment(StringAlignmentCenter);g.DrawString(L"Select a page to preview",-1,&f,r,&sf,&br);return;}
 if(!EnsurePreviewBitmap())return;
 REAL aw=(REAL)(rc.right-rc.left-32),ah=(REAL)(rc.bottom-rc.top-32);
 REAL scale=(std::min)(aw/(REAL)previewOriginalWidth,ah/(REAL)previewOriginalHeight)*previewZoom;
 REAL w=(REAL)previewOriginalWidth*scale,hgt=(REAL)previewOriginalHeight*scale;
 REAL ox=((REAL)(rc.right-rc.left)-w)/2+previewPanX,oy=((REAL)(rc.bottom-rc.top)-hgt)/2+previewPanY;
 g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.DrawImage(previewBitmap,ox,oy,w,hgt);
 if(cropMode){
  SolidBrush rulerBg(Color(255,225,230,237));g.FillRectangle(&rulerBg,ox,oy-16.0f,w,16.0f);g.FillRectangle(&rulerBg,ox-16.0f,oy,16.0f,hgt);Pen rulerLine(Color(255,120,130,145),1.0f);g.DrawLine(&rulerLine,ox,oy-1,ox+w,oy-1);g.DrawLine(&rulerLine,ox-1,oy,ox-1,oy+hgt);Pen ticks(Color(255,110,120,135),1.0f);for(int i=0;i<=20;++i){REAL px=ox+w*i/20.0f,py=oy+hgt*i/20.0f,th=(i%2==0)?8.0f:4.0f;g.DrawLine(&ticks,px,oy-1,px,oy-1-th);g.DrawLine(&ticks,ox-1,py,ox-1-th,py);}if(cropHasSelection){SolidBrush marker(Color(255,30,105,220));REAL mx[2]={(REAL)cropRect.left,(REAL)cropRect.right},my[2]={(REAL)cropRect.top,(REAL)cropRect.bottom};for(int i=0;i<2;++i){g.FillRectangle(&marker,mx[i]-4.0f,oy-15.0f,8.0f,14.0f);g.FillRectangle(&marker,ox-15.0f,my[i]-4.0f,14.0f,8.0f);}}
 }
 if(cropMode&&cropHasSelection){
  GraphicsState state=g.Save();g.SetClip(RectF(ox,oy,w,hgt));
  SolidBrush shade(Color(145,0,0,0));
  g.FillRectangle(&shade,ox,oy,w,(REAL)cropRect.top-oy);
  g.FillRectangle(&shade,ox,(REAL)cropRect.bottom,w,oy+hgt-(REAL)cropRect.bottom);
  g.FillRectangle(&shade,ox,(REAL)cropRect.top,(REAL)cropRect.left-ox,(REAL)(cropRect.bottom-cropRect.top));
  g.FillRectangle(&shade,(REAL)cropRect.right,(REAL)cropRect.top,ox+w-(REAL)cropRect.right,(REAL)(cropRect.bottom-cropRect.top));
  Pen border(Color(255,20,100,220),2.0f);g.DrawRectangle(&border,(REAL)cropRect.left,(REAL)cropRect.top,(REAL)(cropRect.right-cropRect.left),(REAL)(cropRect.bottom-cropRect.top));
  SolidBrush handle(Color(255,255,255,255));Pen hp(Color(255,20,100,220),1.5f);
  const REAL hx[4]={(REAL)cropRect.left,(REAL)cropRect.right,(REAL)cropRect.left,(REAL)cropRect.right};
  const REAL hy[4]={(REAL)cropRect.top,(REAL)cropRect.top,(REAL)cropRect.bottom,(REAL)cropRect.bottom};
  for(int i=0;i<4;++i){g.FillRectangle(&handle,hx[i]-6.0f,hy[i]-6.0f,12.0f,12.0f);g.DrawRectangle(&hp,hx[i]-6.0f,hy[i]-6.0f,12.0f,12.0f);}
  g.Restore(state);
 }
}
void NavigateEditor(int delta){int next=selected+delta;if(next<0||next>=(int)pages.size())return;SelectOnly(next);previewZoom=1.0f;previewPanX=previewPanY=0;if(preview)InvalidateRect(preview,nullptr,TRUE);if(editorWnd){wchar_t title[128];swprintf_s(title,L"DOSE - Page Editor (%d of %d)",next+1,(int)pages.size());SetWindowTextW(editorWnd,title);}}
void LayoutEditor(int width,int height){
 const int ids[]={ID_CROP,ID_CROP_RESET};const int widths[]={78,88};int x=12;for(int i=0;i<2;++i){HWND c=GetDlgItem(editorWnd,ids[i]);if(c)MoveWindow(c,x,8,widths[i],30,TRUE);x+=widths[i]+6;}const int editIds[]={ID_CROP_LEFT,ID_CROP_RIGHT,ID_CROP_TOP,ID_CROP_BOTTOM};for(int i=0;i<4;++i){int gx=190+i*132;HWND label=GetDlgItem(editorWnd,editIds[i]+100);if(label)MoveWindow(label,gx,13,40,20,TRUE);HWND edit=GetDlgItem(editorWnd,editIds[i]);if(edit)MoveWindow(edit,gx+42,10,78,25,TRUE);}HWND all=GetDlgItem(editorWnd,ID_CROP_ALL);if(all)MoveWindow(all,720,11,190,26,TRUE);if(preview)MoveWindow(preview,12,48,(std::max)(300,width-24),(std::max)(180,height-60),TRUE);const int navIds[]={ID_EDITOR_PREV,ID_EDITOR_NEXT,ID_EDITOR_ZOOM_OUT,ID_EDITOR_ZOOM_IN,ID_EDITOR_FIT};for(int i=0;i<5;++i){HWND c=GetDlgItem(editorWnd,navIds[i]);if(c){if(i<2)MoveWindow(c,i==0?16:width-52,height/2-18,36,36,TRUE);else MoveWindow(c,850+(i-2)*38,10,34,28,TRUE);}}
}
void OpenEditor(bool startCrop=false){
 if(selected<0||selected>=(int)pages.size())return;
 if(editorWnd){ShowWindow(editorWnd,SW_RESTORE);SetForegroundWindow(editorWnd);if(preview)InvalidateRect(preview,nullptr,TRUE);if(startCrop)BeginCrop();return;}
 previewZoom=1.0f;previewPanX=previewPanY=0;cropMode=false;cropHasSelection=false;draggingCrop=false;cropPending=false;
 editorWnd=CreateWindowExW(WS_EX_TOOLWINDOW,L"DOSEEditorWindow",L"DOSE - Page Editor",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,1000,760,wnd,nullptr,GetModuleHandleW(nullptr),nullptr);
 if(editorWnd&&startCrop)BeginCrop();
}
LRESULT CALLBACK EditorProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_CREATE:{
  editorWnd=h;auto button=[&](int id,const wchar_t* label){HWND b=CreateWindowW(L"BUTTON",label,WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,0,0,10,10,h,(HMENU)(INT_PTR)id,nullptr,nullptr);SendMessageW(b,WM_SETFONT,(WPARAM)fontHandle,TRUE);};
  button(ID_CROP,L"Crop");button(ID_CROP_RESET,L"Reset Crop");button(ID_EDITOR_PREV,L"<");button(ID_EDITOR_NEXT,L">");button(ID_EDITOR_ZOOM_OUT,L"-");button(ID_EDITOR_ZOOM_IN,L"+");button(ID_EDITOR_FIT,L"Fit");const int editIds[]={ID_CROP_LEFT,ID_CROP_RIGHT,ID_CROP_TOP,ID_CROP_BOTTOM};const wchar_t* labels[]={L"Left",L"Right",L"Top",L"Bottom"};for(int i=0;i<4;++i){CreateWindowW(L"STATIC",labels[i],WS_CHILD|WS_VISIBLE,0,0,40,20,h,(HMENU)(INT_PTR)(editIds[i]+100),nullptr,nullptr);HWND e=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"0.00",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,0,0,58,24,h,(HMENU)(INT_PTR)editIds[i],nullptr,nullptr);SendMessageW(e,WM_SETFONT,(WPARAM)fontHandle,TRUE);}HWND all=CreateWindowW(L"BUTTON",L"Apply to selected pages",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX,0,0,170,24,h,(HMENU)(INT_PTR)ID_CROP_ALL,nullptr,nullptr);SendMessageW(all,WM_SETFONT,(WPARAM)fontHandle,TRUE);
  preview=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE|WS_BORDER|SS_NOTIFY,12,54,950,650,h,(HMENU)(INT_PTR)ID_PREVIEW,nullptr,nullptr);
  SendMessageW(preview,WM_SETFONT,(WPARAM)fontHandle,TRUE);oldPreviewProc=(WNDPROC)SetWindowLongPtrW(preview,GWLP_WNDPROC,(LONG_PTR)PreviewProc);
  RECT rc{};GetClientRect(h,&rc);LayoutEditor(rc.right,rc.bottom);return 0;}
 case WM_SIZE:LayoutEditor(LOWORD(l),HIWORD(l));return 0;
 case WM_COMMAND:switch(LOWORD(w)){
  case ID_CROP:BeginCrop();return 0;
  case ID_EDITOR_PREV:NavigateEditor(-1);return 0;case ID_EDITOR_NEXT:NavigateEditor(1);return 0;
  case ID_EDITOR_ZOOM_OUT:previewZoom=(std::max)(0.25f,previewZoom/1.2f);if(preview)InvalidateRect(preview,nullptr,FALSE);return 0;
  case ID_EDITOR_ZOOM_IN:previewZoom=(std::min)(5.0f,previewZoom*1.2f);if(preview)InvalidateRect(preview,nullptr,FALSE);return 0;
  case ID_EDITOR_FIT:previewZoom=1.0f;previewPanX=previewPanY=0;if(preview)InvalidateRect(preview,nullptr,FALSE);return 0;
  case ID_CROP_LEFT:case ID_CROP_RIGHT:case ID_CROP_TOP:case ID_CROP_BOTTOM:if(HIWORD(w)==EN_CHANGE)SyncCropRectFromControls();return 0;
  case ID_CROP_RESET:if(cropMode){if(GetCapture()==preview)ReleaseCapture();cropHasSelection=false;cropPending=false;draggingCrop=false;cropCreatingSelection=false;cropRect={};const int editIds[]={ID_CROP_LEFT,ID_CROP_RIGHT,ID_CROP_TOP,ID_CROP_BOTTOM};for(int id:editIds)SetWindowTextW(GetDlgItem(editorWnd,id),L"0.00");SetWindowTextW(statusBar,L"Crop selection reset. Drag to create a new area.");InvalidateRect(preview,nullptr,FALSE);}return 0;
 }break;
 case WM_CLOSE:DestroyWindow(h);return 0;
 case WM_DESTROY:preview=nullptr;oldPreviewProc=nullptr;editorWnd=nullptr;cropMode=false;cropHasSelection=false;draggingCrop=false;cropPending=false;delete previewBitmap;previewBitmap=nullptr;previewBitmapPath.clear();previewOriginalWidth=previewOriginalHeight=0;return 0;
 }return DefWindowProcW(h,m,w,l);
}
LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_CLOSE:
  if(importRunning){closeAfterImport=true;SetWindowTextW(statusBar,L"Import is finishing. The application will close when it is done.");return 0;}
  if(exportRunning){closeAfterExport=true;SetWindowTextW(statusBar,L"Export is finishing. The application will close when it is done.");return 0;}
  break;
 case WM_APP_IMPORT_DONE:FinishImport((ImportResult*)l);return 0;
 case WM_APP_EXPORT_DONE:FinishExport((ExportResult*)l);return 0;
 case WM_CREATE:{
  wnd=h;fontHandle=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  DragAcceptFiles(h,TRUE);
  auto button=[&](int id,const wchar_t* t){HWND b=CreateWindowW(L"BUTTON",t,WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,0,0,10,10,h,(HMENU)(INT_PTR)id,nullptr,nullptr);SendMessageW(b,WM_SETFONT,(WPARAM)fontHandle,TRUE);};
  button(ID_ADD,L"Import");button(ID_SCAN,L"Scan");button(ID_EXPORT,L"Save PDF");button(ID_SAVE_IMAGES,L"Save Images");
  button(ID_UNDO,L"Undo");button(ID_REDO,L"Redo");button(ID_ROTATE_LEFT,L"Rotate L");button(ID_ROTATE_RIGHT,L"Rotate R");button(ID_CROP,L"Crop");
  button(ID_UP,L"Move Up");button(ID_DOWN,L"Move Down");button(ID_REMOVE,L"Remove");button(ID_CLEAR,L"Clear All");
  for(int i=0;i<4;++i)toolbarSeparators[i]=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_ETCHEDVERT,0,0,2,30,h,nullptr,nullptr,nullptr);
  listView=CreateWindowW(WC_LISTVIEWW,L"",WS_CHILD|WS_VISIBLE|WS_BORDER|LVS_ICON|LVS_SHOWSELALWAYS|LVS_AUTOARRANGE|LVS_ALIGNTOP,12,62,650,500,h,(HMENU)(INT_PTR)ID_LIST,nullptr,nullptr);
  ListView_SetExtendedListViewStyle(listView,LVS_EX_BORDERSELECT|LVS_EX_DOUBLEBUFFER);
  ListView_SetBkColor(listView,RGB(245,247,250));ListView_SetTextBkColor(listView,RGB(245,247,250));ListView_SetTextColor(listView,RGB(45,55,72));
  images=ImageList_Create(112,142,ILC_COLOR32|ILC_MASK,8,8);ListView_SetImageList(listView,images,LVSIL_NORMAL);ListView_SetIconSpacing(listView,156,180);
  oldListProc=(WNDPROC)SetWindowLongPtrW(listView,GWLP_WNDPROC,(LONG_PTR)ListViewProc);
  statusBar=CreateWindowW(L"STATIC",L"Ready",WS_CHILD|WS_VISIBLE|SS_LEFT,14,570,950,20,h,(HMENU)(INT_PTR)ID_STATUS,nullptr,nullptr);
  for(HWND c:{listView,statusBar})SendMessageW(c,WM_SETFONT,(WPARAM)fontHandle,TRUE);RECT client{};GetClientRect(h,&client);LayoutMain(client.right,client.bottom);LoadScanProfile();LoadOutputFolder();if(!LoadSession())Status();return 0;}
 case WM_SIZE:{LayoutMain(LOWORD(l),HIWORD(l));return 0;}
 case WM_GETMINMAXINFO:{MINMAXINFO* info=(MINMAXINFO*)l;info->ptMinTrackSize.x=820;info->ptMinTrackSize.y=520;return 0;}
 case WM_COMMAND:switch(LOWORD(w)){case ID_UNDO:Undo();return 0;case ID_REDO:Redo();return 0;case ID_SAVE_IMAGES:ExportImages();return 0;case ID_CLEAR:ClearAll();return 0;case ID_ADD:Add();return 0;case ID_REMOVE:Remove();return 0;case ID_UP:Move(-1);return 0;case ID_DOWN:Move(1);return 0;case ID_EXPORT:ExportPdf();return 0;case ID_SCAN:ShowScanMenu();return 0;case ID_ROTATE_LEFT:RotatePage(false);return 0;case ID_ROTATE_RIGHT:RotatePage(true);return 0;case ID_CROP:OpenEditor(true);return 0;}break;
 case WM_MOUSEMOVE:if(pageDragging){
  POINT pt{};GetCursorPos(&pt);ScreenToClient(listView,&pt);
  if(pageDragImage)ImageList_DragMove(pt.x,pt.y);
  LVHITTESTINFO hit{};hit.pt=pt;int target=ListView_HitTest(listView,&hit);
  int nextTarget=target>=0?target:(pt.y<0?0:(int)pages.size());
  if(nextTarget!=pageDropTarget){pageDropTarget=nextTarget;InvalidateRect(listView,nullptr,FALSE);}
  return 0;
 }
 case WM_LBUTTONUP:if(pageDragging){
  int from=pageDragSource,to=pageDropTarget;pageDragging=false;
  if(GetCapture()==h)ReleaseCapture();
  if(pageDragImage){ImageList_DragLeave(listView);ImageList_EndDrag();ImageList_Destroy(pageDragImage);pageDragImage=nullptr;}
  pageDragSource=pageDropTarget=-1;InvalidateRect(listView,nullptr,FALSE);
  if(from>=0&&from<(int)pages.size()&&to>=0&&to<=(int)pages.size()){
   std::vector<bool> movingMask(pages.size(),false);
   std::vector<int> movingIndices;
   for(int i=ListView_GetNextItem(listView,-1,LVNI_SELECTED);i>=0;i=ListView_GetNextItem(listView,i,LVNI_SELECTED)){
    if(i<(int)pages.size()){movingMask[i]=true;movingIndices.push_back(i);}
   }
   if(!movingMask[from]){movingMask[from]=true;movingIndices.push_back(from);}
   std::sort(movingIndices.begin(),movingIndices.end());
   bool targetIsMoving=to<(int)pages.size()&&movingMask[to];
   if(!targetIsMoving){
    int removedBeforeTarget=0;
    for(int index:movingIndices)if(index<to)++removedBeforeTarget;
    int insertAt=(std::max)(0,(std::min)(to-removedBeforeTarget,(int)pages.size()-(int)movingIndices.size()));
    std::vector<Page> movingPages;movingPages.reserve(movingIndices.size());
    std::vector<Page> remaining;remaining.reserve(pages.size()-movingIndices.size());
    for(int i=0;i<(int)pages.size();++i){
     if(movingMask[i])movingPages.push_back(pages[i]);else remaining.push_back(pages[i]);
    }
    std::vector<Page> reordered=remaining;
    reordered.insert(reordered.begin()+insertAt,movingPages.begin(),movingPages.end());
    bool changed=false;
    for(int i=0;i<(int)pages.size();++i)if(pages[i].path!=reordered[i].path){changed=true;break;}
    if(changed){
     PushUndo();pages=std::move(reordered);Rebuild(insertAt);
     ListView_SetItemState(listView,-1,0,LVIS_SELECTED|LVIS_FOCUSED);
     for(int k=0;k<(int)movingPages.size();++k)
      ListView_SetItemState(listView,insertAt+k,LVIS_SELECTED|(k==0?LVIS_FOCUSED:0),LVIS_SELECTED|(k==0?LVIS_FOCUSED:0));
     selected=insertAt;Status();
    }
   }
  }
  return 0;
 }
 case WM_CAPTURECHANGED:if(pageDragging){
  if(pageDragImage){ImageList_DragLeave(listView);ImageList_EndDrag();ImageList_Destroy(pageDragImage);pageDragImage=nullptr;}
  pageDragging=false;pageDragSource=pageDropTarget=-1;InvalidateRect(listView,nullptr,FALSE);
 }break;
 case WM_DROPFILES:{
  HDROP drop=(HDROP)w;UINT count=DragQueryFileW(drop,0xFFFFFFFF,nullptr,0);std::vector<std::wstring> dropped;dropped.reserve(count);
  for(UINT i=0;i<count;++i){UINT length=DragQueryFileW(drop,i,nullptr,0);if(!length)continue;std::wstring path(length+1,L'\0');DragQueryFileW(drop,i,&path[0],length+1);path.resize(length);dropped.push_back(path);}
  DragFinish(drop);AddFiles(dropped);return 0;}
 case WM_NOTIFY:
  if(((LPNMHDR)l)->idFrom==ID_LIST){
   if(((LPNMHDR)l)->code==LVN_ITEMCHANGED){
    int focused=ListView_GetNextItem(listView,-1,LVNI_FOCUSED);
    if(focused>=0)selected=focused;
    else if(selected<0||selected>=(int)pages.size())selected=ListView_GetNextItem(listView,-1,LVNI_SELECTED);
    if(preview)InvalidateRect(preview,nullptr,TRUE);Status();
   }else if(((LPNMHDR)l)->code==NM_DBLCLK){
    NMITEMACTIVATE* item=(NMITEMACTIVATE*)l;if(item->iItem>=0&&item->iItem<(int)pages.size()){selected=item->iItem;OpenEditor();}
   }else if(((LPNMHDR)l)->code==LVN_BEGINDRAG){
    NMLISTVIEW* info=(NMLISTVIEW*)l;
    if(info->iItem>=0){
     pageDragging=true;pageDragSource=info->iItem;pageDropTarget=info->iItem;selected=info->iItem;InvalidateRect(listView,nullptr,FALSE);
     POINT pt=info->ptAction;pageDragImage=ListView_CreateDragImage(listView,info->iItem,&pt);
     if(pageDragImage){ImageList_BeginDrag(pageDragImage,0,0,0);ImageList_DragEnter(listView,pt.x,pt.y);}
     SetCapture(h);
    }
   }else if(((LPNMHDR)l)->code==LVN_KEYDOWN){
    NMLVKEYDOWN* key=(NMLVKEYDOWN*)l;
    if(key->wVKey==VK_DELETE){Remove();return 0;}
    if(key->wVKey==VK_PRIOR){if(selected>0)SelectOnly(selected-1);return 0;}
    if(key->wVKey==VK_NEXT){if(selected+1<(int)pages.size())SelectOnly(selected+1);return 0;}
    if(key->wVKey==VK_HOME){SelectOnly(0);return 0;}
    if(key->wVKey==VK_END){SelectOnly((int)pages.size()-1);return 0;}
    if(GetKeyState(VK_CONTROL)&0x8000){
     if(key->wVKey=='A'){ListView_SetItemState(listView,-1,LVIS_SELECTED,LVIS_SELECTED);return 0;}
     if(key->wVKey=='Z'){Undo();return 0;}if(key->wVKey=='Y'){Redo();return 0;}
     if(key->wVKey=='O'){Add();return 0;}
     if(key->wVKey=='S'){if(GetKeyState(VK_SHIFT)&0x8000)ExportImages();else ExportPdf();return 0;}
    }
   }
  }break;
 case WM_DESTROY:SaveSession();delete previewBitmap;previewBitmap=nullptr;DragAcceptFiles(h,FALSE);if(pageDragImage){ImageList_EndDrag();ImageList_Destroy(pageDragImage);}if(images)ImageList_Destroy(images);if(fontHandle)DeleteObject(fontHandle);PostQuitMessage(0);return 0;
 }return DefWindowProcW(h,m,w,l);
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int show){
 HRESULT comResult=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 GdiplusStartupInput in;if(GdiplusStartup(&gdipToken,&in,nullptr)!=Ok){if(SUCCEEDED(comResult))CoUninitialize();return 1;}INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&cc);
 WNDCLASSEXW ec{sizeof(ec)};ec.lpfnWndProc=EditorProc;ec.hInstance=inst;ec.hCursor=LoadCursor(nullptr,IDC_ARROW);ec.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);ec.lpszClassName=L"DOSEEditorWindow";if(!RegisterClassExW(&ec)){GdiplusShutdown(gdipToken);return 1;}
 WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=Proc;wc.hInstance=inst;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIcon(nullptr,IDI_APPLICATION);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);wc.lpszClassName=L"DOSEWindow";
 if(!RegisterClassExW(&wc)){GdiplusShutdown(gdipToken);return 1;}
 HWND h=CreateWindowExW(0,wc.lpszClassName,L"DOSE - Document Scan and Edit",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1040,700,nullptr,nullptr,inst,nullptr);
 if(!h){GdiplusShutdown(gdipToken);return 1;}ShowWindow(h,show);UpdateWindow(h);MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}GdiplusShutdown(gdipToken);if(SUCCEEDED(comResult))CoUninitialize();return (int)msg.wParam;
}
